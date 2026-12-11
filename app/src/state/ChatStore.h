#pragma once
#include <QObject>
#include <QTimer>

#include "ChatSession.h"
#include "ListModels.h"
#include "data/Api.h"
#include "data/Realtime.h"

namespace synapse {

/// Conversation list, notifications, people search and friend actions; owns the
/// currently open ChatSession. The hub the QML pages talk to.
class ChatStore : public QObject {
    Q_OBJECT
    Q_PROPERTY(ConversationListModel* conversations READ conversations CONSTANT)
    Q_PROPERTY(NotificationListModel* notifications READ notifications CONSTANT)
    Q_PROPERTY(UserSearchModel* userSearch READ userSearch CONSTANT)
    Q_PROPERTY(ChatSession* session READ session NOTIFY sessionChanged)
    Q_PROPERTY(bool online READ online NOTIFY onlineChanged)
    Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    ChatStore(IChatApi* api, IRealtime* realtime, QObject* parent = nullptr);

    ConversationListModel* conversations() { return &m_conversations; }
    NotificationListModel* notifications() { return &m_notifications; }
    UserSearchModel* userSearch() { return &m_userSearch; }
    ChatSession* session() const { return m_session; }
    bool online() const { return m_rt->state() == IRealtime::State::Online; }
    bool refreshing() const { return m_refreshing > 0; }
    QString error() const { return m_error; }
    IChatApi* api() const { return m_api; }

    void start(qint64 selfUserId);
    void stop();

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void openChat(qint64 userId, const QString& displayName, const QString& username,
                              const QString& avatarUrl);
    Q_INVOKABLE void closeChat();
    Q_INVOKABLE void searchUsers(const QString& text);
    Q_INVOKABLE void requestFriend(qint64 userId);
    Q_INVOKABLE void respondFriend(qint64 userId, bool accept);
    Q_INVOKABLE void setMuted(qint64 userId, bool muted);
    Q_INVOKABLE void setBlocked(qint64 userId, bool blocked);
    Q_INVOKABLE void markNotificationRead(qint64 notificationId);
    Q_INVOKABLE void markAllNotificationsRead();
    Q_INVOKABLE void setAppActive(bool active);
    /// The backend pushes messages but not friend requests, so notifications are polled while the
    /// window is active (default 60 s; the server allows 120 requests/min per IP).
    void setPollInterval(int ms);
    Q_INVOKABLE void clearError();

signals:
    void sessionChanged();
    void onlineChanged();
    void refreshingChanged();
    void errorChanged();
    /// Result of a friend/mute/block action, for a toast.
    void actionFinished(bool ok, const QString& message);

private:
    void loadConversations();
    void loadNotifications();
    void onMessage(const Message& m, bool viaNotification);
    void scheduleConversationsReload();
    void scheduleNotificationsReload();
    void scheduleConversationRead(qint64 conversationId);
    void runAction(Task<void> f);
    void afterRelationshipChange();
    void bumpRefreshing(int delta);
    void setError(const QString& e);
    bool isOpen(qint64 conversationId) const { return m_session && m_session->conversationId() == conversationId; }

    IChatApi* m_api;
    IRealtime* m_rt;
    qint64 m_self = 0;
    quint64 m_epoch = 0;  // bumped on stop(): late replies are dropped
    ConversationListModel m_conversations;
    NotificationListModel m_notifications;
    UserSearchModel m_userSearch;
    ChatSession* m_session = nullptr;
    QString m_lastSearch;
    quint64 m_searchSeq = 0;
    int m_refreshing = 0;
    bool m_active = true;
    bool m_hadOnline = false;
    QString m_error;
    QTimer m_conversationsTimer;
    QTimer m_notificationsTimer;
    QSet<qint64> m_readQueue;
    QTimer m_readTimer;
    QTimer m_pollTimer;
};

/// One person's profile page: load, friend actions, start a chat.
class ProfileController : public QObject {
    Q_OBJECT
    Q_PROPERTY(synapse::ChatStore* store READ store WRITE setStore NOTIFY storeChanged)
    Q_PROPERTY(qint64 userId READ userId WRITE setUserId NOTIFY userIdChanged)
    Q_PROPERTY(synapse::User user READ user NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit ProfileController(QObject* parent = nullptr) : QObject(parent) {}
    ChatStore* store() const { return m_store; }
    void setStore(ChatStore* s);
    qint64 userId() const { return m_userId; }
    void setUserId(qint64 id);
    User user() const { return m_user; }
    bool loading() const { return m_loading; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void requestFriend();
    Q_INVOKABLE void accept(bool accept);
    Q_INVOKABLE void setMuted(bool muted);
    Q_INVOKABLE void setBlocked(bool blocked);
    Q_INVOKABLE void startChat();

signals:
    void storeChanged();
    void userIdChanged();
    void changed();

private:
    void run(Task<void> f);
    ChatStore* m_store = nullptr;
    qint64 m_userId = 0;
    User m_user;
    bool m_loading = false;
    bool m_busy = false;
    QString m_error;
};

}  // namespace synapse
