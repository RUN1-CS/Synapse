#include "AuthController.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <type_traits>

#include "core/AppSettings.h"

namespace synapse {

AuthController::AuthController(HttpClient* http, AuthApi* api, ICredentialStore* store, QObject* parent)
    : QObject(parent), m_http(http), m_api(api), m_store(store), m_sessions(this) {
    // The server rotates the refresh token on every refresh: persist each new pair at once,
    // or the stored one is dead after the next start.
    connect(m_http, &HttpClient::tokensRefreshed, this, [this](const QString&, const QString&, const QJsonObject& user) {
        if (m_state != SignedIn) return;
        if (!user.isEmpty()) {
            m_user = User::fromJson(user, m_http->origin());
            emit userChanged();
        }
        persist();
    });
    connect(m_http, &HttpClient::sessionExpired, this, [this] {
        if (m_state == SignedIn) becomeSignedOut(tr("Your session has expired. Please sign in again."));
    });
}

QString AuthController::storeKey() const { return QStringLiteral("session@") + m_http->origin(); }

void AuthController::setBusy(bool b) {
    if (m_busy == b) return;
    m_busy = b;
    emit busyChanged();
}
void AuthController::setError(const QString& e) {
    if (m_error == e) return;
    m_error = e;
    emit errorChanged();
}
void AuthController::setNotice(const QString& n) {
    if (m_notice == n) return;
    m_notice = n;
    emit noticeChanged();
}
void AuthController::clearError() { setError({}); }

void AuthController::setUser(const User& u) {
    m_user = u;
    emit userChanged();
    persist();
}

// --- persistence ------------------------------------------------------------------------

void AuthController::persist() {
    if (m_state != SignedIn) return;
    if (m_writing) {  // coalesce: write the newest state once the current write is done
        m_writeAgain = true;
        return;
    }
    m_writing = true;
    const auto t = m_http->tokens();
    const QByteArray blob = QJsonDocument(QJsonObject{{QStringLiteral("user"), m_user.toJson()},
                                                      {QStringLiteral("access"), t.access},
                                                      {QStringLiteral("refresh"), t.refresh}})
                                .toJson(QJsonDocument::Compact);
    m_store->write(storeKey(), blob)
        .then(this,
              [this](bool ok) {
                  m_writing = false;
                  if (!ok) setNotice(tr("Secure storage is unavailable, so you will need to sign in again next time."));
                  if (m_writeAgain) {
                      m_writeAgain = false;
                      persist();
                  }
              })
        .onFailed(this, [this](const QException&) { m_writing = false; });
}

void AuthController::initialize() {
    m_store->read(storeKey())
        .then(this,
              [this](const ICredentialStore::ReadResult& r) {
                  if (r.status == ICredentialStore::Status::Unavailable) {
                      setNotice(tr("Secure storage is unavailable, so you will need to sign in each time."));
                  }
                  if (r.status == ICredentialStore::Status::Ok) {
                      const QJsonObject o = QJsonDocument::fromJson(r.data).object();
                      const QString refresh = o.value(QLatin1String("refresh")).toString();
                      const QJsonObject user = o.value(QLatin1String("user")).toObject();
                      if (!refresh.isEmpty() && user.contains(QLatin1String("id"))) {
                          m_http->setTokens({o.value(QLatin1String("access")).toString(), refresh});
                          m_user = User::fromJson(user, m_http->origin());
                          m_state = SignedIn;
                          emit userChanged();
                          emit stateChanged();
                          return;
                      }
                  }
                  m_state = SignedOut;
                  emit stateChanged();
              })
        .onFailed(this, [this](const QException&) {
            m_state = SignedOut;
            emit stateChanged();
        });
}

bool AuthController::setServerUrl(const QString& text) {
    const QString url = AppSettings::normalizeServerUrl(text);
    if (url.isEmpty()) {
        setError(tr("That is not a valid server address."));
        return false;
    }
    if (url == m_http->origin()) return true;
    m_http->setBaseUrl(QUrl(url));
    AppSettings::setServerUrl(url);
    emit serverUrlChanged();
    setError({});
    return true;
}

// --- flows ----------------------------------------------------------------------------------

template <class T, class OnOk>
void AuthController::run(Task<T> f, OnOk onOk, bool reportError) {
    setBusy(true);
    setError({});
    const auto onFail = [this, reportError](const ApiError& e) {
        setBusy(false);
        if (reportError && e.kind() != ApiError::Kind::Canceled) {  // e.g. aborted by a sign-out
            setError(e.message());
            emit failed(e.message());
        }
    };
    if constexpr (std::is_void_v<T>) {
        f.then(this, [this, onOk] {
             setBusy(false);
             onOk();
         }).onFailed(this, onFail);
    } else {
        f.then(this, [this, onOk](const T& value) {
             setBusy(false);
             onOk(value);
         }).onFailed(this, onFail);
    }
}

void AuthController::applySession(const AuthSession& s) {
    m_http->setTokens(s.tokens);
    m_user = s.user;
    const bool wasSignedIn = m_state == SignedIn;
    m_state = SignedIn;
    emit userChanged();
    if (!wasSignedIn) emit stateChanged();
    persist();
}

void AuthController::login(const QString& username, const QString& password) {
    const QString name = username.trimmed();
    if (name.isEmpty() || password.isEmpty()) {
        setError(tr("Enter your username and password."));
        return;
    }
    run(m_api->login(name, password), [this](const AuthSession& s) { applySession(s); });
}

void AuthController::registerAccount(const QString& username, const QString& password) {
    const QString name = username.trimmed();
    if (name.size() < 3) return setError(tr("Username must be at least 3 characters."));
    static const QRegularExpression allowed(QStringLiteral("^[A-Za-z0-9_]+$"));
    if (!allowed.match(name).hasMatch()) return setError(tr("Username may contain only letters, numbers and underscores."));
    if (password.size() < 6) return setError(tr("Password must be at least 6 characters."));
    run(m_api->registerAccount(name, password), [this](const AuthSession& s) { applySession(s); });
}

void AuthController::becomeSignedOut(const QString& error) {
    m_http->abortAll();
    m_http->clearTokens();
    m_store->remove(storeKey());
    m_user = {};
    m_sessions.setSessions({});
    m_state = SignedOut;
    emit userChanged();
    emit stateChanged();
    setError(error);
}

void AuthController::logout() {
    // Revoke on the server first (it needs the tokens), but flip the UI at once.
    m_http->abortAll();  // other in-flight requests are pointless now
    Task<void> done = m_api->logout();
    m_store->remove(storeKey());
    const auto finish = [this] {
        if (m_state == SignedIn) return;  // already signed in again as someone else
        m_http->clearTokens();
    };
    m_state = SignedOut;
    m_user = {};
    emit userChanged();
    emit stateChanged();
    done.then(this, finish).onFailed(this, [finish](const QException&) { finish(); });
}

void AuthController::logoutAll() {
    run(m_api->logoutAll(), [this] { becomeSignedOut(); });
}

void AuthController::updateProfile(const QString& displayName, const QString& bio) {
    const QString name = displayName.trimmed();
    const QString newBio = bio.trimmed();
    if (name.isEmpty()) return setError(tr("Display name is required."));
    const bool nameChanged = name != m_user.displayName;
    const bool bioChanged = newBio != m_user.bio.trimmed();
    if (!nameChanged && !bioChanged) {
        emit succeeded(tr("Nothing to save"));
        return;
    }
    setBusy(true);
    setError({});
    const auto fail = [this](const ApiError& e) {
        setBusy(false);
        setError(e.message());
        emit failed(e.message());
    };
    const auto saveBio = [this, newBio, bioChanged, fail] {
        if (!bioChanged) {
            setBusy(false);
            emit succeeded(tr("Profile saved"));
            return;
        }
        m_api->updateBio(newBio)
            .then(this,
                  [this](const User& u) {
                      setBusy(false);
                      setUser(u);
                      emit succeeded(tr("Profile saved"));
                  })
            .onFailed(this, fail);
    };
    if (!nameChanged) {
        saveBio();
        return;
    }
    m_api->updateDisplayName(name)
        .then(this,
              [this, saveBio](const User& u) {
                  setUser(u);
                  saveBio();
              })
        .onFailed(this, fail);
}

void AuthController::updateAvatar(const QUrl& fileUrl) {
    QFile file(fileUrl.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) return setError(tr("Could not read that file."));
    const QByteArray bytes = file.readAll();
    const QString name = QFileInfo(file).fileName();
    run(m_api->updateAvatar(name, bytes), [this](const User& u) {
        setUser(u);
        emit succeeded(tr("Profile picture updated"));
    });
}

void AuthController::changePassword(const QString& current, const QString& next) {
    if (current.isEmpty()) return setError(tr("Enter your current password."));
    if (next.size() < 6) return setError(tr("New password must be at least 6 characters."));
    // The server signs out every device and returns a fresh session for this one.
    run(m_api->changePassword(current, next), [this](const AuthSession& s) {
        applySession(s);
        emit succeeded(tr("Password changed. Other devices were signed out."));
    });
}

void AuthController::deleteAccount(const QString& password) {
    if (password.isEmpty()) return setError(tr("Enter your password to confirm."));
    run(m_api->deleteAccount(password), [this] {
        becomeSignedOut();
        emit accountDeleted();
    });
}

void AuthController::loadSessions() {
    run(m_api->sessions(), [this](const QList<SessionInfo>& list) { m_sessions.setSessions(list); });
}

void AuthController::revokeSession(const QString& id) {
    run(m_api->revokeSession(id), [this] { loadSessions(); });
}

}  // namespace synapse
