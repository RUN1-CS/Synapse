// Integration tests against a live Synapse backend.
//   SYNAPSE_TEST_BACKEND=http://localhost:3000 ctest -R backend_contract
// Skipped when the variable is not set.
#include <QSignalSpy>
#include <QUuid>

#include "TestSupport.h"
#include "data/Api.h"
#include "data/Realtime.h"

using namespace synapse;
using namespace synapse::test;

namespace {

struct Account {
    std::unique_ptr<HttpClient> http = std::make_unique<HttpClient>();
    std::unique_ptr<AuthApi> auth;
    std::unique_ptr<HttpChatApi> chat;
    User user;

    Account(const QUrl& base, const QString& prefix) {
        http->setBaseUrl(base);
        auth = std::make_unique<AuthApi>(http.get());
        chat = std::make_unique<HttpChatApi>(http.get());
        const QString name = prefix + QString::number(QRandomGenerator::global()->bounded(100000, 999999));
        const AuthSession s = await(auth->registerAccount(name, QStringLiteral("secret1")));
        http->setTokens(s.tokens);
        user = s.user;
    }
};

}  // namespace

class BackendContract : public QObject {
    Q_OBJECT
    QUrl m_base;

private slots:
    void initTestCase() {
        const QString url = qEnvironmentVariable("SYNAPSE_TEST_BACKEND");
        if (url.isEmpty()) QSKIP("SYNAPSE_TEST_BACKEND not set");
        m_base = QUrl(url);
    }

    void registerLoginAndErrors() {
        Account a(m_base, "ct");
        QVERIFY(a.user.id > 0);
        QVERIFY(!a.http->tokens().access.isEmpty());

        // Same wrong credentials twice within the server's 10 s duplicate window:
        // both must report 401 "Invalid username or password", never 409.
        for (int i = 0; i < 2; ++i) {
            const ApiError e = awaitError(a.auth->login(a.user.username, QStringLiteral("wrong-pass")));
            QCOMPARE(e.status(), 401);
            QVERIFY2(e.message().contains("Invalid"), qPrintable(e.message()));
        }
        const AuthSession ok = await(a.auth->login(a.user.username, QStringLiteral("secret1")));
        QCOMPARE(ok.user.id, a.user.id);
    }

    void identicalMutationsWithinDuplicateWindow() {
        Account a(m_base, "dup");
        await(a.auth->updateBio(QStringLiteral("same")));
        await(a.auth->updateBio(QStringLiteral("same")));  // identical body, < 10 s later
        await(a.chat->markAllNotificationsRead());
        await(a.chat->markAllNotificationsRead());
    }

    void refreshOn401IsSingleFlightAndRetriesMutations() {
        Account a(m_base, "rf");
        QSignalSpy refreshed(a.http.get(), &HttpClient::tokensRefreshed);
        auto t = a.http->tokens();
        t.access = QStringLiteral("not-a-valid-token");
        a.http->setTokens(t);

        // Three concurrent requests, one of them a mutation, all with a dead access token.
        auto f1 = a.chat->conversations();
        auto f2 = a.chat->notifications();
        auto f3 = a.auth->updateBio(QStringLiteral("after refresh"));
        await(f1);
        await(f2);
        const User u = await(f3);
        QCOMPARE(u.bio, QStringLiteral("after refresh"));
        QCOMPARE(refreshed.count(), 1);
        QVERIFY(a.http->tokens().access != QStringLiteral("not-a-valid-token"));
    }

    void deadRefreshTokenEndsSession() {
        Account a(m_base, "dead");
        QSignalSpy expired(a.http.get(), &HttpClient::sessionExpired);
        // Well-formed but unknown: the backend answers 401. (A malformed one makes it throw a 500.)
        a.http->setTokens({QStringLiteral("bad"), QUuid::createUuid().toString(QUuid::WithoutBraces) + ".unknown"});
        const ApiError e = awaitError(a.chat->conversations());
        QCOMPARE(e.kind(), ApiError::Kind::Unauthorized);
        QCOMPARE(expired.count(), 1);
        QVERIFY(a.http->tokens().isEmpty());
    }

    void friendsConversationAndMessages() {
        Account a(m_base, "fa"), b(m_base, "fb");
        await(a.chat->requestFriend(b.user.id));
        const QList<User> found = await(b.chat->users(a.user.username));
        const auto it = std::find_if(found.begin(), found.end(), [&](const User& u) { return u.id == a.user.id; });
        QVERIFY(it != found.end());
        QCOMPARE(it->friendStatus, QStringLiteral("incoming"));
        await(b.chat->respondFriend(a.user.id, true));

        const qint64 conv = await(a.chat->openConversation(b.user.id));
        QVERIFY(conv > 0);
        QCOMPARE(await(a.chat->openConversation(b.user.id)), conv);  // reopening within 10 s works
        await(a.chat->markConversationNotificationsRead(conv));
        await(a.chat->markConversationNotificationsRead(conv));

        const QList<NotificationItem> notes = await(b.chat->notifications());
        QVERIFY(!notes.isEmpty());
        QCOMPARE(notes.first().type, QStringLiteral("friend_request"));
        QCOMPARE(notes.first().actor.id, a.user.id);  // actor id is the actor's, not the notification's
    }

    void realtimeSendReceiveReadReceipts() {
        Account a(m_base, "ra"), b(m_base, "rb");
        await(a.chat->requestFriend(b.user.id));
        await(b.chat->respondFriend(a.user.id, true));
        const qint64 conv = await(a.chat->openConversation(b.user.id));

        RealtimeService ra(a.http.get()), rb(b.http.get());
        QSignalSpy aOnline(&ra, &IRealtime::reconnected), bOnline(&rb, &IRealtime::reconnected);
        ra.start();
        rb.start();
        QTRY_COMPARE_WITH_TIMEOUT(ra.state(), IRealtime::State::Online, 8000);
        QTRY_COMPARE_WITH_TIMEOUT(rb.state(), IRealtime::State::Online, 8000);
        await(ra.join(conv));
        await(rb.join(conv));

        QSignalSpy bCreated(&rb, &IRealtime::messageCreated), bNote(&rb, &IRealtime::messageNotification);
        QSignalSpy aCreated(&ra, &IRealtime::messageCreated), aStatus(&ra, &IRealtime::statusChanged);

        const QString cid = QUuid::createUuid().toString(QUuid::WithoutBraces);
        await(ra.sendMessage(conv, QStringLiteral("hello bob"), cid));
        QTRY_VERIFY_WITH_TIMEOUT(bCreated.count() >= 1, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(aCreated.count() >= 1, 5000);  // echo carries our clientMessageId
        QTRY_VERIFY_WITH_TIMEOUT(bNote.count() >= 1, 5000);
        const Message got = bCreated.first().first().value<Message>();
        QCOMPARE(got.content, QStringLiteral("hello bob"));
        QCOMPARE(got.clientMessageId, cid);
        QVERIFY(got.id > 0);
        QCOMPARE(aCreated.first().first().value<Message>().clientMessageId, cid);

        rb.markRead(conv, got.id);
        QTRY_VERIFY_WITH_TIMEOUT(!aStatus.isEmpty(), 5000);
        const auto ev = aStatus.last().first().value<MessageStatusEvent>();
        QCOMPARE(ev.messageId, got.id);
        QCOMPARE(ev.state, DeliveryState::Read);

        // Server-side validation comes back as a non-transient error.
        const ApiError tooLong = awaitError(ra.sendMessage(conv, QString(4001, 'x'), QUuid::createUuid().toString(QUuid::WithoutBraces)));
        QCOMPARE(tooLong.kind(), ApiError::Kind::Client);
        QVERIFY(tooLong.message().contains("too long"));

        // History and catch-up cursors.
        const QList<Message> hist = await(a.chat->messages(conv, 30, std::nullopt, std::nullopt));
        QCOMPARE(hist.size(), 1);
        QCOMPARE(hist.first().id, got.id);
        QCOMPARE(await(a.chat->messages(conv, 30, std::nullopt, got.id)).size(), 0);
        QCOMPARE(hist.first().state, DeliveryState::Read);  // sender sees 'read' once bob read it
    }

    void reconnectsWithFreshTokenAfterServerSaysUnauthorized() {
        Account a(m_base, "rc");
        RealtimeService ra(a.http.get());
        ra.start();
        QTRY_COMPARE_WITH_TIMEOUT(ra.state(), IRealtime::State::Online, 8000);

        // The access token the socket would reuse is dead (laptop slept past its 15 min life).
        QSignalSpy refreshed(a.http.get(), &HttpClient::tokensRefreshed);
        auto t = a.http->tokens();
        t.access = QStringLiteral("stale-token");
        a.http->setTokens(t);
        ra.reconnectNow();
        QTRY_COMPARE_WITH_TIMEOUT(ra.state(), IRealtime::State::Online, 10000);
        QVERIFY(refreshed.count() >= 1);
    }

    void outgoingEventBudgetKeepsSendsFlowing() {
        Account a(m_base, "bu"), b(m_base, "bv");
        await(a.chat->requestFriend(b.user.id));
        await(b.chat->respondFriend(a.user.id, true));
        const qint64 conv = await(a.chat->openConversation(b.user.id));
        RealtimeService ra(a.http.get());
        ra.start();
        QTRY_COMPARE_WITH_TIMEOUT(ra.state(), IRealtime::State::Online, 8000);
        await(ra.join(conv));
        for (int i = 1; i <= 120; ++i) ra.markDelivered(1000000 + i);  // would blow a 40/10s budget
        // A send must still be accepted promptly: it jumps the queue.
        await(ra.sendMessage(conv, QStringLiteral("still works"), QUuid::createUuid().toString(QUuid::WithoutBraces)), 4000);
    }
};

QTEST_MAIN(BackendContract)
#include "test_backend_contract.moc"
