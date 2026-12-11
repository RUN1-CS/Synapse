// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "ChatSession.h"

#include <QTimer>
#include <QUuid>

namespace synapse {

ChatSession::ChatSession(IChatApi *api, IRealtime *realtime, qint64 selfUserId,
                         const User &peer, qint64 knownConversationId,
                         QObject *parent)
    : QObject(parent), m_api(api), m_rt(realtime), m_self(selfUserId),
      m_peer(peer), m_conv(knownConversationId), m_model(selfUserId, this) {}

ChatSession::~ChatSession() { close(); }

void ChatSession::setLoading(bool v) {
  if (m_loading == v)
    return;
  m_loading = v;
  emit loadingChanged();
}

void ChatSession::setError(const QString &e) {
  if (m_error == e)
    return;
  m_error = e;
  emit errorChanged();
}

void ChatSession::clearError() { setError({}); }

void ChatSession::start() {
  connect(m_rt, &IRealtime::messageCreated, this, [this](const Message &m) {
    if (m.conversationId == m_conv && m_conv != 0)
      handleServerMessage(m);
  });
  connect(m_rt, &IRealtime::statusChanged, this,
          [this](const MessageStatusEvent &e) {
            if (e.conversationId == 0 || e.conversationId == m_conv)
              m_model.applyStatus(e);
          });
  connect(m_rt, &IRealtime::reconnected, this, [this] {
    if (m_conv == 0)
      return;
    if (m_loaded)
      catchUp();
    else
      loadLatest();
    resendPending();
  });
  connect(m_rt, &IRealtime::stateChanged, this,
          [this] { emit onlineChanged(); });

  Task<qint64> conversation = m_conv > 0
                                  ? Task<qint64>(readyFuture<qint64>(m_conv))
                                  : m_api->openConversation(m_peer.id);
  conversation
      .then(this,
            [this](qint64 id) {
              if (m_closed)
                return;
              m_conv = id;
              emit opened(id);
              joinThenLoad();
            })
      .onFailed(this, [this](const ApiError &e) {
        setLoading(false);
        emit openFailed(e.message());
      });
}

void ChatSession::joinThenLoad() {
  m_rt->join(m_conv)
      .then(this, [this] { loadLatest(); })
      .onFailed(this, [this](const ApiError &e) {
        if (e.kind() ==
            ApiError::Kind::Client) { // e.g. no longer friends, or blocked
          setLoading(false);
          emit openFailed(e.message());
          return;
        }
        loadLatest(); // offline/slow socket: HTTP may still work; the room is
                      // re-joined on reconnect
      });
}

void ChatSession::loadLatest() {
  m_api->messages(m_conv, kPageSize, std::nullopt, std::nullopt)
      .then(this,
            [this](const QList<Message> &page) {
              m_model.setHistory(page);
              m_loaded = true;
              m_hasOlder = page.size() >= kPageSize;
              emit hasOlderChanged();
              setLoading(false);
              setError({});
              announceRead();
              resendPending();
            })
      .onFailed(this, [this](const ApiError &e) {
        setLoading(false);
        if (e.kind() != ApiError::Kind::Canceled)
          setError(e.message());
      });
}

void ChatSession::reload() {
  if (m_conv == 0)
    return;
  setError({});
  setLoading(true);
  loadLatest();
}

void ChatSession::loadOlder() {
  if (m_loadingOlder || !m_hasOlder || !m_loaded)
    return;
  const auto oldest = m_model.oldestServerId();
  if (!oldest)
    return;
  m_loadingOlder = true;
  emit loadingOlderChanged();
  m_api->messages(m_conv, kPageSize, *oldest, std::nullopt)
      .then(this,
            [this](const QList<Message> &page) {
              m_model.appendOlder(page);
              m_hasOlder = page.size() >= kPageSize;
              m_loadingOlder = false;
              emit hasOlderChanged();
              emit loadingOlderChanged();
            })
      .onFailed(this, [this](const ApiError &e) {
        m_loadingOlder = false;
        emit loadingOlderChanged();
        setError(e.message());
      });
}

void ChatSession::catchUp() {
  if (m_catchingUp || m_conv == 0)
    return;
  const auto last = m_model.newestServerId();
  if (!last) {
    loadLatest();
    return;
  }
  m_catchingUp = true;
  fetchAfter(*last);
}

void ChatSession::fetchAfter(qint64 id) {
  // The server returns at most one page per call: keep going until it runs dry.
  m_api->messages(m_conv, kCatchUpPageSize, std::nullopt, id)
      .then(this,
            [this](const QList<Message> &page) {
              for (const Message &m : page)
                handleServerMessage(m);
              if (page.size() >= kCatchUpPageSize)
                fetchAfter(page.last().id);
              else
                m_catchingUp = false;
            })
      .onFailed(this, [this](const ApiError &) { m_catchingUp = false; });
}

void ChatSession::handleServerMessage(const Message &m) {
  if (!m.clientMessageId.isEmpty())
    m_acked.remove(m.clientMessageId);
  m_model.insertServer(m);
  emit messageObserved(m);
  if (m.userId != m_self) {
    if (m_active)
      announceRead();
    else
      m_rt->markDelivered(m.id);
  }
}

void ChatSession::announceRead() {
  if (!m_loaded || !m_active || m_conv == 0)
    return;
  if (const auto id = m_model.newestIncomingId()) {
    m_rt->markRead(m_conv, *id);
    emit markedRead(m_conv);
  }
}

void ChatSession::setActive(bool active) {
  m_active = active;
  if (active)
    announceRead();
}

void ChatSession::send(const QString &text) {
  const QString t = text.trimmed();
  if (t.isEmpty() || m_conv == 0)
    return;
  if (t.size() > kMaxLength) {
    setError(
        tr("That message is too long (limit %1 characters).").arg(kMaxLength));
    return;
  }
  Message m;
  m.conversationId = m_conv;
  m.userId = m_self;
  m.clientMessageId = QUuid::createUuid().toString(QUuid::WithoutBraces);
  m.content = t;
  m.createdAt = QDateTime::currentDateTime();
  m.state = DeliveryState::Pending;
  m_model.addLocal(m);
  attemptSend(m.clientMessageId, 0);
}

void ChatSession::attemptSend(const QString &clientId, int attempt) {
  const auto msg = m_model.local(clientId);
  if (!msg || msg->state != DeliveryState::Pending || m_closed)
    return;
  if (m_inFlight.contains(clientId) || m_acked.contains(clientId))
    return; // already on its way / accepted
  if (m_rt->state() != IRealtime::State::Online)
    return; // resent after the next reconnect

  m_inFlight.insert(clientId);
  m_rt->sendMessage(m_conv, msg->content, clientId)
      .then(this,
            [this, clientId] {
              m_inFlight.remove(clientId);
              m_acked.insert(clientId); // accepted by the server; never resend,
                                        // only wait for the echo
              // The echo normally replaces the local row within milliseconds.
              // If it never shows (room not joined yet), reconcile from the
              // server.
              QTimer::singleShot(6000, this, [this, clientId] {
                if (m_model.local(clientId))
                  catchUp();
              });
            })
      .onFailed(this, [this, clientId, attempt](const ApiError &e) {
        m_inFlight.remove(clientId);
        if (e.isTransient() && attempt < 4) {
          QTimer::singleShot(1000 * (1 << attempt), this,
                             [this, clientId, attempt] {
                               attemptSend(clientId, attempt + 1);
                             });
        } else {
          m_model.updateLocal(clientId, DeliveryState::Failed,
                              e.isTransient()
                                  ? tr("Could not send. Check your connection.")
                                  : e.message());
        }
      });
}

void ChatSession::resendPending() {
  for (const Message &m : m_model.localMessages()) {
    if (m.state == DeliveryState::Pending)
      attemptSend(m.clientMessageId, 0);
  }
}

void ChatSession::retry(const QString &clientId) {
  m_acked.remove(clientId);
  if (m_model.updateLocal(clientId, DeliveryState::Pending))
    attemptSend(clientId, 0);
}

void ChatSession::discard(const QString &clientId) {
  m_model.removeLocal(clientId);
}

void ChatSession::close() {
  if (m_closed)
    return;
  m_closed = true;
  disconnect(m_rt, nullptr, this, nullptr);
  if (m_conv != 0)
    m_rt->leave(m_conv);
}

} // namespace synapse
