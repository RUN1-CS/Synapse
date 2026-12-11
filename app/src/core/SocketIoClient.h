// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <functional>

class QWebSocket;

namespace synapse {

/// One Socket.IO v4 connection (Engine.IO v4, WebSocket transport only) on a
/// QWebSocket. No reconnect logic: it connects once and reports `closed`; the
/// supervisor (RealtimeService) decides when and with which token to retry.
class SocketIoClient : public QObject {
  Q_OBJECT
public:
  enum class State { Closed, Opening, Connected };
  /// ok == false: the connection ended or the ack timed out before the answer.
  using Ack = std::function<void(bool ok, const QJsonArray &args)>;

  explicit SocketIoClient(QObject *parent = nullptr);
  ~SocketIoClient() override;

  /// `baseUrl` is the HTTP(S) origin of the server; `auth` goes into the
  /// CONNECT packet.
  void open(const QUrl &baseUrl, const QJsonObject &auth);
  /// Closes silently (no `closed` signal).
  void close();
  State state() const { return m_state; }

  /// Returns false (and does nothing) unless connected.
  bool emitEvent(const QString &name, const QJsonValue &payload, Ack ack = {},
                 int ackTimeoutMs = 10000);

  static QUrl engineUrl(const QUrl &baseUrl);

signals:
  void connected();
  /// `reason` is "unauthorized" when the server refused the auth payload.
  void closed(bool wasConnected, const QString &reason);
  void event(const QString &name, const QJsonArray &args);

private:
  struct PendingAck {
    Ack callback;
    QTimer *timer = nullptr;
  };
  void onText(const QString &text);
  void onEnginePacket(const QString &text);
  void onSocketPacket(const QString &text);
  void finish(const QString &reason);
  void dropSocket();
  void failAcks();
  void armWatchdog();

  QWebSocket *m_ws = nullptr;
  State m_state = State::Closed;
  QJsonObject m_auth;
  QTimer m_watchdog;
  int m_pingIntervalMs = 25000;
  int m_pingTimeoutMs = 20000;
  int m_nextAckId = 0;
  QHash<int, PendingAck> m_acks;
};

} // namespace synapse
