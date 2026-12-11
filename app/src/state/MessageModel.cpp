// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "MessageModel.h"

#include "TimeFormat.h"

namespace synapse {

MessageModel::MessageModel(qint64 selfUserId, QObject *parent)
    : QAbstractListModel(parent), m_self(selfUserId) {}

QHash<int, QByteArray> MessageModel::roleNames() const {
  return {{MessageIdRole, "messageId"}, {TextRole, "text"},
          {MineRole, "mine"},           {SenderRole, "sender"},
          {AvatarUrlRole, "avatarUrl"}, {UserIdRole, "userId"},
          {StateRole, "state"},         {TimeTextRole, "timeText"},
          {ClientIdRole, "clientId"},   {FailureRole, "failure"}};
}

QString MessageModel::stateName(DeliveryState s) {
  switch (s) {
  case DeliveryState::Pending:
    return QStringLiteral("pending");
  case DeliveryState::Failed:
    return QStringLiteral("failed");
  case DeliveryState::Sent:
    return QStringLiteral("sent");
  case DeliveryState::Delivered:
    return QStringLiteral("delivered");
  case DeliveryState::Read:
    return QStringLiteral("read");
  }
  return {};
}

QVariant MessageModel::data(const QModelIndex &index, int role) const {
  if (!index.isValid() || index.row() >= m_items.size())
    return {};
  const Message &m = m_items.at(index.row());
  switch (role) {
  case MessageIdRole:
    return m.id;
  case TextRole:
    return m.content;
  case MineRole:
    return m.userId == m_self;
  case SenderRole:
    return m.displayName;
  case AvatarUrlRole:
    return m.avatarUrl;
  case UserIdRole:
    return m.userId;
  case StateRole:
    return stateName(m.state);
  case TimeTextRole:
    return formatTimestamp(m.createdAt);
  case ClientIdRole:
    return m.clientMessageId;
  case FailureRole:
    return m.failureReason;
  default:
    return {};
  }
}

int MessageModel::localCount() const {
  int n = 0;
  while (n < m_items.size() && m_items.at(n).isLocal())
    ++n;
  return n;
}

int MessageModel::indexOfServer(qint64 id) const {
  for (int i = localCount(); i < m_items.size(); ++i) {
    if (m_items.at(i).id == id)
      return i;
    if (m_items.at(i).id < id)
      return -1; // sorted descending
  }
  return -1;
}

int MessageModel::indexOfLocal(const QString &clientId) const {
  const int n = localCount();
  for (int i = 0; i < n; ++i)
    if (m_items.at(i).clientMessageId == clientId)
      return i;
  return -1;
}

void MessageModel::setHistory(const QList<Message> &ascending) {
  QList<Message> next;
  const int locals = localCount();
  for (int i = 0; i < locals; ++i) {
    // a local message the server already has is superseded by the server copy
    bool known = false;
    for (const Message &s : ascending)
      if (!m_items.at(i).clientMessageId.isEmpty() &&
          s.clientMessageId == m_items.at(i).clientMessageId)
        known = true;
    if (!known)
      next.append(m_items.at(i));
  }
  for (auto it = ascending.crbegin(); it != ascending.crend(); ++it)
    next.append(*it);
  beginResetModel();
  m_items = next;
  endResetModel();
}

void MessageModel::appendOlder(const QList<Message> &ascending) {
  QList<Message> fresh;
  for (auto it = ascending.crbegin(); it != ascending.crend(); ++it) {
    if (indexOfServer(it->id) < 0)
      fresh.append(*it);
  }
  if (fresh.isEmpty())
    return;
  beginInsertRows({}, m_items.size(), m_items.size() + fresh.size() - 1);
  m_items.append(fresh);
  endInsertRows();
}

bool MessageModel::insertServer(const Message &m) {
  const int existing = indexOfServer(m.id);
  if (existing >= 0) {
    Message &cur = m_items[existing];
    if (m.state > cur.state)
      cur.state = m.state;
    cur.content = m.content;
    emit dataChanged(index(existing), index(existing));
    return false;
  }
  if (!m.clientMessageId.isEmpty())
    removeLocal(m.clientMessageId);
  int pos = localCount();
  while (pos < m_items.size() && m_items.at(pos).id > m.id)
    ++pos;
  beginInsertRows({}, pos, pos);
  m_items.insert(pos, m);
  endInsertRows();
  return true;
}

void MessageModel::addLocal(const Message &m) {
  beginInsertRows({}, 0, 0);
  m_items.prepend(m);
  endInsertRows();
}

bool MessageModel::updateLocal(const QString &clientId, DeliveryState state,
                               const QString &reason) {
  const int i = indexOfLocal(clientId);
  if (i < 0)
    return false;
  m_items[i].state = state;
  m_items[i].failureReason = reason;
  emit dataChanged(index(i), index(i), {StateRole, FailureRole});
  return true;
}

bool MessageModel::removeLocal(const QString &clientId) {
  const int i = indexOfLocal(clientId);
  if (i < 0)
    return false;
  beginRemoveRows({}, i, i);
  m_items.removeAt(i);
  endRemoveRows();
  return true;
}

std::optional<Message> MessageModel::local(const QString &clientId) const {
  const int i = indexOfLocal(clientId);
  if (i < 0)
    return std::nullopt;
  return m_items.at(i);
}

QList<Message> MessageModel::localMessages() const {
  return m_items.mid(0, localCount());
}

void MessageModel::applyStatus(const MessageStatusEvent &e) {
  const int first = localCount();
  for (int i = first; i < m_items.size(); ++i) {
    Message &m = m_items[i];
    if (m.userId != m_self)
      continue;
    const bool hit = e.state == DeliveryState::Read
                         ? m.id <= e.messageId // read receipts are cumulative
                         : m.id == e.messageId;
    if (hit && m.state < e.state) {
      m.state = e.state;
      emit dataChanged(index(i), index(i), {StateRole});
    }
  }
}

std::optional<qint64> MessageModel::newestServerId() const {
  const int n = localCount();
  return n < m_items.size() ? std::optional<qint64>(m_items.at(n).id)
                            : std::nullopt;
}

std::optional<qint64> MessageModel::oldestServerId() const {
  return serverCount() > 0 ? std::optional<qint64>(m_items.last().id)
                           : std::nullopt;
}

std::optional<qint64> MessageModel::newestIncomingId() const {
  for (int i = localCount(); i < m_items.size(); ++i)
    if (m_items.at(i).userId != m_self)
      return m_items.at(i).id;
  return std::nullopt;
}

void MessageModel::clear() {
  beginResetModel();
  m_items.clear();
  endResetModel();
}

} // namespace synapse
