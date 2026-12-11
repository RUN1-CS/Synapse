// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include "core/Async.h"
#include <QFuture>
#include <QList>
#include <optional>

#include "Dtos.h"
#include "core/HttpClient.h"

namespace synapse {

struct AuthSession {
  User user;
  HttpClient::Tokens tokens;
};

/// /api/auth/*
class AuthApi {
public:
  explicit AuthApi(HttpClient *http) : m_http(http) {}

  Task<AuthSession> login(const QString &username, const QString &password);
  Task<AuthSession> registerAccount(const QString &username,
                                    const QString &password);
  Task<AuthSession> changePassword(const QString &current, const QString &next);
  Task<User> updateDisplayName(const QString &name);
  Task<User> updateBio(const QString &bio);
  Task<User> updateAvatar(const QString &filename, const QByteArray &bytes);
  Task<void> logout();
  Task<void> logoutAll();
  Task<void> deleteAccount(const QString &password);
  Task<QList<SessionInfo>> sessions();
  Task<void> revokeSession(const QString &id);

private:
  Task<AuthSession> authCall(const QString &path, const QJsonObject &body,
                             bool patch);
  HttpClient *m_http;
};

/// Everything the chat screens need from the server. Abstract so state objects
/// can be tested against a fake.
class IChatApi {
public:
  virtual ~IChatApi() = default;
  virtual Task<QList<Conversation>> conversations() = 0;
  virtual Task<QList<User>> users(const QString &search) = 0;
  virtual Task<User> profile(qint64 userId) = 0;
  /// Get-or-create the direct conversation with a friend.
  virtual Task<qint64> openConversation(qint64 userId) = 0;
  /// before/after are message ids; `after` returns ascending, otherwise the
  /// newest `limit` messages (ascending) older than `before`.
  virtual Task<QList<Message>> messages(qint64 conversationId, int limit,
                                        std::optional<qint64> before,
                                        std::optional<qint64> after) = 0;
  virtual Task<QList<NotificationItem>> notifications() = 0;
  virtual Task<void> markNotificationRead(qint64 id) = 0;
  virtual Task<void>
  markConversationNotificationsRead(qint64 conversationId) = 0;
  virtual Task<void> markAllNotificationsRead() = 0;
  virtual Task<void> requestFriend(qint64 userId) = 0;
  virtual Task<void> respondFriend(qint64 userId, bool accept) = 0;
  virtual Task<void> setMuted(qint64 userId, bool muted) = 0;
  virtual Task<void> setBlocked(qint64 userId, bool blocked) = 0;
};

class HttpChatApi : public IChatApi {
public:
  explicit HttpChatApi(HttpClient *http) : m_http(http) {}

  Task<QList<Conversation>> conversations() override;
  Task<QList<User>> users(const QString &search) override;
  Task<User> profile(qint64 userId) override;
  Task<qint64> openConversation(qint64 userId) override;
  Task<QList<Message>> messages(qint64 conversationId, int limit,
                                std::optional<qint64> before,
                                std::optional<qint64> after) override;
  Task<QList<NotificationItem>> notifications() override;
  Task<void> markNotificationRead(qint64 id) override;
  Task<void> markConversationNotificationsRead(qint64 conversationId) override;
  Task<void> markAllNotificationsRead() override;
  Task<void> requestFriend(qint64 userId) override;
  Task<void> respondFriend(qint64 userId, bool accept) override;
  Task<void> setMuted(qint64 userId, bool muted) override;
  Task<void> setBlocked(qint64 userId, bool blocked) override;

private:
  HttpClient *m_http;
};

} // namespace synapse
