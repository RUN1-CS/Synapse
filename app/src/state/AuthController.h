// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

#pragma once
#include <QObject>
#include <QTimer>
#include <QUrl>

#include "ListModels.h"
#include "core/CredentialStore.h"
#include "data/Api.h"

namespace synapse {

/// Sign-in state, account actions and persistence of the session.
class AuthController : public QObject {
  Q_OBJECT
  Q_PROPERTY(State state READ state NOTIFY stateChanged)
  Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
  Q_PROPERTY(QString error READ error NOTIFY errorChanged)
  Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)
  Q_PROPERTY(synapse::User user READ user NOTIFY userChanged)
  Q_PROPERTY(QString serverUrl READ serverUrl NOTIFY serverUrlChanged)
  Q_PROPERTY(SessionListModel *sessions READ sessions CONSTANT)
public:
  enum State { Initializing, SignedOut, SignedIn };
  Q_ENUM(State)

  AuthController(HttpClient *http, AuthApi *api, ICredentialStore *store,
                 QObject *parent = nullptr);

  State state() const { return m_state; }
  bool busy() const { return m_busy; }
  QString error() const { return m_error; }
  QString notice() const { return m_notice; }
  User user() const { return m_user; }
  QString serverUrl() const { return m_http->origin(); }
  SessionListModel *sessions() { return &m_sessions; }

  /// Loads the stored session (if any). Call once at startup.
  Q_INVOKABLE void initialize();
  Q_INVOKABLE bool setServerUrl(const QString &text);
  Q_INVOKABLE void login(const QString &username, const QString &password);
  Q_INVOKABLE void registerAccount(const QString &username,
                                   const QString &password);
  Q_INVOKABLE void logout();
  Q_INVOKABLE void logoutAll();
  /// Changes whichever of display name / bio differs from the current values.
  Q_INVOKABLE void updateProfile(const QString &displayName,
                                 const QString &bio);
  Q_INVOKABLE void updateAvatar(const QUrl &fileUrl);
  Q_INVOKABLE void changePassword(const QString &current, const QString &next);
  Q_INVOKABLE void deleteAccount(const QString &password);
  Q_INVOKABLE void loadSessions();
  Q_INVOKABLE void revokeSession(const QString &id);
  Q_INVOKABLE void clearError();

signals:
  void stateChanged();
  void busyChanged();
  void errorChanged();
  void noticeChanged();
  void userChanged();
  void serverUrlChanged();
  /// A short success message for a toast ("Profile updated").
  void succeeded(const QString &message);
  void failed(const QString &message);
  void accountDeleted();

private:
  template <class T, class OnOk>
  void run(Task<T> f, OnOk onOk, bool reportError = true);
  void applySession(const AuthSession &s);
  void setUser(const User &u);
  void becomeSignedOut(const QString &error = {});
  void persist();
  QString storeKey() const;
  void setBusy(bool b);
  void setError(const QString &e);
  void setNotice(const QString &n);

  HttpClient *m_http;
  AuthApi *m_api;
  ICredentialStore *m_store;
  SessionListModel m_sessions;
  State m_state = Initializing;
  bool m_busy = false;
  bool m_writing = false;
  bool m_writeAgain = false;
  QString m_error;
  QString m_notice;
  User m_user;
};

} // namespace synapse
