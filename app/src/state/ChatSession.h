#pragma once
#include <QObject>
#include <QSet>

#include "MessageModel.h"
#include "data/Api.h"
#include "data/Realtime.h"

namespace synapse {

/// One open conversation: history, live updates, sending, read receipts.
///
/// Ordering of the open sequence matters: the room is joined *before* history is
/// fetched, so nothing created in between can be missed.
class ChatSession : public QObject {
    Q_OBJECT
    Q_PROPERTY(MessageModel* messages READ messages CONSTANT)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(bool loadingOlder READ loadingOlder NOTIFY loadingOlderChanged)
    Q_PROPERTY(bool hasOlder READ hasOlder NOTIFY hasOlderChanged)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString title READ title CONSTANT)
    Q_PROPERTY(QString avatarUrl READ avatarUrl CONSTANT)
    Q_PROPERTY(qint64 userId READ userId CONSTANT)
    Q_PROPERTY(qint64 conversationId READ conversationId NOTIFY opened)
public:
    static constexpr int kPageSize = 30;
    static constexpr int kCatchUpPageSize = 50;  // the server caps pages at 50
    static constexpr int kMaxLength = 4000;      // server limit per message

    ChatSession(IChatApi* api, IRealtime* realtime, qint64 selfUserId, const User& peer,
                qint64 knownConversationId = 0, QObject* parent = nullptr);
    ~ChatSession() override;

    MessageModel* messages() { return &m_model; }
    bool loading() const { return m_loading; }
    bool loadingOlder() const { return m_loadingOlder; }
    bool hasOlder() const { return m_hasOlder; }
    bool online() const { return m_rt->state() == IRealtime::State::Online; }
    QString error() const { return m_error; }
    QString title() const { return m_peer.displayName; }
    QString avatarUrl() const { return m_peer.avatarUrl; }
    qint64 userId() const { return m_peer.id; }
    qint64 conversationId() const { return m_conv; }

    void start();
    void close();

    Q_INVOKABLE void send(const QString& text);
    Q_INVOKABLE void retry(const QString& clientId);
    Q_INVOKABLE void discard(const QString& clientId);
    Q_INVOKABLE void loadOlder();
    Q_INVOKABLE void reload();
    /// Whether the window is in the foreground: read receipts are only sent then.
    Q_INVOKABLE void setActive(bool active);
    Q_INVOKABLE void clearError();

signals:
    void loadingChanged();
    void loadingOlderChanged();
    void hasOlderChanged();
    void onlineChanged();
    void errorChanged();
    void opened(qint64 conversationId);
    /// Opening failed for good (not friends, blocked, ...).
    void openFailed(const QString& message);
    /// Any server message of this conversation (history excluded), for list previews.
    void messageObserved(const synapse::Message& message);
    /// Incoming messages were read here: unread markers and notifications can be cleared.
    void markedRead(qint64 conversationId);

private:
    void joinThenLoad();
    void loadLatest();
    void catchUp();
    void fetchAfter(qint64 id);
    void handleServerMessage(const Message& m);
    void announceRead();
    void attemptSend(const QString& clientId, int attempt);
    void resendPending();
    void setLoading(bool v);
    void setError(const QString& e);

    IChatApi* m_api;
    IRealtime* m_rt;
    qint64 m_self;
    User m_peer;
    qint64 m_conv;
    MessageModel m_model;
    bool m_loading = true;
    bool m_loaded = false;
    bool m_loadingOlder = false;
    bool m_hasOlder = true;
    bool m_catchingUp = false;
    bool m_active = true;
    bool m_closed = false;
    QString m_error;
    QSet<QString> m_inFlight;
    QSet<QString> m_acked;  // accepted by the server, echo not seen yet
};

}  // namespace synapse
