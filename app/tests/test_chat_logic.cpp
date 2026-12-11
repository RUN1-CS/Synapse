// Unit tests for the chat state machine with a fake API and a fake realtime connection.
#include <QSignalSpy>
#include <QUuid>

#include "TestSupport.h"
#include "data/Dtos.h"
#include "state/ChatSession.h"
#include "state/ChatStore.h"
#include "state/MessageModel.h"
#include "state/ThemeStore.h"

using namespace synapse;
using namespace synapse::test;

namespace {

constexpr qint64 kMe = 1;
constexpr qint64 kPeer = 2;
constexpr qint64 kConv = 7;

Message msg(qint64 id, qint64 user, const QString& text, const QString& cid = {}) {
    Message m;
    m.id = id;
    m.conversationId = kConv;
    m.userId = user;
    m.displayName = user == kMe ? "Me" : "Pia";
    m.content = text;
    m.clientMessageId = cid;
    m.createdAt = QDateTime::currentDateTime().addSecs(id);
    return m;
}

class FakeApi : public IChatApi {
public:
    QList<Message> history;  // every message on the "server", ascending
    QStringList log;
    QList<NotificationItem> notes;
    QList<Conversation> convs;
    QList<std::optional<qint64>> afterCalls;

    Task<QList<Conversation>> conversations() override { return readyFuture(convs); }
    Task<QList<User>> users(const QString&) override { return readyFuture(QList<User>()); }
    Task<User> profile(qint64) override { return readyFuture(User()); }
    Task<qint64> openConversation(qint64) override {
        log << "open";
        return readyFuture<qint64>(kConv);
    }
    Task<QList<Message>> messages(qint64, int limit, std::optional<qint64> before, std::optional<qint64> after) override {
        log << (after ? "messages:after" : before ? "messages:before" : "messages:latest");
        if (after) afterCalls << after;
        QList<Message> out;
        if (after) {
            for (const Message& m : history)
                if (m.id > *after && out.size() < limit) out << m;
        } else {
            for (const Message& m : history)
                if (!before || m.id < *before) out << m;
            if (out.size() > limit) out = out.mid(out.size() - limit);
        }
        return readyFuture(out);
    }
    Task<QList<NotificationItem>> notifications() override { return readyFuture(notes); }
    Task<void> markNotificationRead(qint64) override { return readyFuture(); }
    Task<void> markConversationNotificationsRead(qint64) override { log << "markConvRead"; return readyFuture(); }
    Task<void> markAllNotificationsRead() override { return readyFuture(); }
    Task<void> requestFriend(qint64) override { return readyFuture(); }
    Task<void> respondFriend(qint64, bool) override { return readyFuture(); }
    Task<void> setMuted(qint64, bool) override { return readyFuture(); }
    Task<void> setBlocked(qint64, bool) override { return readyFuture(); }
};

class FakeRealtime : public IRealtime {
public:
    State st = State::Online;
    FakeApi* api = nullptr;  // shares a call log so ordering can be asserted
    QList<QString> sent;     // clientMessageIds handed to sendMessage
    QList<std::pair<qint64, qint64>> reads;
    QList<qint64> delivered;
    std::function<std::optional<ApiError>(int attempt)> sendOutcome = [](int) { return std::nullopt; };
    int sendAttempts = 0;

    State state() const override { return st; }
    void setState(State s) {
        st = s;
        emit stateChanged(s);
    }
    Task<void> join(qint64) override {
        if (api) api->log << "join";
        return readyFuture();
    }
    void leave(qint64) override {}
    Task<void> sendMessage(qint64, const QString&, const QString& cid) override {
        sent << cid;
        Deferred<void> d;
        if (const auto err = sendOutcome(sendAttempts++)) d.reject(*err);
        else d.resolve();
        return d.future();
    }
    void markRead(qint64 c, qint64 m) override { reads << std::pair{c, m}; }
    void markDelivered(qint64 m) override { delivered << m; }
};

struct Fixture {
    FakeApi api;
    FakeRealtime rt;
    std::unique_ptr<ChatSession> session;
    Fixture() { rt.api = &api; }
    void open() {
        User peer;
        peer.id = kPeer;
        peer.displayName = "Pia";
        session = std::make_unique<ChatSession>(&api, &rt, kMe, peer);
        session->start();
        QTRY_VERIFY_WITH_TIMEOUT(!session->loading(), 3000);
    }
    MessageModel* model() { return session->messages(); }
};

}  // namespace

class ChatLogic : public QObject {
    Q_OBJECT
private slots:
    void joinsTheRoomBeforeFetchingHistory() {
        Fixture f;
        f.api.history = {msg(1, kPeer, "hi")};
        f.open();
        const int open = f.api.log.indexOf("open"), join = f.api.log.indexOf("join"), hist = f.api.log.indexOf("messages:latest");
        QVERIFY(open >= 0 && join > open && hist > join);  // nothing can slip between the fetch and the join
    }

    void pagesHistoryNewestFirstWithoutDuplicates() {
        Fixture f;
        for (int i = 1; i <= 75; ++i) f.api.history << msg(i, i % 2 ? kPeer : kMe, QString::number(i));
        f.open();
        QCOMPARE(f.model()->rowCount(), 30);
        QVERIFY(f.session->hasOlder());
        QCOMPARE(f.model()->items().first().id, 75);  // row 0 = newest
        f.session->loadOlder();
        QTRY_COMPARE_WITH_TIMEOUT(f.model()->rowCount(), 60, 2000);
        f.session->loadOlder();
        QTRY_COMPARE_WITH_TIMEOUT(f.model()->rowCount(), 75, 2000);
        QVERIFY(!f.session->hasOlder());
        QSet<qint64> ids;
        for (const Message& m : f.model()->items()) { QVERIFY(!ids.contains(m.id)); ids.insert(m.id); }
        const auto& it = f.model()->items();
        for (int i = 1; i < it.size(); ++i) QVERIFY(it.at(i - 1).id > it.at(i).id);
    }

    void optimisticSendIsReplacedByTheEchoNotDuplicated() {
        Fixture f;
        f.open();
        f.session->send("  hello  ");
        QCOMPARE(f.model()->rowCount(), 1);
        QCOMPARE(f.model()->items().first().state, DeliveryState::Pending);
        QCOMPARE(f.model()->items().first().content, QStringLiteral("hello"));  // trimmed
        QCOMPARE(f.rt.sent.size(), 1);
        emit f.rt.messageCreated(msg(10, kMe, "hello", f.rt.sent.first()));
        QCOMPARE(f.model()->rowCount(), 1);
        QCOMPARE(f.model()->items().first().id, 10);
        QCOMPARE(f.model()->items().first().state, DeliveryState::Sent);
    }

    void rejectsOverlongAndEmptyMessagesLocally() {
        Fixture f;
        f.open();
        f.session->send("   ");
        f.session->send(QString(ChatSession::kMaxLength + 1, 'x'));
        QCOMPARE(f.model()->rowCount(), 0);
        QVERIFY(f.session->error().contains("too long"));
        f.session->send(QString(ChatSession::kMaxLength, 'x'));
        QCOMPARE(f.model()->rowCount(), 1);
    }

    void serverRejectionMarksFailedAndCanBeRetried() {
        Fixture f;
        f.rt.sendOutcome = [](int) { return ApiError(ApiError::Kind::Client, "Message is too long"); };
        f.open();
        f.session->send("x");
        QTRY_COMPARE_WITH_TIMEOUT(f.model()->items().first().state, DeliveryState::Failed, 2000);
        QCOMPARE(f.model()->items().first().failureReason, QStringLiteral("Message is too long"));
        f.rt.sendOutcome = [](int) { return std::nullopt; };
        f.session->retry(f.model()->items().first().clientMessageId);
        QCOMPARE(f.model()->items().first().state, DeliveryState::Pending);
        QTRY_COMPARE_WITH_TIMEOUT(f.rt.sent.size(), 2, 2000);
        QCOMPARE(f.rt.sent.at(0), f.rt.sent.at(1));  // same clientMessageId: the server de-duplicates
    }

    void transientFailureIsRetriedAutomatically() {
        Fixture f;
        f.rt.sendOutcome = [](int attempt) -> std::optional<ApiError> {
            if (attempt == 0) return ApiError(ApiError::Kind::RateLimited, "Too many events");
            return std::nullopt;
        };
        f.open();
        f.session->send("retry me");
        QTRY_COMPARE_WITH_TIMEOUT(f.rt.sent.size(), 2, 4000);  // first backoff is 1 s
        QCOMPARE(f.model()->items().first().state, DeliveryState::Pending);  // never flashed "failed"
    }

    void offlineMessageWaitsAndIsResentOnReconnect() {
        Fixture f;
        f.open();
        f.rt.setState(IRealtime::State::Offline);
        f.session->send("while offline");
        QCOMPARE(f.rt.sent.size(), 0);
        QCOMPARE(f.model()->items().first().state, DeliveryState::Pending);
        f.rt.setState(IRealtime::State::Online);
        emit f.rt.reconnected();
        QTRY_COMPARE_WITH_TIMEOUT(f.rt.sent.size(), 1, 2000);
        QCOMPARE(f.rt.sent.first(), f.model()->items().first().clientMessageId);
    }

    void catchUpFollowsTheCursorUntilTheServerRunsDry() {
        Fixture f;
        f.api.history = {msg(1, kPeer, "a"), msg(2, kPeer, "b")};
        f.open();
        for (int i = 3; i <= 125; ++i) f.api.history << msg(i, kPeer, QString::number(i));  // missed while away
        f.api.afterCalls.clear();
        emit f.rt.reconnected();
        QTRY_COMPARE_WITH_TIMEOUT(f.model()->rowCount(), 125, 3000);
        QCOMPARE(f.api.afterCalls.size(), 3);  // pages of 50: 3..52, 53..102, 103..125
        QCOMPARE(*f.api.afterCalls.at(0), 2);
        QCOMPARE(*f.api.afterCalls.at(1), 52);
        QCOMPARE(*f.api.afterCalls.at(2), 102);
    }

    void catchUpCursorIgnoresUnconfirmedLocalMessages() {
        Fixture f;
        f.api.history = {msg(1, kPeer, "a"), msg(2, kPeer, "b")};
        f.open();
        f.rt.setState(IRealtime::State::Offline);
        f.session->send("pending, no server id yet");
        f.api.history << msg(3, kPeer, "c");
        f.api.afterCalls.clear();
        f.rt.setState(IRealtime::State::Online);
        emit f.rt.reconnected();
        QTRY_VERIFY_WITH_TIMEOUT(!f.api.afterCalls.isEmpty(), 2000);
        QCOMPARE(*f.api.afterCalls.first(), 2);  // the newest *server* id, not the local placeholder
    }

    void readReceiptsCoverEverythingUpToTheReportedMessage() {
        MessageModel m(kMe);
        m.setHistory({msg(1, kMe, "a"), msg(2, kPeer, "b"), msg(3, kMe, "c"), msg(4, kMe, "d")});
        MessageStatusEvent e;
        e.messageId = 3;
        e.state = DeliveryState::Read;
        m.applyStatus(e);
        QCOMPARE(m.items().at(3).state, DeliveryState::Read);   // id 1
        QCOMPARE(m.items().at(1).state, DeliveryState::Read);   // id 3
        QCOMPARE(m.items().at(0).state, DeliveryState::Sent);   // id 4: newer than the receipt
        e.messageId = 4;
        e.state = DeliveryState::Delivered;
        m.applyStatus(e);
        QCOMPARE(m.items().at(0).state, DeliveryState::Delivered);
        e.state = DeliveryState::Delivered;
        e.messageId = 1;
        m.applyStatus(e);
        QCOMPARE(m.items().at(3).state, DeliveryState::Read);  // never downgraded
    }

    void incomingMessageIsMarkedReadOnlyWhileTheWindowIsActive() {
        Fixture f;
        f.open();
        f.rt.reads.clear();
        emit f.rt.messageCreated(msg(5, kPeer, "ping"));
        QCOMPARE(f.rt.reads.size(), 1);
        QCOMPARE(f.rt.reads.first().second, 5);
        f.session->setActive(false);
        emit f.rt.messageCreated(msg(6, kPeer, "pong"));
        QCOMPARE(f.rt.reads.size(), 1);          // not read while minimised
        QCOMPARE(f.rt.delivered, QList<qint64>{6});
        f.session->setActive(true);               // coming back to the window reads it
        QCOMPARE(f.rt.reads.last().second, 6);
    }

    void unreadMarkersComeFromServerNotificationsAndSurviveRestart() {
        FakeApi api;
        FakeRealtime rt;
        Conversation c;
        c.id = kConv;
        c.userId = kPeer;
        c.displayName = "Pia";
        api.convs = {c};
        NotificationItem n;
        n.id = 1;
        n.type = "message";
        n.conversationId = kConv;
        n.actor.id = kPeer;
        api.notes = {n};
        ChatStore store(&api, &rt);
        store.start(kMe);
        QTRY_COMPARE_WITH_TIMEOUT(store.conversations()->unreadCount(), 1, 2000);
        QVERIFY(store.conversations()->isUnread(kConv));
        store.openChat(kPeer, "Pia", "pia", QString());
        QTRY_VERIFY_WITH_TIMEOUT(!store.session()->loading(), 2000);
        QTRY_COMPARE_WITH_TIMEOUT(store.conversations()->unreadCount(), 0, 2000);
        store.stop();
        QCOMPARE(store.conversations()->count(), 0);
    }

    void taskDropsTheContinuationWhenTheOwnerDiesFirst() {
        // Qt 6.4's QFuture::then(context) asserts here; Task must not.
        Deferred<int> d;
        bool called = false;
        auto* owner = new QObject;
        Task<int>(d.future())
            .then(owner, [&](int) { called = true; })
            .onFailed(owner, [&](const ApiError&) { called = true; });
        pump(10);
        delete owner;
        d.resolve(1);
        pump(50);
        QVERIFY(!called);
    }

    void taskRunsExactlyOneHandlerAndNeverSynchronously() {
        QObject owner;
        int ok = 0, failed = 0;
        Task<int>(readyFuture(5)).then(&owner, [&](int v) { ok += v; }).onFailed(&owner, [&](const ApiError&) { ++failed; });
        QCOMPARE(ok, 0);  // not inside the call that registered it
        QTRY_COMPARE_WITH_TIMEOUT(ok, 5, 1000);
        QCOMPARE(failed, 0);

        Deferred<void> bad;
        bad.reject(ApiError(ApiError::Kind::Client, "nope"));
        QString message;
        Task<void>(bad.future()).then(&owner, [&] { ++ok; }).onFailed(&owner, [&](const ApiError& e) { message = e.message(); });
        QTRY_COMPARE_WITH_TIMEOUT(message, QStringLiteral("nope"), 1000);
        QCOMPARE(ok, 5);

        // Only onFailed registered, and the producer vanishes: reported as Canceled.
        std::optional<ApiError::Kind> kind;
        {
            Deferred<void> orphan;
            Task<void>(orphan.future()).onFailed(&owner, [&](const ApiError& e) { kind = e.kind(); });
            pump(10);
        }
        QTRY_VERIFY_WITH_TIMEOUT(kind.has_value(), 1000);
        QCOMPARE(*kind, ApiError::Kind::Canceled);
    }

    void closingAChatWithARequestInFlightIsSafe() {
        Fixture f;
        for (int i = 1; i <= 40; ++i) f.api.history << msg(i, kPeer, QString::number(i));
        f.open();
        f.session->loadOlder();
        f.session.reset();  // destroyed while its continuation is pending
        pump(50);
    }

    void jsonParsingToleratesStringIdsNullsAndFractionalSeconds() {
        const QJsonObject mj{{"id", "42"}, {"conversationId", "7"}, {"userId", 2}, {"content", "hi"},
                             {"createdAt", "2026-12-09T21:39:14.981Z"}, {"status", "read"}, {"clientMessageId", "abc"}};
        const Message m = Message::fromJson(mj, "http://x");
        QCOMPARE(m.id, 42);
        QCOMPARE(m.conversationId, 7);
        QCOMPARE(m.state, DeliveryState::Read);
        QVERIFY(m.createdAt.isValid());

        const QJsonObject cj{{"id", "9"}, {"userId", "2"}, {"username", "pia"}, {"displayName", "Pia"},
                             {"avatarUrl", "/uploads/a.webp"}, {"latestContent", QJsonValue::Null}};
        const Conversation c = Conversation::fromJson(cj, "http://srv:3000");
        QCOMPARE(c.avatarUrl, QStringLiteral("http://srv:3000/uploads/a.webp"));
        QVERIFY(!c.latestContent.has_value());
        QVERIFY(!c.latestCreatedAt.isValid());

        const QJsonObject nj{{"id", "100"}, {"type", "friend_request"}, {"actorId", "5"}, {"username", "bob"},
                             {"displayName", "Bob"}, {"createdAt", "2026-01-01T00:00:00Z"}};
        const NotificationItem n = NotificationItem::fromJson(nj, "");
        QCOMPARE(n.id, 100);
        QCOMPARE(n.actor.id, 5);  // the actor's id, not the notification's
    }

    void themeParsesAndValidatesColours() {
        QCoreApplication::setOrganizationName("SynapseTest");
        QCoreApplication::setApplicationName("SynapseThemeTest");
        QSettings().clear();
        ThemeStore t;
        QVERIFY(t.setColor("primary", "#112233"));
        QCOMPARE(t.primary(), QColor("#112233"));
        QVERIFY(t.setColor("primary", "80112233"));  // alpha first, '#' optional
        QCOMPARE(t.primary().alpha(), 0x80);
        QVERIFY(!t.setColor("primary", "#12345"));
        QVERIFY(!t.setColor("primary", "red"));
        QVERIFY(!t.setColor("nonsense", "#112233"));
        t.applyPreset(true);
        QVERIFY(t.isDark());
        t.setDark(false);  // untouched dark preset follows the switch
        QCOMPARE(t.background(), QColor("#f8f9ff"));
        QSettings().clear();
    }
};

QTEST_MAIN(ChatLogic)
#include "test_chat_logic.moc"
