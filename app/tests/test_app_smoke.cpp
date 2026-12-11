// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 RUN1-CS

// Starts the complete app (real QML, real network stack) against a live
// backend, drives it through the C++ API the QML binds to, and checks what a
// user would see. Saves screenshots to $SYNAPSE_SHOTS.
//   SYNAPSE_TEST_BACKEND=http://localhost:3000 ./test_app_smoke
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QUuid>

#include "TestSupport.h"
#include "app/App.h"

using namespace synapse;
using namespace synapse::test;

namespace {

struct Peer {
  HttpClient http;
  AuthApi auth{&http};
  HttpChatApi chat{&http};
  std::unique_ptr<RealtimeService> rt;
  User user;
  explicit Peer(const QUrl &base, const QString &prefix) {
    http.setBaseUrl(base);
    const QString name =
        prefix +
        QString::number(QRandomGenerator::global()->bounded(100000, 999999));
    const AuthSession s =
        await(auth.registerAccount(name, QStringLiteral("secret1")));
    http.setTokens(s.tokens);
    user = s.user;
    rt = std::make_unique<RealtimeService>(&http);
  }
};

} // namespace

class AppSmoke : public QObject {
  Q_OBJECT
  QUrl m_base;
  std::unique_ptr<App> m_app;
  QQuickWindow *m_window = nullptr;
  QString m_shots;

  void shot(const QString &name) {
    pump(700); // let transitions settle
    const QImage img = m_window->grabWindow();
    QVERIFY2(!img.isNull(), "could not grab the window");
    // Not blank: more than a handful of distinct colours.
    QSet<QRgb> colours;
    for (int y = 0; y < img.height(); y += 7)
      for (int x = 0; x < img.width(); x += 7)
        colours.insert(img.pixel(x, y));
    QVERIFY2(colours.size() > 6, qPrintable(name + " looks blank"));
    if (!m_shots.isEmpty())
      img.save(m_shots + "/" + name + ".png");
  }

private slots:
  void initTestCase() {
    const QString url = qEnvironmentVariable("SYNAPSE_TEST_BACKEND");
    if (url.isEmpty())
      QSKIP("SYNAPSE_TEST_BACKEND not set");
    m_base = QUrl(url);
    m_shots = qEnvironmentVariable("SYNAPSE_SHOTS");
    if (!m_shots.isEmpty())
      QDir().mkpath(m_shots);
    QCoreApplication::setOrganizationName("SynapseTest");
    QCoreApplication::setApplicationName("SynapseTest");
    QQuickStyle::setStyle("Material");
    m_app = std::make_unique<App>(m_base, new MemoryCredentialStore(true));
    QVERIFY(m_app->load());
    m_window =
        qobject_cast<QQuickWindow *>(m_app->engine.rootObjects().first());
    QVERIFY(m_window);
    m_window->resize(480, 780);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->auth.state(), AuthController::SignedOut,
                              3000);
  }

  void loginScreenRenders() { shot("1-login"); }

  void wrongPasswordShowsServerError() {
    m_app->auth.login("nobody_here", "bad-password");
    QTRY_VERIFY_WITH_TIMEOUT(m_app->auth.error().contains("Invalid"), 5000);
    shot("2-login-error");
    m_app->auth.clearError();
  }

  void fullConversationFlow() {
    // --- sign up through the UI controller
    // -------------------------------------------
    const QString name =
        "ui" +
        QString::number(QRandomGenerator::global()->bounded(100000, 999999));
    m_app->auth.registerAccount(name, "secret1");
    QTRY_COMPARE_WITH_TIMEOUT(m_app->auth.state(), AuthController::SignedIn,
                              5000);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->realtime.state(), IRealtime::State::Online,
                              8000);
    const User me = m_app->auth.user();

    // --- a friend appears
    // -------------------------------------------------------------- The server
    // does not push friend requests, so the app polls; shorten the interval for
    // the test.
    m_app->chat.setPollInterval(250);
    Peer pia(m_base, "pia");
    await(pia.chat.requestFriend(me.id));
    QTRY_COMPARE_WITH_TIMEOUT(m_app->chat.notifications()->count(), 1, 5000);
    shot("3-friend-request-conversations");
    m_app->chat.respondFriend(pia.user.id, true);
    QSignalSpy done(&m_app->chat, &ChatStore::actionFinished);
    QTRY_VERIFY_WITH_TIMEOUT(done.count() >= 1, 5000);
    QVERIFY(done.first().at(0).toBool());

    // --- she writes; we see an unread conversation
    // ----------------------------------------
    const qint64 conv = await(pia.chat.openConversation(me.id));
    pia.rt->start();
    QTRY_COMPARE_WITH_TIMEOUT(pia.rt->state(), IRealtime::State::Online, 8000);
    await(pia.rt->sendMessage(
        conv, "Hi! Are you there?",
        QUuid::createUuid().toString(QUuid::WithoutBraces)));
    QTRY_COMPARE_WITH_TIMEOUT(m_app->chat.conversations()->count(), 1, 8000);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->chat.conversations()->unreadCount(), 1,
                              8000);
    shot("4-conversations-unread");

    // --- open the chat
    // -------------------------------------------------------------------
    m_app->chat.openChat(pia.user.id, pia.user.displayName, pia.user.username,
                         QString());
    QVERIFY(m_app->chat.session());
    ChatSession *s = m_app->chat.session();
    QTRY_VERIFY_WITH_TIMEOUT(!s->loading(), 8000);
    QCOMPARE(s->messages()->rowCount(), 1);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->chat.conversations()->unreadCount(), 0,
                              5000);
    const qint64 herId = s->messages()->items().first().id;

    // --- we answer: optimistic row, then confirmed by the echo
    // -------------------------------
    s->send("Yes, I'm here.");
    QCOMPARE(s->messages()->rowCount(), 2);
    QCOMPARE(s->messages()->items().first().state, DeliveryState::Pending);
    QTRY_COMPARE_WITH_TIMEOUT(s->messages()->items().first().state,
                              DeliveryState::Sent, 5000);
    QCOMPARE(s->messages()->rowCount(), 2); // replaced, not duplicated
    QVERIFY(s->messages()->items().first().id > herId);

    // --- she reads it: our message turns "read"
    // ---------------------------------------------
    pia.rt->markRead(conv, s->messages()->items().first().id);
    QTRY_COMPARE_WITH_TIMEOUT(s->messages()->items().first().state,
                              DeliveryState::Read, 5000);
    shot("5-chat");

    // --- several more, to exercise ordering and paging
    // ---------------------------------------
    for (int i = 0; i < 35; ++i) {
      await(pia.rt->sendMessage(
          conv, QString("filler %1").arg(i),
          QUuid::createUuid().toString(QUuid::WithoutBraces)));
    }
    QTRY_COMPARE_WITH_TIMEOUT(s->messages()->rowCount(), 37, 8000);
    const auto &items = s->messages()->items();
    for (int i = 1; i < items.size(); ++i)
      QVERIFY2(items.at(i - 1).id > items.at(i).id || items.at(i - 1).isLocal(),
               "not newest-first");

    // --- close, reopen with history paging
    // ------------------------------------------------------
    m_app->chat.closeChat();
    QVERIFY(!m_app->chat.session());
    m_app->chat.openChat(pia.user.id, pia.user.displayName, pia.user.username,
                         QString());
    s = m_app->chat.session();
    QTRY_VERIFY_WITH_TIMEOUT(!s->loading(), 8000);
    QCOMPARE(s->messages()->rowCount(), ChatSession::kPageSize);
    QVERIFY(s->hasOlder());
    s->loadOlder();
    QTRY_COMPARE_WITH_TIMEOUT(s->messages()->rowCount(), 37, 5000);
    QVERIFY(!s->hasOlder());
    shot("6-chat-history");
    m_app->chat.closeChat();
    pia.rt->stop();
  }

  void settingsAndLogout() {
    m_app->auth.updateProfile("Renamed Tester", "I test things");
    QTRY_COMPARE_WITH_TIMEOUT(m_app->auth.user().displayName,
                              QStringLiteral("Renamed Tester"), 5000);
    QCOMPARE(m_app->auth.user().bio, QStringLiteral("I test things"));
    m_app->theme.setDark(true);
    QVERIFY(m_app->theme.isDark());
    QVERIFY2(m_app->theme.background().lightnessF() < 0.3,
             "dark mode must darken the background");
    QVERIFY2(m_app->theme.foreground().lightnessF() > 0.7,
             "...and lighten the text");
    shot("7-dark");
    m_app->theme.setDark(false);
    QVERIFY(m_app->theme.background().lightnessF() > 0.9);

    m_app->auth.logout();
    QCOMPARE(m_app->auth.state(), AuthController::SignedOut);
    QTRY_COMPARE_WITH_TIMEOUT(m_app->realtime.state(),
                              IRealtime::State::Offline, 3000);
    QCOMPARE(m_app->chat.conversations()->count(), 0);
  }
};

QTEST_MAIN(AppSmoke)
#include "test_app_smoke.moc"
