// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QDateTime>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <optional>

// Lenient accessors: the backend sends BIGSERIAL ids as strings and timestamps
// as ISO-8601.
namespace synapse::json {

inline qint64 toInt(const QJsonValue &v) {
  if (v.isDouble())
    return static_cast<qint64>(v.toDouble());
  if (v.isString())
    return v.toString().toLongLong();
  return 0;
}

inline QString toString(const QJsonValue &v,
                        const QString &fallback = QString()) {
  switch (v.type()) {
  case QJsonValue::String:
    return v.toString();
  case QJsonValue::Double: {
    const double d = v.toDouble();
    return d == static_cast<double>(static_cast<qint64>(d))
               ? QString::number(static_cast<qint64>(d))
               : QString::number(d);
  }
  default:
    return fallback;
  }
}

inline std::optional<QString> toOptString(const QJsonValue &v) {
  if (v.isNull() || v.isUndefined())
    return std::nullopt;
  return toString(v);
}

/// Invalid QDateTime when absent or unparsable.
inline QDateTime toDate(const QJsonValue &v) {
  const QString s = toString(v);
  if (s.isEmpty())
    return {};
  QDateTime d = QDateTime::fromString(s, Qt::ISODateWithMs);
  if (!d.isValid())
    d = QDateTime::fromString(s, Qt::ISODate);
  return d.isValid() ? d.toLocalTime() : QDateTime();
}

/// Server-relative paths ("/uploads/x.webp") become absolute URLs.
inline QString absoluteUrl(const QJsonValue &v, const QString &origin) {
  const QString path = toString(v);
  if (path.isEmpty())
    return {};
  return path.startsWith(QLatin1String("http")) ? path : origin + path;
}

} // namespace synapse::json
