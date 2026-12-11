#pragma once
#include <QFuture>

#include "core/Async.h"
#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <deque>

#include "Dtos.h"
#include "core/SocketIoClient.h"

namespace synapse {

class HttpClient;

/// What the chat state needs from the live connection. Abstract for testing.
class IRealtime : public QObject {
    Q_OBJECT
public:
    enum class State { Offline, Connecting, Online };
    Q_ENUM(State)

    using QObject::QObject;
    virtual State state() const = 0;
    /// Joins the conversation's room; remembered and re-joined after reconnects.
    virtual Task<void> join(qint64 conversationId) = 0;
    virtual void leave(qint64 conversationId) = 0;
    /// Resolves once the server acknowledged (persisted) the message.
    virtual Task<void> sendMessage(qint64 conversationId, const QString& content,
                                      const QString& clientMessageId) = 0;
    /// Coalesced: only the newest id per conversation is sent.
    virtual void markRead(qint64 conversationId, qint64 messageId) = 0;
    /// Deduplicated per message id.
    virtual void markDelivered(qint64 messageId) = 0;

signals:
    void stateChanged(synapse::IRealtime::State state);
    void messageCreated(const synapse::Message& message);
    void messageNotification(const synapse::Message& message);
    void statusChanged(const synapse::MessageStatusEvent& event);
    /// Connected and all remembered rooms re-joined: time to catch up on missed messages.
    void reconnected();
};

/// Supervises one SocketIoClient: connects with a fresh access token, backs off
/// with jitter, re-joins rooms, and keeps under the server's per-socket event
/// budget (40 events / 10 s).
class RealtimeService : public IRealtime {
    Q_OBJECT
public:
    explicit RealtimeService(HttpClient* http, QObject* parent = nullptr);

    void start();
    void stop();
    /// Drop the current connection and reconnect immediately (e.g. after the network changed).
    void reconnectNow();

    State state() const override { return m_state; }
    Task<void> join(qint64 conversationId) override;
    void leave(qint64 conversationId) override;
    Task<void> sendMessage(qint64 conversationId, const QString& content, const QString& clientMessageId) override;
    void markRead(qint64 conversationId, qint64 messageId) override;
    void markDelivered(qint64 messageId) override;

    // The server allows 40 events / 10 s per socket. Receipts and leaves may use
    // 24 of them; joins and sends may use up to 36 so they are never starved.
    static constexpr int kLowPriorityBudget = 24;
    static constexpr int kHighPriorityBudget = 36;
    static constexpr int kBudgetWindowMs = 10000;

private:
    struct Outgoing {
        QString name;
        QJsonValue payload;
        SocketIoClient::Ack ack;
        int ackTimeoutMs = 10000;
        bool priority = false;
    };

    void setState(State s);
    void connectNow();
    void scheduleReconnect(int delayOverrideMs = -1);
    void onConnected();
    void onClosed(bool wasConnected, const QString& reason);
    void onEvent(const QString& name, const QJsonArray& args);
    void enqueue(Outgoing o, bool priority);
    void drain();
    void flushReads();

    HttpClient* m_http;
    SocketIoClient m_io;
    State m_state = State::Offline;
    bool m_running = false;
    int m_attempt = 0;
    QTimer m_reconnectTimer;
    QTimer m_drainTimer;
    QTimer m_readTimer;
    QSet<qint64> m_rooms;
    QSet<qint64> m_delivered;
    QHash<qint64, qint64> m_pendingReads;  // conversation -> newest message id
    QHash<qint64, qint64> m_sentReads;
    std::deque<Outgoing> m_queue;
    std::deque<qint64> m_sentAt;  // ms timestamps inside the budget window
};

}  // namespace synapse
