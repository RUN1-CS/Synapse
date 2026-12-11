// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "HttpClient.h"

#include <QCoreApplication>
#include <QHttpMultiPart>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeDatabase>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUuid>

#include "Jwt.h"

namespace synapse {

namespace {
constexpr int kTransferTimeoutMs = 30000;
constexpr int kRefreshLeewaySecs = 20;
} // namespace

HttpClient::HttpClient(QObject *parent) : QObject(parent) {
  m_base = QUrl(QStringLiteral("http://localhost:3000"));
}

QString HttpClient::userAgent() {
  return QStringLiteral("Synapse-Qt/%1 (Linux)")
      .arg(QCoreApplication::applicationVersion().isEmpty()
               ? QStringLiteral("dev")
               : QCoreApplication::applicationVersion());
}

void HttpClient::setBaseUrl(const QUrl &url) {
  m_base = url;
  QString p = m_base.path();
  while (p.endsWith('/'))
    p.chop(1);
  m_base.setPath(p);
}

QString HttpClient::origin() const {
  return m_base.toString(QUrl::StripTrailingSlash | QUrl::RemoveQuery |
                         QUrl::RemoveFragment);
}

void HttpClient::setTokens(const Tokens &tokens) {
  m_tokens = tokens;
  ++m_epoch;
}

void HttpClient::clearTokens() {
  m_tokens = {};
  ++m_epoch;
}

// --- public verbs
// --------------------------------------------------------------

QFuture<QJsonValue> HttpClient::get(const QString &path,
                                    const QUrlQuery &query) {
  auto s = std::make_shared<Spec>();
  s->verb = "GET";
  s->path = path;
  s->query = query;
  return request(s);
}

QFuture<QJsonValue> HttpClient::post(const QString &path,
                                     const QJsonObject &body) {
  auto s = std::make_shared<Spec>();
  s->verb = "POST";
  s->path = path;
  s->body = QJsonDocument(body).toJson(QJsonDocument::Compact);
  s->hasBody = true;
  s->auth = path != QLatin1String("/auth/login") &&
            path != QLatin1String("/auth/register") &&
            path != QLatin1String("/auth/refresh");
  return request(s);
}

QFuture<QJsonValue> HttpClient::patch(const QString &path,
                                      const QJsonObject &body) {
  auto s = std::make_shared<Spec>();
  s->verb = "PATCH";
  s->path = path;
  s->body = QJsonDocument(body).toJson(QJsonDocument::Compact);
  s->hasBody = true;
  return request(s);
}

QFuture<QJsonValue> HttpClient::del(const QString &path,
                                    const QJsonObject &body) {
  auto s = std::make_shared<Spec>();
  s->verb = "DELETE";
  s->path = path;
  if (!body.isEmpty()) {
    s->body = QJsonDocument(body).toJson(QJsonDocument::Compact);
    s->hasBody = true;
  }
  return request(s);
}

QFuture<QJsonValue> HttpClient::uploadFile(const QString &path,
                                           const QString &field,
                                           const QString &filename,
                                           const QByteArray &bytes) {
  auto s = std::make_shared<Spec>();
  s->verb = "PATCH";
  s->path = path;
  s->multipart = true;
  s->field = field;
  s->filename = filename;
  s->body = bytes;
  s->hasBody = true;
  return request(s);
}

QFuture<QJsonValue> HttpClient::request(std::shared_ptr<Spec> spec) {
  Deferred<QJsonValue> done;
  execute(std::move(spec), done, /*refreshed=*/false);
  return done.future();
}

// --- request pipeline
// ------------------------------------------------------------

bool HttpClient::needsRefresh() const {
  if (m_tokens.refresh.isEmpty())
    return false;
  if (m_tokens.access.isEmpty())
    return true;
  const auto exp = jwt::expiry(m_tokens.access);
  return exp &&
         QDateTime::currentDateTimeUtc().secsTo(*exp) < kRefreshLeewaySecs;
}

QNetworkReply *HttpClient::send(const Spec &spec) {
  QUrl url = m_base;
  url.setPath(url.path() + QStringLiteral("/api") + spec.path);
  QUrlQuery query = spec.query;
  if (kBypassDuplicateGuard && spec.verb != "GET") {
    query.addQueryItem(QStringLiteral("rid"),
                       QUuid::createUuid().toString(QUuid::WithoutBraces));
  }
  if (!query.isEmpty())
    url.setQuery(query);

  QNetworkRequest req(url);
  req.setTransferTimeout(kTransferTimeoutMs);
  req.setHeader(QNetworkRequest::UserAgentHeader, userAgent());
  req.setRawHeader("Accept", "application/json");
  if (spec.auth && !m_tokens.access.isEmpty()) {
    req.setRawHeader("Authorization", "Bearer " + m_tokens.access.toUtf8());
  }

  if (spec.multipart) {
    auto *mp = new QHttpMultiPart(QHttpMultiPart::FormDataType);
    QHttpPart part;
    const QString mime =
        QMimeDatabase()
            .mimeTypeForFile(spec.filename, QMimeDatabase::MatchExtension)
            .name();
    part.setHeader(QNetworkRequest::ContentTypeHeader, mime);
    part.setHeader(QNetworkRequest::ContentDispositionHeader,
                   QStringLiteral("form-data; name=\"%1\"; filename=\"%2\"")
                       .arg(spec.field, spec.filename));
    part.setBody(spec.body);
    mp->append(part);
    QNetworkReply *reply = m_nam.sendCustomRequest(req, spec.verb, mp);
    mp->setParent(reply);
    return reply;
  }
  if (spec.hasBody)
    req.setHeader(QNetworkRequest::ContentTypeHeader,
                  QStringLiteral("application/json"));
  if (spec.verb == "GET")
    return m_nam.get(req);
  return m_nam.sendCustomRequest(req, spec.verb,
                                 spec.hasBody ? spec.body : QByteArray());
}

ApiError HttpClient::toError(QNetworkReply *reply, int status,
                             const QJsonValue &data) {
  using Kind = ApiError::Kind;
  if (status == 0) {
    switch (reply->error()) {
    case QNetworkReply::TimeoutError:
      return {Kind::Timeout, tr("The server took too long to respond")};
    case QNetworkReply::OperationCanceledError:
      return {Kind::Canceled, tr("Request canceled")};
    default:
      return {Kind::Network, tr("Could not reach the server")};
    }
  }
  QString message =
      data.isObject() ? data.toObject().value(QLatin1String("error")).toString()
                      : QString();
  if (message.isEmpty())
    message = tr("Request failed (%1)").arg(status);
  if (status == 401)
    return {Kind::Unauthorized, message, status};
  if (status == 429)
    return {Kind::RateLimited, message, status};
  if (status >= 500)
    return {Kind::Server, message, status};
  return {Kind::Client, message, status};
}

void HttpClient::execute(std::shared_ptr<Spec> spec, Deferred<QJsonValue> done,
                         bool refreshed) {
  if (spec->auth && !refreshed && needsRefresh()) {
    refreshThen([this, spec, done](const std::optional<ApiError> &err) {
      if (err)
        done.reject(*err);
      else
        execute(spec, done, /*refreshed=*/true);
    });
    return;
  }

  QNetworkReply *reply = send(*spec);
  m_inflight.insert(reply);
  connect(
      reply, &QNetworkReply::finished, this,
      [this, reply, spec, done, refreshed] {
        m_inflight.remove(reply);
        reply->deleteLater();
        const int status =
            reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        QJsonValue data;
        bool parsed = true;
        if (!body.isEmpty()) {
          QJsonParseError pe;
          const QJsonDocument doc = QJsonDocument::fromJson(body, &pe);
          if (pe.error == QJsonParseError::NoError) {
            data = doc.isArray() ? QJsonValue(doc.array())
                                 : QJsonValue(doc.object());
          } else {
            parsed = false;
          }
        }

        if (status == 401 && spec->auth && !refreshed &&
            !m_tokens.refresh.isEmpty()) {
          const ApiError original = toError(reply, status, data);
          refreshThen([this, spec, done,
                       original](const std::optional<ApiError> &err) {
            if (err)
              done.reject(err->kind() == ApiError::Kind::Unauthorized ? original
                                                                      : *err);
            else
              execute(spec, done, /*refreshed=*/true);
          });
          return;
        }
        if (status >= 200 && status < 300) {
          if (!parsed) {
            done.reject({ApiError::Kind::InvalidResponse,
                         tr("The server sent an unreadable response"), status});
          } else {
            done.resolve(data);
          }
          return;
        }
        done.reject(toError(reply, status, parsed ? data : QJsonValue()));
      });
}

// --- token refresh
// -----------------------------------------------------------------

void HttpClient::refreshThen(RefreshWaiter waiter) {
  m_waiters.push_back(std::move(waiter));
  if (!m_refreshing)
    startRefresh();
}

void HttpClient::startRefresh() {
  m_refreshing = true;
  const quint64 epoch = m_epoch;
  Spec s;
  s.verb = "POST";
  s.path = QStringLiteral("/auth/refresh");
  s.auth = false;
  s.hasBody = true;
  s.body = QJsonDocument(
               QJsonObject{{QStringLiteral("refreshToken"), m_tokens.refresh}})
               .toJson(QJsonDocument::Compact);

  QNetworkReply *reply = send(s);
  m_inflight.insert(reply);
  connect(reply, &QNetworkReply::finished, this, [this, reply, epoch] {
    m_inflight.remove(reply);
    reply->deleteLater();
    m_refreshing = false;
    std::vector<RefreshWaiter> waiters;
    waiters.swap(m_waiters);
    const auto finishAll = [&waiters](const std::optional<ApiError> &e) {
      for (auto &w : waiters)
        w(e);
    };

    const int status =
        reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QJsonObject data = QJsonDocument::fromJson(reply->readAll()).object();

    if (epoch != m_epoch) { // logged out / replaced while we were waiting
      finishAll(ApiError(ApiError::Kind::Canceled, tr("Request canceled")));
      return;
    }
    if (status >= 200 && status < 300) {
      const QString access =
          data.value(QLatin1String("accessToken"))
              .toString(data.value(QLatin1String("token")).toString());
      const QString refresh =
          data.value(QLatin1String("refreshToken")).toString();
      if (!access.isEmpty() && !refresh.isEmpty()) {
        m_tokens = {access, refresh};
        emit tokensRefreshed(access, refresh,
                             data.value(QLatin1String("user")).toObject());
        finishAll(std::nullopt);
        return;
      }
    }
    if (status == 400 || status == 401 || status == 403 ||
        (status >= 200 && status < 300)) {
      // The server told us this refresh token is no good: the session is over.
      m_tokens = {};
      ++m_epoch;
      const ApiError err(ApiError::Kind::Unauthorized,
                         tr("Your session has expired"), status);
      emit sessionExpired();
      finishAll(err);
      return;
    }
    // 429, 5xx, timeouts, offline: keep the session and let the caller retry
    // later.
    finishAll(toError(reply, status, data));
  });
}

Task<QString> HttpClient::freshAccessToken() {
  Deferred<QString> d;
  if (!needsRefresh()) {
    d.resolve(m_tokens.access);
    return d.future();
  }
  refreshThen([this, d](const std::optional<ApiError> &err) {
    if (err)
      d.reject(*err);
    else
      d.resolve(m_tokens.access);
  });
  return d.future();
}

Task<void> HttpClient::refreshNow() {
  Deferred<void> d;
  if (m_tokens.refresh.isEmpty()) {
    d.reject({ApiError::Kind::Unauthorized, tr("Not signed in")});
    return d.future();
  }
  refreshThen([d](const std::optional<ApiError> &err) {
    if (err)
      d.reject(*err);
    else
      d.resolve();
  });
  return d.future();
}

void HttpClient::abortAll() {
  const QSet<QNetworkReply *> replies = m_inflight;
  for (QNetworkReply *r : replies)
    r->abort();
}

} // namespace synapse
