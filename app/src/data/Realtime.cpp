// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "Realtime.h"

#include <QDateTime>
#include <QRandomGenerator>
#include <algorithm>

#include "core/Async.h"
#include "core/HttpClient.h"

namespace synapse {

namespace {

std::optional<ApiError> ackError(bool ok, const QJsonArray &args) {
  if (!ok)
    return ApiError(ApiError::Kind::Timeout, QObject::tr("Connection lost"));
  const QJsonObject o = args.isEmpty() ? QJsonObject() : args.at(0).toObject();
  if (o.value(QLatin1String("ok")).toBool())
    return std::nullopt;
  const QString msg =
      o.value(QLatin1String("error")).toString(QObject::tr("Request rejected"));
  if (msg == QLatin1String("Too many events"))
    return ApiError(ApiError::Kind::RateLimited, msg);
  return ApiError(ApiError::Kind::Client, msg);
}

} // namespace

RealtimeService::RealtimeService(HttpClient *http, QObject *parent)
    : IRealtime(parent), m_http(http), m_io(this) {
  m_reconnectTimer.setSingleShot(true);
  m_drainTimer.setSingleShot(true);
  m_readTimer.setSingleShot(true);
  connect(&m_reconnectTimer, &QTimer::timeout, this,
          &RealtimeService::connectNow);
  connect(&m_drainTimer, &QTimer::timeout, this, &RealtimeService::drain);
  connect(&m_readTimer, &QTimer::timeout, this, &RealtimeService::flushReads);
  connect(&m_io, &SocketIoClient::connected, this,
          &RealtimeService::onConnected);
  connect(&m_io, &SocketIoClient::closed, this, &RealtimeService::onClosed);
  connect(&m_io, &SocketIoClient::event, this, &RealtimeService::onEvent);
}

void RealtimeService::setState(State s) {
  if (m_state == s)
    return;
  m_state = s;
  emit stateChanged(s);
}

void RealtimeService::start() {
  if (m_running)
    return;
  m_running = true;
  m_attempt = 0;
  connectNow();
}

void RealtimeService::stop() {
  m_running = false;
  m_reconnectTimer.stop();
  m_drainTimer.stop();
  m_readTimer.stop();
  m_io.close();
  m_rooms.clear();
  m_delivered.clear();
  m_pendingReads.clear();
  m_sentReads.clear();
  for (auto &o : m_queue) {
    if (o.ack)
      o.ack(false, {});
  }
  m_queue.clear();
  m_sentAt.clear();
  setState(State::Offline);
}

void RealtimeService::reconnectNow() {
  if (!m_running)
    return;
  m_reconnectTimer.stop();
  m_io.close(); // silent; pending acks are failed
  for (auto &o : m_queue) {
    if (o.ack)
      o.ack(false, {});
  }
  m_queue.clear();
  setState(State::Offline);
  m_attempt = 0;
  connectNow();
}

void RealtimeService::connectNow() {
  if (!m_running)
    return;
  setState(State::Connecting);
  m_http->freshAccessToken()
      .then(this,
            [this](const QString &token) {
              if (!m_running)
                return;
              m_io.open(m_http->baseUrl(), {{QStringLiteral("token"), token}});
            })
      .onFailed(this, [this](const ApiError &e) {
        if (!m_running)
          return;
        if (e.kind() == ApiError::Kind::Unauthorized ||
            e.kind() == ApiError::Kind::Canceled) {
          // Session is over (HttpClient already signalled it). Nothing to
          // reconnect to.
          setState(State::Offline);
          return;
        }
        setState(State::Offline);
        scheduleReconnect();
      });
}

void RealtimeService::scheduleReconnect(int delayOverrideMs) {
  if (!m_running)
    return;
  int delay = delayOverrideMs;
  if (delay < 0) {
    const int base = std::min(30000, 1000 * (1 << std::min(m_attempt, 5)));
    delay = static_cast<int>(
        base * (0.75 + QRandomGenerator::global()->generateDouble() * 0.5));
  }
  ++m_attempt;
  m_reconnectTimer.start(delay);
}

void RealtimeService::onConnected() {
  m_attempt = 0;
  m_sentAt.clear();
  setState(State::Online);
  if (m_rooms.isEmpty()) {
    emit reconnected();
    return;
  }
  auto outstanding = std::make_shared<int>(m_rooms.size());
  const QList<qint64> rooms = m_rooms.values();
  for (qint64 id : rooms) {
    enqueue({QStringLiteral("join_conversation"), id,
             [this, id, outstanding](bool ok, const QJsonArray &args) {
               const auto err = ackError(ok, args);
               if (err && err->kind() == ApiError::Kind::Client)
                 m_rooms.remove(id); // no longer allowed
               if (--*outstanding == 0)
                 emit reconnected();
             },
             5000},
            /*priority=*/true);
  }
}

void RealtimeService::onClosed(bool wasConnected, const QString &reason) {
  Q_UNUSED(wasConnected)
  for (auto &o : m_queue) {
    if (o.ack)
      o.ack(false, {});
  }
  m_queue.clear();
  m_drainTimer.stop();
  setState(State::Offline);
  if (!m_running)
    return;
  if (reason == QLatin1String("unauthorized")) {
    // Expired or revoked: refresh, then retry. A dead session surfaces through
    // HttpClient::sessionExpired and ends the app's signed-in state.
    m_http->refreshNow()
        .then(this, [this] { scheduleReconnect(m_attempt == 0 ? 0 : -1); })
        .onFailed(this, [this](const ApiError &e) {
          if (e.kind() != ApiError::Kind::Unauthorized &&
              e.kind() != ApiError::Kind::Canceled)
            scheduleReconnect();
        });
    return;
  }
  scheduleReconnect();
}

void RealtimeService::onEvent(const QString &name, const QJsonArray &args) {
  if (args.isEmpty() || !args.at(0).isObject())
    return;
  const QJsonObject o = args.at(0).toObject();
  if (name == QLatin1String("message:created")) {
    emit messageCreated(Message::fromJson(o, m_http->origin()));
  } else if (name == QLatin1String("message_notification")) {
    emit messageNotification(Message::fromJson(o, m_http->origin()));
  } else if (name == QLatin1String("message:delivered") ||
             name == QLatin1String("message:read")) {
    MessageStatusEvent e = MessageStatusEvent::fromJson(o);
    if (name == QLatin1String("message:read"))
      e.state = DeliveryState::Read;
    emit statusChanged(e);
  }
}

// --- outgoing
// -----------------------------------------------------------------------

void RealtimeService::enqueue(Outgoing o, bool priority) {
  o.priority = priority;
  if (priority)
    m_queue.push_front(std::move(o));
  else
    m_queue.push_back(std::move(o));
  drain();
}

void RealtimeService::drain() {
  const qint64 now = QDateTime::currentMSecsSinceEpoch();
  while (!m_sentAt.empty() && now - m_sentAt.front() >= kBudgetWindowMs)
    m_sentAt.pop_front();
  while (!m_queue.empty() && m_state == State::Online &&
         static_cast<int>(m_sentAt.size()) < (m_queue.front().priority
                                                  ? kHighPriorityBudget
                                                  : kLowPriorityBudget)) {
    Outgoing o = std::move(m_queue.front());
    m_queue.pop_front();
    if (!m_io.emitEvent(o.name, o.payload, o.ack, o.ackTimeoutMs) && o.ack)
      o.ack(false, {});
    m_sentAt.push_back(now);
  }
  if (!m_queue.empty() && m_state == State::Online) {
    const qint64 wait =
        m_sentAt.empty()
            ? 250
            : std::max<qint64>(50, kBudgetWindowMs - (now - m_sentAt.front()));
    m_drainTimer.start(static_cast<int>(wait));
  }
}

Task<void> RealtimeService::join(qint64 conversationId) {
  m_rooms.insert(conversationId);
  Deferred<void> d;
  if (m_state != State::Online) {
    d.reject({ApiError::Kind::Network, tr("Offline")});
    return d.future();
  }
  enqueue({QStringLiteral("join_conversation"), conversationId,
           [d](bool ok, const QJsonArray &args) {
             const auto err = ackError(ok, args);
             if (err)
               d.reject(*err);
             else
               d.resolve();
           },
           5000},
          true);
  return d.future();
}

void RealtimeService::leave(qint64 conversationId) {
  m_rooms.remove(conversationId);
  if (m_state == State::Online)
    enqueue({QStringLiteral("leave_conversation"), conversationId, {}, 0},
            false);
}

Task<void> RealtimeService::sendMessage(qint64 conversationId,
                                        const QString &content,
                                        const QString &clientMessageId) {
  Deferred<void> d;
  if (m_state != State::Online) {
    d.reject({ApiError::Kind::Network, tr("Offline")});
    return d.future();
  }
  const QJsonObject payload{
      {QStringLiteral("conversationId"), conversationId},
      {QStringLiteral("content"), content},
      {QStringLiteral("clientMessageId"), clientMessageId}};
  enqueue({QStringLiteral("send_message"), payload,
           [d](bool ok, const QJsonArray &args) {
             const auto err = ackError(ok, args);
             if (err)
               d.reject(*err);
             else
               d.resolve();
           },
           15000},
          true);
  return d.future();
}

void RealtimeService::markDelivered(qint64 messageId) {
  if (m_delivered.contains(messageId))
    return;
  if (m_delivered.size() > 5000)
    m_delivered.clear();
  m_delivered.insert(messageId);
  if (m_state != State::Online)
    return;
  enqueue({QStringLiteral("message:delivered"),
           QJsonObject{{QStringLiteral("messageId"), messageId}},
           {},
           0},
          false);
}

void RealtimeService::markRead(qint64 conversationId, qint64 messageId) {
  if (messageId <= m_sentReads.value(conversationId, 0))
    return;
  if (messageId > m_pendingReads.value(conversationId, 0))
    m_pendingReads.insert(conversationId, messageId);
  if (!m_readTimer.isActive())
    m_readTimer.start(300);
}

void RealtimeService::flushReads() {
  if (m_state != State::Online) {
    m_pendingReads.clear(); // the next catch-up marks the newest message again
    return;
  }
  const auto pending = m_pendingReads;
  m_pendingReads.clear();
  for (auto it = pending.begin(); it != pending.end(); ++it) {
    m_sentReads.insert(it.key(), it.value());
    enqueue({QStringLiteral("message:read"),
             QJsonObject{{QStringLiteral("conversationId"), it.key()},
                         {QStringLiteral("messageId"), it.value()}},
             {},
             0},
            false);
  }
}

} // namespace synapse
