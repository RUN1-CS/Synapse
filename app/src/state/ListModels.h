// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QAbstractListModel>
#include <QSet>

#include "data/Dtos.h"

namespace synapse {

class ConversationListModel : public QAbstractListModel {
  Q_OBJECT
  Q_PROPERTY(int count READ count NOTIFY countChanged)
  Q_PROPERTY(int unreadCount READ unreadCount NOTIFY unreadChanged)
public:
  enum Role {
    ConversationIdRole = Qt::UserRole + 1,
    UserIdRole,
    DisplayNameRole,
    UsernameRole,
    AvatarUrlRole,
    SubtitleRole,
    TimeTextRole,
    UnreadRole,
  };
  explicit ConversationListModel(QObject *parent = nullptr)
      : QAbstractListModel(parent) {}

  int rowCount(const QModelIndex &parent = {}) const override {
    return parent.isValid() ? 0 : m_items.size();
  }
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int count() const { return m_items.size(); }
  int unreadCount() const { return m_unread.size(); }
  const QList<Conversation> &items() const { return m_items; }
  const Conversation *byConversation(qint64 id) const;
  const Conversation *byUser(qint64 userId) const;

  void setConversations(QList<Conversation> items);
  /// Updates the preview and moves the conversation to the top. false: unknown
  /// conversation.
  bool applyMessage(const Message &m);
  void setUnread(const QSet<qint64> &ids);
  void addUnread(qint64 conversationId);
  void removeUnread(qint64 conversationId);
  bool isUnread(qint64 id) const { return m_unread.contains(id); }
  void clear();

signals:
  void countChanged();
  void unreadChanged();

private:
  int rowOf(qint64 conversationId) const;
  static bool newer(const Conversation &a, const Conversation &b);
  QList<Conversation> m_items;
  QSet<qint64> m_unread;
};

class NotificationListModel : public QAbstractListModel {
  Q_OBJECT
  Q_PROPERTY(int count READ count NOTIFY countChanged)
public:
  enum Role {
    NotificationIdRole = Qt::UserRole + 1,
    TypeRole,
    ActorIdRole,
    ActorNameRole,
    ActorAvatarRole,
    TitleRole,
    TimeTextRole
  };
  explicit NotificationListModel(QObject *parent = nullptr)
      : QAbstractListModel(parent) {}

  int rowCount(const QModelIndex &parent = {}) const override {
    return parent.isValid() ? 0 : m_items.size();
  }
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  int count() const { return m_items.size(); }
  const QList<NotificationItem> &items() const { return m_items; }
  void setNotifications(QList<NotificationItem> items);
  void removeConversation(qint64 conversationId);
  void removeById(qint64 id);
  void clear() { setNotifications({}); }

signals:
  void countChanged();

private:
  QList<NotificationItem> m_items;
};

class UserSearchModel : public QAbstractListModel {
  Q_OBJECT
  Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
public:
  enum Role {
    UserIdRole = Qt::UserRole + 1,
    DisplayNameRole,
    UsernameRole,
    AvatarUrlRole,
    FriendStatusRole,
    MutedRole,
    BlockedRole,
    RelationLabelRole
  };
  explicit UserSearchModel(QObject *parent = nullptr)
      : QAbstractListModel(parent) {}

  int rowCount(const QModelIndex &parent = {}) const override {
    return parent.isValid() ? 0 : m_items.size();
  }
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  bool loading() const { return m_loading; }
  void setLoading(bool l);
  void setUsers(QList<User> users);
  const QList<User> &items() const { return m_items; }

signals:
  void loadingChanged();

private:
  QList<User> m_items;
  bool m_loading = false;
};

class SessionListModel : public QAbstractListModel {
  Q_OBJECT
public:
  enum Role {
    SessionIdRole = Qt::UserRole + 1,
    DeviceRole,
    LastUsedRole,
    CurrentRole
  };
  explicit SessionListModel(QObject *parent = nullptr)
      : QAbstractListModel(parent) {}

  int rowCount(const QModelIndex &parent = {}) const override {
    return parent.isValid() ? 0 : m_items.size();
  }
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  void setSessions(QList<SessionInfo> items);

private:
  QList<SessionInfo> m_items;
};

} // namespace synapse
