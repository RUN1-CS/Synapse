// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#include "App.h"

#include <QGuiApplication>
#include <QNetworkDiskCache>
#include <QStandardPaths>
#include <QtQml>

#include "AvatarProvider.h"

namespace synapse {

namespace {
ICredentialStore *makeStore(ICredentialStore *given, QObject *parent) {
  return given ? given : createSystemCredentialStore(parent);
}
} // namespace

App::App(const QUrl &server, ICredentialStore *credentials, QObject *parent)
    : QObject(parent), m_credentials(makeStore(credentials, this)),
      authApi(&http), chatApi(&http), realtime(&http),
      auth(&http, &authApi, m_credentials), chat(&chatApi, &realtime) {
  http.setBaseUrl(server);
  if (credentials)
    credentials->setParent(this);

  connect(&auth, &AuthController::stateChanged, this, [this] {
    if (auth.state() == AuthController::SignedIn) {
      realtime.start();
      chat.start(auth.user().id);
    } else {
      chat.stop();
      realtime.stop();
    }
  });
  connect(&auth, &AuthController::accountDeleted, &theme,
          &ThemeStore::resetForDeletedAccount);
  connect(qGuiApp, &QGuiApplication::applicationStateChanged, &chat,
          [this](Qt::ApplicationState s) {
            chat.setAppActive(s == Qt::ApplicationActive);
          });
}

App::~App() = default;

bool App::load() {
  qRegisterMetaType<User>();
  qmlRegisterSingletonInstance("Synapse.Backend", 1, 0, "Auth", &auth);
  qmlRegisterSingletonInstance("Synapse.Backend", 1, 0, "Chat", &chat);
  qmlRegisterSingletonInstance("Synapse.Backend", 1, 0, "Theme", &theme);
  qmlRegisterType<ProfileController>("Synapse.Backend", 1, 0,
                                     "ProfileController");
  qmlRegisterUncreatableType<ChatStore>("Synapse.Backend", 1, 0, "ChatStore",
                                        QStringLiteral("singleton"));
  qmlRegisterUncreatableType<ChatSession>(
      "Synapse.Backend", 1, 0, "ChatSession",
      QStringLiteral("created by ChatStore"));
  qmlRegisterUncreatableType<MessageModel>(
      "Synapse.Backend", 1, 0, "MessageModel", QStringLiteral("model"));
  qmlRegisterUncreatableType<ConversationListModel>("Synapse.Backend", 1, 0,
                                                    "ConversationListModel",
                                                    QStringLiteral("model"));
  qmlRegisterUncreatableType<NotificationListModel>("Synapse.Backend", 1, 0,
                                                    "NotificationListModel",
                                                    QStringLiteral("model"));
  qmlRegisterUncreatableType<UserSearchModel>(
      "Synapse.Backend", 1, 0, "UserSearchModel", QStringLiteral("model"));
  qmlRegisterUncreatableType<SessionListModel>(
      "Synapse.Backend", 1, 0, "SessionListModel", QStringLiteral("model"));

  // Avatars get their own network stack with an on-disk cache. API responses
  // (messages!) never go through it, so nothing private is written to the cache
  // directory.
  auto *cache = new QNetworkDiskCache(&m_avatarNetwork);
  cache->setCacheDirectory(
      QStandardPaths::writableLocation(QStandardPaths::CacheLocation) +
      QStringLiteral("/avatars"));
  cache->setMaximumCacheSize(64 * 1024 * 1024);
  m_avatarNetwork.setCache(cache);
  engine.addImageProvider(QStringLiteral("avatar"),
                          new AvatarProvider(&m_avatarNetwork));

  bool failed = false;
  connect(&engine, &QQmlApplicationEngine::objectCreationFailed, this,
          [&failed] { failed = true; });
  engine.load(QUrl(QStringLiteral("qrc:/qt/qml/Synapse/qml/Main.qml")));
  if (failed || engine.rootObjects().isEmpty())
    return false;
  auth.initialize();
  return true;
}

} // namespace synapse
