// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "ListModels.h"

#include <algorithm>

#include "TimeFormat.h"

namespace synapse {

// --- conversations
// ------------------------------------------------------------------

QHash<int, QByteArray> ConversationListModel::roleNames() const {
  return {{ConversationIdRole, "conversationId"},
          {UserIdRole, "userId"},
          {DisplayNameRole, "displayName"},
          {UsernameRole, "username"},
          {AvatarUrlRole, "avatarUrl"},
          {SubtitleRole, "subtitle"},
          {TimeTextRole, "timeText"},
          {UnreadRole, "unread"}};
}

QVariant ConversationListModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_items.size())
    return {};
  const Conversation &c = m_items.at(index.row());
  switch (role) {
  case ConversationIdRole:
    return c.id;
  case UserIdRole:
    return c.userId;
  case DisplayNameRole:
    return c.displayName;
  case UsernameRole:
    return c.username;
  case AvatarUrlRole:
    return c.avatarUrl;
  case SubtitleRole:
    return c.latestContent ? QVariant(QStringLiteral("%1: %2").arg(
                                 c.latestDisplayName, *c.latestContent))
                           : QVariant(tr("Start a conversation"));
  case TimeTextRole:
    return formatTimestamp(c.latestCreatedAt);
  case UnreadRole:
    return m_unread.contains(c.id);
  default:
    return {};
  }
}

bool ConversationListModel::newer(const Conversation &a,
                                  const Conversation &b) {
  if (a.latestCreatedAt.isValid() != b.latestCreatedAt.isValid())
    return a.latestCreatedAt.isValid();
  return a.latestCreatedAt > b.latestCreatedAt;
}

int ConversationListModel::rowOf(qint64 id) const {
  for (int i = 0; i < m_items.size(); ++i)
    if (m_items.at(i).id == id)
      return i;
  return -1;
}

const Conversation *ConversationListModel::byConversation(qint64 id) const {
  const int r = rowOf(id);
  return r < 0 ? nullptr : &m_items.at(r);
}

const Conversation *ConversationListModel::byUser(qint64 userId) const {
  for (const Conversation &c : m_items)
    if (c.userId == userId)
      return &c;
  return nullptr;
}

void ConversationListModel::setConversations(QList<Conversation> items) {
  std::stable_sort(items.begin(), items.end(), newer);
  beginResetModel();
  m_items = std::move(items);
  endResetModel();
  emit countChanged();
}

bool ConversationListModel::applyMessage(const Message &m) {
  const int row = rowOf(m.conversationId);
  if (row < 0)
    return false;
  Conversation c = m_items.at(row);
  if (c.latestCreatedAt.isValid() && m.createdAt < c.latestCreatedAt)
    return true; // stale event
  c.latestContent = m.content;
  c.latestUserId = m.userId;
  c.latestDisplayName = m.displayName;
  c.latestCreatedAt = m.createdAt;
  if (row != 0) {
    beginMoveRows({}, row, row, {}, 0);
    m_items.move(row, 0);
    endMoveRows();
  }
  m_items[0] = c;
  emit dataChanged(index(0), index(0));
  return true;
}

void ConversationListModel::setUnread(const QSet<qint64> &ids) {
  if (ids == m_unread)
    return;
  m_unread = ids;
  if (!m_items.isEmpty())
    emit dataChanged(index(0), index(m_items.size() - 1), {UnreadRole});
  emit unreadChanged();
}

void ConversationListModel::addUnread(qint64 id) {
  if (m_unread.contains(id))
    return;
  m_unread.insert(id);
  const int r = rowOf(id);
  if (r >= 0)
    emit dataChanged(index(r), index(r), {UnreadRole});
  emit unreadChanged();
}

void ConversationListModel::removeUnread(qint64 id) {
  if (!m_unread.remove(id))
    return;
  const int r = rowOf(id);
  if (r >= 0)
    emit dataChanged(index(r), index(r), {UnreadRole});
  emit unreadChanged();
}

void ConversationListModel::clear() {
  beginResetModel();
  m_items.clear();
  m_unread.clear();
  endResetModel();
  emit countChanged();
  emit unreadChanged();
}

// --- notifications
// --------------------------------------------------------------------

QHash<int, QByteArray> NotificationListModel::roleNames() const {
  return {{NotificationIdRole, "notificationId"},
          {TypeRole, "type"},
          {ActorIdRole, "actorId"},
          {ActorNameRole, "actorName"},
          {ActorAvatarRole, "actorAvatar"},
          {TitleRole, "title"},
          {TimeTextRole, "timeText"}};
}

QVariant NotificationListModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_items.size())
    return {};
  const NotificationItem &n = m_items.at(index.row());
  const QString name =
      n.actor.displayName.isEmpty() ? tr("Someone") : n.actor.displayName;
  switch (role) {
  case NotificationIdRole:
    return n.id;
  case TypeRole:
    return n.type;
  case ActorIdRole:
    return n.actor.id;
  case ActorNameRole:
    return name;
  case ActorAvatarRole:
    return n.actor.avatarUrl;
  case TitleRole:
    return n.type == QLatin1String("friend_request")
               ? tr("%1 sent you a friend request").arg(name)
               : tr("%1 sent you a message").arg(name);
  case TimeTextRole:
    return formatTimestamp(n.createdAt);
  default:
    return {};
  }
}

void NotificationListModel::setNotifications(QList<NotificationItem> items) {
  beginResetModel();
  m_items = std::move(items);
  endResetModel();
  emit countChanged();
}

void NotificationListModel::removeConversation(qint64 conversationId) {
  for (int i = m_items.size() - 1; i >= 0; --i) {
    if (m_items.at(i).type == QLatin1String("message") &&
        m_items.at(i).conversationId == conversationId) {
      beginRemoveRows({}, i, i);
      m_items.removeAt(i);
      endRemoveRows();
    }
  }
  emit countChanged();
}

void NotificationListModel::removeById(qint64 id) {
  for (int i = 0; i < m_items.size(); ++i) {
    if (m_items.at(i).id == id) {
      beginRemoveRows({}, i, i);
      m_items.removeAt(i);
      endRemoveRows();
      emit countChanged();
      return;
    }
  }
}

// --- user search
// -------------------------------------------------------------------------

QHash<int, QByteArray> UserSearchModel::roleNames() const {
  return {{UserIdRole, "userId"},
          {DisplayNameRole, "displayName"},
          {UsernameRole, "username"},
          {AvatarUrlRole, "avatarUrl"},
          {FriendStatusRole, "friendStatus"},
          {MutedRole, "muted"},
          {BlockedRole, "blocked"},
          {RelationLabelRole, "relationLabel"}};
}

QVariant UserSearchModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_items.size())
    return {};
  const User &u = m_items.at(index.row());
  switch (role) {
  case UserIdRole:
    return u.id;
  case DisplayNameRole:
    return u.displayName;
  case UsernameRole:
    return u.username;
  case AvatarUrlRole:
    return u.avatarUrl;
  case FriendStatusRole:
    return u.friendStatus;
  case MutedRole:
    return u.muted;
  case BlockedRole:
    return u.blocked || u.blockedByUser;
  case RelationLabelRole:
    if (u.blocked)
      return tr("Blocked");
    if (u.blockedByUser)
      return tr("Unavailable");
    if (u.friendStatus == QLatin1String("accepted"))
      return tr("Friend");
    if (u.friendStatus == QLatin1String("incoming"))
      return tr("Wants to be your friend");
    if (u.friendStatus == QLatin1String("outgoing"))
      return tr("Request sent");
    return QString();
  default:
    return {};
  }
}

void UserSearchModel::setLoading(bool l) {
  if (m_loading == l)
    return;
  m_loading = l;
  emit loadingChanged();
}

void UserSearchModel::setUsers(QList<User> users) {
  beginResetModel();
  m_items = std::move(users);
  endResetModel();
}

// --- sessions
// ----------------------------------------------------------------------------

QHash<int, QByteArray> SessionListModel::roleNames() const {
  return {{SessionIdRole, "sessionId"},
          {DeviceRole, "device"},
          {LastUsedRole, "lastUsed"},
          {CurrentRole, "current"}};
}

QVariant SessionListModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_items.size())
    return {};
  const SessionInfo &s = m_items.at(index.row());
  switch (role) {
  case SessionIdRole:
    return s.id;
  case DeviceRole:
    return s.userAgent.isEmpty() ? tr("Unknown device") : s.userAgent.left(90);
  case LastUsedRole:
    return tr("Last active %1").arg(formatTimestamp(s.lastUsedAt));
  case CurrentRole:
    return s.current;
  default:
    return {};
  }
}

void SessionListModel::setSessions(QList<SessionInfo> items) {
  beginResetModel();
  m_items = std::move(items);
  endResetModel();
}

} // namespace synapse
