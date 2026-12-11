// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QNetworkAccessManager>
#include <QObject>
#include <QQmlApplicationEngine>
#include <QUrl>
#include <memory>

#include "core/CredentialStore.h"
#include "core/HttpClient.h"
#include "data/Api.h"
#include "data/Realtime.h"
#include "state/AuthController.h"
#include "state/ChatStore.h"
#include "state/ThemeStore.h"

namespace synapse {

/// The whole application: networking, state objects, QML engine. main() and the
/// UI tests build one.
class App : public QObject {
  Q_OBJECT
public:
  /// `credentials` is owned by the App. Pass nullptr for the system keyring.
  App(const QUrl &server, ICredentialStore *credentials = nullptr,
      QObject *parent = nullptr);
  ~App() override;

  /// Registers the QML types and loads Main.qml; then restores the stored
  /// session.
  bool load();

private:
  // Declared first: members are constructed in declaration order, and `auth`
  // needs the credential store; the avatar network must outlive the engine that
  // holds its provider.
  ICredentialStore *m_credentials;
  QNetworkAccessManager m_avatarNetwork;

public:
  HttpClient http;
  AuthApi authApi;
  HttpChatApi chatApi;
  RealtimeService realtime;
  AuthController auth;
  ChatStore chat;
  ThemeStore theme;
  QQmlApplicationEngine engine;
};

} // namespace synapse
