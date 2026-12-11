#include "ChatStore.h"

namespace synapse {

ChatStore::ChatStore(IChatApi* api, IRealtime* realtime, QObject* parent)
    : QObject(parent), m_api(api), m_rt(realtime) {
    for (QTimer* t : {&m_conversationsTimer, &m_notificationsTimer, &m_readTimer}) t->setSingleShot(true);
    connect(&m_conversationsTimer, &QTimer::timeout, this, &ChatStore::loadConversations);
    connect(&m_notificationsTimer, &QTimer::timeout, this, &ChatStore::loadNotifications);
    connect(&m_readTimer, &QTimer::timeout, this, [this] {
        const QSet<qint64> ids = m_readQueue;
        m_readQueue.clear();
        const quint64 epoch = m_epoch;
        for (qint64 id : ids) {
            m_conversations.removeUnread(id);
            m_notifications.removeConversation(id);
            m_api->markConversationNotificationsRead(id).onFailed(this, [this, epoch](const ApiError&) {
                if (epoch == m_epoch) scheduleNotificationsReload();  // resync with the server
            });
        }
    });

    m_pollTimer.setInterval(60000);
    connect(&m_pollTimer, &QTimer::timeout, this, [this] {
        if (m_active && m_self != 0) loadNotifications();
    });

    connect(m_rt, &IRealtime::messageCreated, this, [this](const Message& m) { onMessage(m, false); });
    connect(m_rt, &IRealtime::messageNotification, this, [this](const Message& m) { onMessage(m, true); });
    connect(m_rt, &IRealtime::stateChanged, this, [this](IRealtime::State s) {
        emit onlineChanged();
        if (s == IRealtime::State::Online && m_self != 0) {
            // A reconnect (not the first connect): catch up on what we missed while offline.
            if (m_hadOnline) {
                scheduleConversationsReload();
                scheduleNotificationsReload();
            }
            m_hadOnline = true;
        }
    });
}

void ChatStore::setError(const QString& e) {
    if (m_error == e) return;
    m_error = e;
    emit errorChanged();
}

void ChatStore::clearError() { setError({}); }

void ChatStore::bumpRefreshing(int delta) {
    const bool was = refreshing();
    m_refreshing = std::max(0, m_refreshing + delta);
    if (was != refreshing()) emit refreshingChanged();
}

void ChatStore::start(qint64 selfUserId) {
    stop();
    m_self = selfUserId;
    refresh();
    m_pollTimer.start();
}

void ChatStore::stop() {
    ++m_epoch;
    if (m_session) closeChat();
    m_self = 0;
    m_hadOnline = false;
    m_pollTimer.stop();
    for (QTimer* t : {&m_conversationsTimer, &m_notificationsTimer, &m_readTimer}) t->stop();
    m_readQueue.clear();
    m_conversations.clear();
    m_notifications.clear();
    m_userSearch.setUsers({});
    m_userSearch.setLoading(false);
    m_lastSearch.clear();
    m_refreshing = 0;
    emit refreshingChanged();
    setError({});
}

void ChatStore::refresh() {
    loadConversations();
    loadNotifications();
}

void ChatStore::loadConversations() {
    if (m_self == 0) return;
    const quint64 epoch = m_epoch;
    bumpRefreshing(+1);
    m_api->conversations()
        .then(this,
              [this, epoch](const QList<Conversation>& list) {
                  bumpRefreshing(-1);
                  if (epoch != m_epoch) return;
                  m_conversations.setConversations(list);
                  setError({});
              })
        .onFailed(this, [this, epoch](const ApiError& e) {
            bumpRefreshing(-1);
            if (epoch == m_epoch) setError(e.message());
        });
}

void ChatStore::loadNotifications() {
    if (m_self == 0) return;
    const quint64 epoch = m_epoch;
    m_api->notifications()
        .then(this,
              [this, epoch](const QList<NotificationItem>& list) {
                  if (epoch != m_epoch) return;
                  m_notifications.setNotifications(list);
                  // Unread markers come from the server's notifications, so they survive restarts.
                  QSet<qint64> unread;
                  for (const NotificationItem& n : list)
                      if (n.type == QLatin1String("message") && !isOpen(n.conversationId)) unread.insert(n.conversationId);
                  m_conversations.setUnread(unread);
              })
        .onFailed(this, [this, epoch](const ApiError& e) {
            if (epoch == m_epoch) setError(e.message());
        });
}

void ChatStore::scheduleConversationsReload() {
    if (m_self != 0 && !m_conversationsTimer.isActive()) m_conversationsTimer.start(500);
}

void ChatStore::scheduleNotificationsReload() {
    if (m_self != 0 && !m_notificationsTimer.isActive()) m_notificationsTimer.start(500);
}

void ChatStore::scheduleConversationRead(qint64 conversationId) {
    m_readQueue.insert(conversationId);
    if (!m_readTimer.isActive()) m_readTimer.start(800);
}

void ChatStore::onMessage(const Message& m, bool viaNotification) {
    if (m_self == 0) return;
    if (!m_conversations.applyMessage(m)) scheduleConversationsReload();  // a conversation we do not know yet
    if (m.userId == m_self) return;                                       // our own echo

    if (isOpen(m.conversationId)) {
        if (viaNotification && m_active) scheduleConversationRead(m.conversationId);
        return;  // the session marks it read/delivered
    }
    if (viaNotification) {
        m_conversations.addUnread(m.conversationId);
        m_rt->markDelivered(m.id);
        scheduleNotificationsReload();
    }
}

void ChatStore::setPollInterval(int ms) {
    m_pollTimer.setInterval(ms);
    if (m_pollTimer.isActive()) m_pollTimer.start();
}

void ChatStore::setAppActive(bool active) {
    const bool regained = active && !m_active;
    m_active = active;
    if (regained && m_self != 0) {  // back from the background: friend requests may have arrived
        loadNotifications();
        scheduleConversationsReload();
    }
    if (m_session) m_session->setActive(active);
}

void ChatStore::openChat(qint64 userId, const QString& displayName, const QString& username, const QString& avatarUrl) {
    if (m_self == 0) return;
    if (m_session) closeChat();
    User peer;
    peer.id = userId;
    peer.displayName = displayName;
    peer.username = username;
    peer.avatarUrl = avatarUrl;
    const Conversation* known = m_conversations.byUser(userId);
    m_session = new ChatSession(m_api, m_rt, m_self, peer, known ? known->id : 0, this);
    m_session->setActive(m_active);
    connect(m_session, &ChatSession::opened, this, [this](qint64 conv) {
        m_conversations.removeUnread(conv);
        scheduleConversationRead(conv);
    });
    connect(m_session, &ChatSession::openFailed, this, [this](const QString& msg) {
        setError(msg);
        closeChat();
    });
    connect(m_session, &ChatSession::messageObserved, this, [this](const Message& m) {
        if (!m_conversations.applyMessage(m)) scheduleConversationsReload();
    });
    connect(m_session, &ChatSession::markedRead, this, [this](qint64 conv) { scheduleConversationRead(conv); });
    emit sessionChanged();
    m_session->start();
}

void ChatStore::closeChat() {
    if (!m_session) return;
    ChatSession* s = m_session;
    m_session = nullptr;
    s->close();
    s->deleteLater();
    emit sessionChanged();
    scheduleConversationsReload();
    scheduleNotificationsReload();
}

void ChatStore::searchUsers(const QString& text) {
    m_lastSearch = text.trimmed();
    const quint64 seq = ++m_searchSeq;
    const quint64 epoch = m_epoch;
    m_userSearch.setLoading(true);
    m_api->users(m_lastSearch)
        .then(this,
              [this, seq, epoch](const QList<User>& users) {
                  if (seq != m_searchSeq || epoch != m_epoch) return;
                  m_userSearch.setUsers(users);
                  m_userSearch.setLoading(false);
              })
        .onFailed(this, [this, seq, epoch](const ApiError& e) {
            if (seq != m_searchSeq || epoch != m_epoch) return;
            m_userSearch.setLoading(false);
            emit actionFinished(false, e.message());
        });
}

void ChatStore::afterRelationshipChange() {
    searchUsers(m_lastSearch);
    loadNotifications();
    loadConversations();
}

void ChatStore::runAction(Task<void> f) {
    const quint64 epoch = m_epoch;
    f.then(this,
           [this, epoch] {
               if (epoch != m_epoch) return;
               afterRelationshipChange();
               emit actionFinished(true, {});
           })
        .onFailed(this, [this](const ApiError& e) { emit actionFinished(false, e.message()); });
}

void ChatStore::requestFriend(qint64 userId) { runAction(m_api->requestFriend(userId)); }
void ChatStore::respondFriend(qint64 userId, bool accept) { runAction(m_api->respondFriend(userId, accept)); }
void ChatStore::setMuted(qint64 userId, bool muted) { runAction(m_api->setMuted(userId, muted)); }
void ChatStore::setBlocked(qint64 userId, bool blocked) { runAction(m_api->setBlocked(userId, blocked)); }

void ChatStore::markNotificationRead(qint64 id) {
    m_notifications.removeById(id);
    m_api->markNotificationRead(id).onFailed(this, [this](const ApiError& e) {
        emit actionFinished(false, e.message());
        scheduleNotificationsReload();
    });
    scheduleNotificationsReload();
}

void ChatStore::markAllNotificationsRead() {
    m_notifications.clear();
    m_conversations.setUnread({});
    m_api->markAllNotificationsRead().onFailed(this, [this](const ApiError& e) {
        emit actionFinished(false, e.message());
        scheduleNotificationsReload();
    });
}

// --- ProfileController ---------------------------------------------------------------

void ProfileController::setStore(ChatStore* s) {
    if (m_store == s) return;
    m_store = s;
    emit storeChanged();
    reload();
}

void ProfileController::setUserId(qint64 id) {
    if (m_userId == id) return;
    m_userId = id;
    emit userIdChanged();
    reload();
}

void ProfileController::reload() {
    if (!m_store || m_userId == 0) return;
    m_loading = true;
    m_error.clear();
    emit changed();
    const qint64 wanted = m_userId;
    m_store->api()
        ->profile(wanted)
        .then(this,
              [this, wanted](const User& u) {
                  if (wanted != m_userId) return;
                  m_user = u;
                  m_loading = false;
                  emit changed();
              })
        .onFailed(this, [this](const ApiError& e) {
            m_loading = false;
            m_error = e.message();
            emit changed();
        });
}

void ProfileController::run(Task<void> f) {
    m_busy = true;
    m_error.clear();
    emit changed();
    f.then(this,
           [this] {
               m_busy = false;
               emit changed();
               if (m_store) m_store->refresh();
               reload();
           })
        .onFailed(this, [this](const ApiError& e) {
            m_busy = false;
            m_error = e.message();
            emit changed();
        });
}

void ProfileController::requestFriend() {
    if (m_store) run(m_store->api()->requestFriend(m_userId));
}
void ProfileController::accept(bool accept) {
    if (m_store) run(m_store->api()->respondFriend(m_userId, accept));
}
void ProfileController::setMuted(bool muted) {
    if (m_store) run(m_store->api()->setMuted(m_userId, muted));
}
void ProfileController::setBlocked(bool blocked) {
    if (m_store) run(m_store->api()->setBlocked(m_userId, blocked));
}
void ProfileController::startChat() {
    if (m_store && m_user.isValid()) m_store->openChat(m_user.id, m_user.displayName, m_user.username, m_user.avatarUrl);
}

}  // namespace synapse
