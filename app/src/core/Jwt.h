// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QByteArray>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <optional>

namespace synapse::jwt {

/// `exp` claim of an access token (not verified: only used to refresh early).
inline std::optional<QDateTime> expiry(const QString &token) {
  const QList<QByteArray> parts = token.toUtf8().split('.');
  if (parts.size() != 3)
    return std::nullopt;
  const QByteArray payload =
      QByteArray::fromBase64(parts.at(1), QByteArray::Base64UrlEncoding |
                                              QByteArray::OmitTrailingEquals);
  const QJsonObject obj = QJsonDocument::fromJson(payload).object();
  if (!obj.contains(QLatin1String("exp")))
    return std::nullopt;
  return QDateTime::fromSecsSinceEpoch(
      static_cast<qint64>(obj.value(QLatin1String("exp")).toDouble()), Qt::UTC);
}

} // namespace synapse::jwt
