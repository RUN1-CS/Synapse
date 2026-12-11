// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QHash>
#include <QJsonObject>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QObject>
#include <QSet>
#include <QUrl>
#include <QUrlQuery>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "Async.h"

namespace synapse {

/// REST client for the Synapse backend (`<base>/api/...`).
///
/// Owns the token pair. Refresh is single-flight, happens early (from the JWT
/// `exp` claim) and after a 401, and only a definitive 401/400/403 from
/// /auth/refresh ends the session. 429, 5xx and network failures keep it.
class HttpClient : public QObject {
  Q_OBJECT
public:
  struct Tokens {
    QString access;
    QString refresh;
    bool isEmpty() const { return access.isEmpty() && refresh.isEmpty(); }
  };

  /// The backend rejects an identical POST/PATCH/DELETE (same IP, URL and
  /// body) repeated within 10 s with 409 "Duplicate request" -- including the
  /// retry after a token refresh and re-opening a chat. A throw-away query
  /// parameter makes every attempt distinct. Set to false once the backend
  /// guard is fixed.
  static constexpr bool kBypassDuplicateGuard = true;

  explicit HttpClient(QObject *parent = nullptr);

  void setBaseUrl(const QUrl &url);
  QUrl baseUrl() const { return m_base; }
  /// Base URL as a string without a trailing slash (prefix for /uploads/...).
  QString origin() const;

  void setTokens(const Tokens &tokens);
  Tokens tokens() const { return m_tokens; }
  void clearTokens();

  QFuture<QJsonValue> get(const QString &path, const QUrlQuery &query = {});
  QFuture<QJsonValue> post(const QString &path, const QJsonObject &body = {});
  QFuture<QJsonValue> patch(const QString &path, const QJsonObject &body = {});
  QFuture<QJsonValue> del(const QString &path, const QJsonObject &body = {});
  /// PATCH multipart/form-data with a single file part.
  QFuture<QJsonValue> uploadFile(const QString &path, const QString &field,
                                 const QString &filename,
                                 const QByteArray &bytes);

  /// Current access token, refreshed first if it is about to expire.
  Task<QString> freshAccessToken();
  /// Unconditional refresh (e.g. after the socket server said "unauthorized").
  Task<void> refreshNow();

  /// Abort every request in flight (logout, server change).
  void abortAll();

  QNetworkAccessManager *networkAccessManager() { return &m_nam; }
  static QString userAgent();

signals:
  void tokensRefreshed(const QString &access, const QString &refresh,
                       const QJsonObject &user);
  void sessionExpired();

private:
  struct Spec {
    QByteArray verb;
    QString path;
    QUrlQuery query;
    QByteArray body;
    bool hasBody = false;
    bool auth = true;
    bool multipart = false;
    QString field;
    QString filename;
  };
  using RefreshWaiter = std::function<void(const std::optional<ApiError> &)>;

  QFuture<QJsonValue> request(std::shared_ptr<Spec> spec);
  void execute(std::shared_ptr<Spec> spec, Deferred<QJsonValue> done,
               bool refreshed);
  QNetworkReply *send(const Spec &spec);
  bool needsRefresh() const;
  void refreshThen(RefreshWaiter waiter);
  void startRefresh();
  static ApiError toError(QNetworkReply *reply, int status,
                          const QJsonValue &data);

  QNetworkAccessManager m_nam;
  QUrl m_base;
  Tokens m_tokens;
  quint64 m_epoch = 0; // bumped whenever the app replaces/clears the tokens
  bool m_refreshing = false;
  std::vector<RefreshWaiter> m_waiters;
  QSet<QNetworkReply *> m_inflight;
};

} // namespace synapse
