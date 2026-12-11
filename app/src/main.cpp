// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include <QDir>
#include <QGuiApplication>
#include <QLockFile>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QTextStream>
#include <QTranslator>

#include "app/App.h"
#include "core/AppSettings.h"

using namespace synapse;

int main(int argc, char *argv[]) {
  QGuiApplication app(argc, argv);
  QGuiApplication::setApplicationName(QStringLiteral("Synapse"));
  QGuiApplication::setOrganizationName(QStringLiteral("Synapse"));
  QGuiApplication::setApplicationVersion(QStringLiteral(SYNAPSE_VERSION));
  QGuiApplication::setDesktopFileName(QStringLiteral("org.synapse.Synapse"));
  QQuickStyle::setStyle(QStringLiteral("Material"));

  QTranslator translator;
  if (translator.load(QLocale(), QStringLiteral("synapse"), QStringLiteral("_"),
                      QStringLiteral(":/i18n"))) {
    app.installTranslator(&translator);
  }

  // One instance per user: the refresh token rotates, so two processes sharing
  // a stored session would invalidate each other.
  const QString dataDir =
      QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  QDir().mkpath(dataDir);
  QLockFile lock(dataDir + QStringLiteral("/synapse.lock"));
  lock.setStaleLockTime(0);
  if (!lock.tryLock(100)) {
    QTextStream(stderr) << "Synapse is already running.\n";
    return 1;
  }

  // Server: --api-url, then $SYNAPSE_API_URL, then the saved setting.
  QString serverUrl = AppSettings::serverUrl();
  const QStringList args = app.arguments();
  bool fromArgs = false;
  for (int i = 1; i < args.size(); ++i) {
    if (args.at(i) == QLatin1String("--api-url") && i + 1 < args.size()) {
      serverUrl = args.at(++i);
      fromArgs = true;
    } else if (args.at(i).startsWith(QLatin1String("--api-url="))) {
      serverUrl = args.at(i).mid(10);
      fromArgs = true;
    }
  }
  if (const QString env = qEnvironmentVariable("SYNAPSE_API_URL");
      !env.isEmpty() && !fromArgs)
    serverUrl = env;
  QString normalized = AppSettings::normalizeServerUrl(serverUrl);
  if (normalized.isEmpty())
    normalized = AppSettings::defaultServerUrl();
  if (fromArgs)
    AppSettings::setServerUrl(normalized);

  App synapse{QUrl(normalized)};
  if (!synapse.load())
    return 1;
  return app.exec();
}
