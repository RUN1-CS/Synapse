// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QSettings>
#include <QString>
#include <QUrl>

namespace synapse {

/// Non-secret preferences (QSettings, ~/.config/Synapse/Synapse.conf).
class AppSettings {
public:
  static QString defaultServerUrl() {
    return QStringLiteral("http://localhost:3000");
  }

  /// --api-url / $SYNAPSE_API_URL win over the saved value; the saved value
  /// over the default.
  static QString serverUrl() {
    return QSettings()
        .value(QStringLiteral("server/url"), defaultServerUrl())
        .toString();
  }
  static void setServerUrl(const QString &url) {
    QSettings().setValue(QStringLiteral("server/url"), url);
  }

  /// Normalises user input ("example.com:3000" -> "http://example.com:3000");
  /// empty when unusable.
  static QString normalizeServerUrl(QString text) {
    text = text.trimmed();
    if (text.isEmpty())
      return {};
    if (!text.contains(QLatin1String("://")))
      text.prepend(QStringLiteral("http://"));
    const QUrl url(text);
    if (!url.isValid() || url.host().isEmpty())
      return {};
    if (url.scheme() != QLatin1String("http") &&
        url.scheme() != QLatin1String("https"))
      return {};
    QString out = url.toString(QUrl::RemoveQuery | QUrl::RemoveFragment |
                               QUrl::StripTrailingSlash);
    return out;
  }
};

} // namespace synapse
