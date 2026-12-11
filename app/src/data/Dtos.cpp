// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "Dtos.h"

#include "core/Json.h"

namespace synapse {

using namespace json;

User User::fromJson(const QJsonObject &o, const QString &origin) {
  User u;
  u.id = toInt(o.value(QLatin1String("id")));
  u.username = toString(o.value(QLatin1String("username")));
  QJsonValue name = o.value(QLatin1String("displayName"));
  if (name.isNull() || name.isUndefined())
    name = o.value(QLatin1String("display_name"));
  u.displayName = toString(name, u.username);
  QJsonValue avatar = o.value(QLatin1String("avatarUrl"));
  if (avatar.isNull() || avatar.isUndefined())
    avatar = o.value(QLatin1String("avatar_url"));
  u.avatarUrl = absoluteUrl(avatar, origin);
  u.bio = toString(o.value(QLatin1String("bio")));
  u.friendStatus =
      toString(o.value(QLatin1String("friendStatus")), QStringLiteral("none"));
  u.muted = o.value(QLatin1String("muted")).toBool();
  u.blocked = o.value(QLatin1String("blocked")).toBool();
  u.blockedByUser = o.value(QLatin1String("blockedByUser")).toBool();
  return u;
}

QJsonObject User::toJson() const {
  return {{QStringLiteral("id"), id},
          {QStringLiteral("username"), username},
          {QStringLiteral("displayName"), displayName},
          {QStringLiteral("avatarUrl"), avatarUrl},
          {QStringLiteral("bio"), bio}};
}

Conversation Conversation::fromJson(const QJsonObject &o,
                                    const QString &origin) {
  Conversation c;
  c.id = toInt(o.value(QLatin1String("id")));
  c.userId = toInt(o.value(QLatin1String("userId")));
  c.username = toString(o.value(QLatin1String("username")));
  c.displayName = toString(o.value(QLatin1String("displayName")), c.username);
  c.avatarUrl = absoluteUrl(o.value(QLatin1String("avatarUrl")), origin);
  c.latestContent = toOptString(o.value(QLatin1String("latestContent")));
  c.latestUserId = toInt(o.value(QLatin1String("latestUserId")));
  c.latestDisplayName =
      toString(o.value(QLatin1String("latestDisplayName")),
               toString(o.value(QLatin1String("latestUsername"))));
  c.latestCreatedAt = toDate(o.value(QLatin1String("latestCreatedAt")));
  return c;
}

DeliveryState deliveryStateFromString(const QString &s) {
  if (s == QLatin1String("read"))
    return DeliveryState::Read;
  if (s == QLatin1String("delivered"))
    return DeliveryState::Delivered;
  return DeliveryState::Sent;
}

Message Message::fromJson(const QJsonObject &o, const QString &origin) {
  Message m;
  m.id = toInt(o.value(QLatin1String("id")));
  m.conversationId = toInt(o.value(QLatin1String("conversationId")));
  m.userId = toInt(o.value(QLatin1String("userId")));
  m.username = toString(o.value(QLatin1String("username")));
  m.displayName = toString(o.value(QLatin1String("displayName")), m.username);
  m.avatarUrl = absoluteUrl(o.value(QLatin1String("avatarUrl")), origin);
  m.clientMessageId = toString(o.value(QLatin1String("clientMessageId")));
  m.content = toString(o.value(QLatin1String("content")));
  m.createdAt = toDate(o.value(QLatin1String("createdAt")));
  if (!m.createdAt.isValid())
    m.createdAt = QDateTime::currentDateTime();
  m.state = deliveryStateFromString(toString(o.value(QLatin1String("status"))));
  return m;
}

MessageStatusEvent MessageStatusEvent::fromJson(const QJsonObject &o) {
  MessageStatusEvent e;
  e.messageId = toInt(o.value(QLatin1String("messageId")));
  e.conversationId = toInt(o.value(QLatin1String("conversationId")));
  e.state = deliveryStateFromString(toString(o.value(QLatin1String("status"))));
  return e;
}

NotificationItem NotificationItem::fromJson(const QJsonObject &o,
                                            const QString &origin) {
  NotificationItem n;
  n.id = toInt(o.value(QLatin1String("id")));
  n.type = toString(o.value(QLatin1String("type")));
  QJsonObject actor =
      o; // the actor's fields are inlined; "id" is the notification's
  actor.insert(QStringLiteral("id"), o.value(QLatin1String("actorId")));
  n.actor = User::fromJson(actor, origin);
  n.friendRequestId = toInt(o.value(QLatin1String("friendRequestId")));
  n.conversationId = toInt(o.value(QLatin1String("conversationId")));
  n.createdAt = toDate(o.value(QLatin1String("createdAt")));
  return n;
}

SessionInfo SessionInfo::fromJson(const QJsonObject &o) {
  SessionInfo s;
  s.id = toString(o.value(QLatin1String("id")));
  s.createdAt = toDate(o.value(QLatin1String("createdAt")));
  s.lastUsedAt = toDate(o.value(QLatin1String("lastUsedAt")));
  s.expiresAt = toDate(o.value(QLatin1String("expiresAt")));
  s.userAgent = toString(o.value(QLatin1String("userAgent")));
  s.current = o.value(QLatin1String("current")).toBool();
  return s;
}

} // namespace synapse
