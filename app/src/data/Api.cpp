// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "Api.h"

#include <QJsonArray>

#include "core/Json.h"

namespace synapse {

namespace {

constexpr auto Sync = QtFuture::Launch::Sync;

AuthSession parseSession(const QJsonValue &v, const QString &origin) {
  const QJsonObject o = v.toObject();
  if (!o.value(QLatin1String("user")).isObject()) {
    throw ApiError(ApiError::Kind::InvalidResponse,
                   QObject::tr("The server sent an unreadable response"));
  }
  AuthSession s;
  s.user = User::fromJson(o.value(QLatin1String("user")).toObject(), origin);
  s.tokens.access = o.value(QLatin1String("accessToken"))
                        .toString(o.value(QLatin1String("token")).toString());
  s.tokens.refresh = o.value(QLatin1String("refreshToken")).toString();
  return s;
}

User parseUser(const QJsonValue &v, const QString &origin) {
  const QJsonObject o = v.toObject();
  if (!o.value(QLatin1String("user")).isObject()) {
    throw ApiError(ApiError::Kind::InvalidResponse,
                   QObject::tr("The server sent an unreadable response"));
  }
  return User::fromJson(o.value(QLatin1String("user")).toObject(), origin);
}

template <class T, class F>
QFuture<QList<T>> mapArray(QFuture<QJsonValue> f, F fn) {
  return f.then(Sync, [fn](const QJsonValue &v) {
    QList<T> out;
    const QJsonArray arr = v.toArray();
    out.reserve(arr.size());
    for (const QJsonValue &item : arr)
      out.append(fn(item.toObject()));
    return out;
  });
}

QFuture<void> discard(QFuture<QJsonValue> f) {
  return f.then(Sync, [](const QJsonValue &) {});
}

} // namespace

// --- auth
// ------------------------------------------------------------------------

Task<AuthSession> AuthApi::authCall(const QString &path,
                                    const QJsonObject &body, bool patch) {
  const QString origin = m_http->origin();
  QFuture<QJsonValue> f =
      patch ? m_http->patch(path, body) : m_http->post(path, body);
  return f.then(
      Sync, [origin](const QJsonValue &v) { return parseSession(v, origin); });
}

Task<AuthSession> AuthApi::login(const QString &username,
                                 const QString &password) {
  return authCall(QStringLiteral("/auth/login"),
                  {{QStringLiteral("username"), username},
                   {QStringLiteral("password"), password}},
                  false);
}

Task<AuthSession> AuthApi::registerAccount(const QString &username,
                                           const QString &password) {
  return authCall(QStringLiteral("/auth/register"),
                  {{QStringLiteral("username"), username},
                   {QStringLiteral("password"), password}},
                  false);
}

Task<AuthSession> AuthApi::changePassword(const QString &current,
                                          const QString &next) {
  return authCall(QStringLiteral("/auth/me/password"),
                  {{QStringLiteral("currentPassword"), current},
                   {QStringLiteral("newPassword"), next}},
                  true);
}

Task<User> AuthApi::updateDisplayName(const QString &name) {
  const QString origin = m_http->origin();
  return m_http
      ->patch(QStringLiteral("/auth/me"),
              {{QStringLiteral("displayName"), name}})
      .then(Sync,
            [origin](const QJsonValue &v) { return parseUser(v, origin); });
}

Task<User> AuthApi::updateBio(const QString &bio) {
  const QString origin = m_http->origin();
  return m_http
      ->patch(QStringLiteral("/auth/me/bio"), {{QStringLiteral("bio"), bio}})
      .then(Sync,
            [origin](const QJsonValue &v) { return parseUser(v, origin); });
}

Task<User> AuthApi::updateAvatar(const QString &filename,
                                 const QByteArray &bytes) {
  const QString origin = m_http->origin();
  return m_http
      ->uploadFile(QStringLiteral("/auth/me/avatar"), QStringLiteral("avatar"),
                   filename, bytes)
      .then(Sync,
            [origin](const QJsonValue &v) { return parseUser(v, origin); });
}

Task<void> AuthApi::logout() {
  return discard(m_http->post(QStringLiteral("/auth/logout")));
}

Task<void> AuthApi::logoutAll() {
  return discard(m_http->post(QStringLiteral("/auth/logout-all")));
}

Task<void> AuthApi::deleteAccount(const QString &password) {
  return discard(m_http->del(QStringLiteral("/auth/me"),
                             {{QStringLiteral("password"), password}}));
}

Task<QList<SessionInfo>> AuthApi::sessions() {
  return mapArray<SessionInfo>(
      m_http->get(QStringLiteral("/auth/sessions")),
      [](const QJsonObject &o) { return SessionInfo::fromJson(o); });
}

Task<void> AuthApi::revokeSession(const QString &id) {
  return discard(m_http->del(QStringLiteral("/auth/sessions/") + id));
}

// --- chat
// ---------------------------------------------------------------------------

Task<QList<Conversation>> HttpChatApi::conversations() {
  const QString origin = m_http->origin();
  return mapArray<Conversation>(m_http->get(QStringLiteral("/conversations")),
                                [origin](const QJsonObject &o) {
                                  return Conversation::fromJson(o, origin);
                                });
}

Task<QList<User>> HttpChatApi::users(const QString &search) {
  const QString origin = m_http->origin();
  QUrlQuery q;
  if (!search.isEmpty())
    q.addQueryItem(QStringLiteral("search"), search);
  return mapArray<User>(
      m_http->get(QStringLiteral("/conversations/users"), q),
      [origin](const QJsonObject &o) { return User::fromJson(o, origin); });
}

Task<User> HttpChatApi::profile(qint64 userId) {
  const QString origin = m_http->origin();
  return m_http->get(QStringLiteral("/conversations/users/%1").arg(userId))
      .then(Sync, [origin](const QJsonValue &v) {
        return User::fromJson(v.toObject(), origin);
      });
}

Task<qint64> HttpChatApi::openConversation(qint64 userId) {
  return m_http
      ->post(QStringLiteral("/conversations"),
             {{QStringLiteral("userId"), userId}})
      .then(Sync, [](const QJsonValue &v) {
        const qint64 id = json::toInt(v.toObject().value(QLatin1String("id")));
        if (id <= 0) {
          throw ApiError(ApiError::Kind::InvalidResponse,
                         QObject::tr("The server sent an unreadable response"));
        }
        return id;
      });
}

Task<QList<Message>> HttpChatApi::messages(qint64 conversationId, int limit,
                                           std::optional<qint64> before,
                                           std::optional<qint64> after) {
  const QString origin = m_http->origin();
  QUrlQuery q;
  q.addQueryItem(QStringLiteral("limit"), QString::number(limit));
  if (before)
    q.addQueryItem(QStringLiteral("before"), QString::number(*before));
  if (after)
    q.addQueryItem(QStringLiteral("after"), QString::number(*after));
  return mapArray<Message>(
      m_http->get(
          QStringLiteral("/conversations/%1/messages").arg(conversationId), q),
      [origin](const QJsonObject &o) { return Message::fromJson(o, origin); });
}

Task<QList<NotificationItem>> HttpChatApi::notifications() {
  const QString origin = m_http->origin();
  return mapArray<NotificationItem>(
      m_http->get(QStringLiteral("/notifications")),
      [origin](const QJsonObject &o) {
        return NotificationItem::fromJson(o, origin);
      });
}

Task<void> HttpChatApi::markNotificationRead(qint64 id) {
  return discard(
      m_http->patch(QStringLiteral("/notifications/%1/read").arg(id)));
}

Task<void>
HttpChatApi::markConversationNotificationsRead(qint64 conversationId) {
  return discard(
      m_http->patch(QStringLiteral("/notifications/conversation/%1/read")
                        .arg(conversationId)));
}

Task<void> HttpChatApi::markAllNotificationsRead() {
  return discard(m_http->patch(QStringLiteral("/notifications/read-all")));
}

Task<void> HttpChatApi::requestFriend(qint64 userId) {
  return discard(m_http->post(QStringLiteral("/conversations/friends/requests"),
                              {{QStringLiteral("userId"), userId}}));
}

Task<void> HttpChatApi::respondFriend(qint64 userId, bool accept) {
  return discard(m_http->patch(
      QStringLiteral("/conversations/friends/requests/%1").arg(userId),
      {{QStringLiteral("accept"), accept}}));
}

Task<void> HttpChatApi::setMuted(qint64 userId, bool muted) {
  return discard(m_http->patch(
      QStringLiteral("/conversations/friends/%1/mute").arg(userId),
      {{QStringLiteral("muted"), muted}}));
}

Task<void> HttpChatApi::setBlocked(qint64 userId, bool blocked) {
  return discard(m_http->patch(
      QStringLiteral("/conversations/friends/%1/block").arg(userId),
      {{QStringLiteral("blocked"), blocked}}));
}

} // namespace synapse
