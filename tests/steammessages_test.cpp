#include "fakehttpserver.h"
#include "metadatahttp.h"
#include "steammessages.h"
#include "testfiles.h"

#include <QBuffer>
#include <QDir>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

namespace {
const QString kMe = QStringLiteral("76561198000000001");
const QByteArray kSessions = "/IFriendMessagesService/GetActiveMessageSessions/v1/";
const QByteArray kRecent = "/IFriendMessagesService/GetRecentMessages/v1/";

QString friendId(qint64 account)
{
    return QString::number(SteamWebApi::kAccountIdBase + account);
}

QJsonObject session(qint64 account, qint64 lastMessage, int unread, qint64 lastView = 0)
{
    return {{"accountid_friend", account}, {"last_message", lastMessage}, {"last_view", lastView},
            {"unread_message_count", unread}};
}

FakeHttpServer::Response sessions(const QJsonArray &list, qint64 timestamp)
{
    return {200, QJsonDocument(QJsonObject{{"response", QJsonObject{{"message_sessions", list}, {"timestamp", timestamp}}}})
                     .toJson(QJsonDocument::Compact),
            0, "x-eresult: 1\r\n"};
}

FakeHttpServer::Response recent(const QString &text, qint64 account = 5, qint64 at = 100)
{
    const QJsonObject message{{"accountid", account}, {"timestamp", at}, {"message", text}};
    return {200, QJsonDocument(QJsonObject{{"response", QJsonObject{{"messages", QJsonArray{message}}}}}).toJson(QJsonDocument::Compact),
            0, "x-eresult: 1\r\n"};
}

const QByteArray kUsers = "/ISteamUserOAuth/GetUserSummaries/v1/";

QJsonObject player(qint64 account, const QString &name, const QString &avatar = {})
{
    QJsonObject o{{"steamid", friendId(account)}, {"personaname", name}};
    if (!avatar.isEmpty())
        o.insert("avatarmedium", avatar);
    return o;
}

FakeHttpServer::Response users(const QJsonArray &list)
{
    return {200, QJsonDocument(QJsonObject{{"players", list}}).toJson(QJsonDocument::Compact), 0, "x-eresult: 1\r\n"};
}

FakeHttpServer::Response failure(int status, int eresult)
{
    return {status, "{}", 0, QByteArray("x-eresult: ") + QByteArray::number(eresult) + "\r\n"};
}
}

class SteamMessagesTest : public QObject
{
    Q_OBJECT

    // The fake clock: what was scheduled, run by hand.
    struct Clock
    {
        int ms = -1;
        std::function<void()> go;
        int scheduled = 0;

        void run()
        {
            auto next = std::move(go);
            go = nullptr;
            if (next)
                next();
        }
    };

    QTemporaryDir m_dir;
    FakeHttpServer *m_server = nullptr;
    MetadataHttp *m_http = nullptr;
    SteamMessages *m_messages = nullptr;
    Clock m_clock;
    QString m_token;
    QString m_account;
    QHash<QString, SteamMessages::Contact> m_contacts;
    bool m_active = false;
    qint64 m_now = 1000000;

    QString data() const { return m_dir.filePath(QStringLiteral("data")); }
    QString cache() const { return m_dir.filePath(QStringLiteral("cache")); }

    void make()
    {
        SteamMessages::Setup setup;
        setup.dataDir = data();
        setup.cacheDir = cache();
        setup.cacheKey = QStringLiteral("key");
        setup.steamId = [this] { return m_account; };
        setup.held = [] { return false; };
        setup.http = [this] { return m_http; };
        setup.accessToken = [this](QObject *, std::function<void(const QString &)> done) { done(m_token); };
        setup.contact = [this](const QString &id) { return m_contacts.value(id); };
        setup.active = [this] { return m_active; };
        setup.nowMs = [this] { return m_now; };
        setup.after = [this](int ms, std::function<void()> go) {
            m_clock.ms = ms;
            m_clock.go = std::move(go);
            ++m_clock.scheduled;
        };
        m_messages = new SteamMessages(setup);
    }

    // One poll, to its end.
    void poll()
    {
        QSignalSpy spy(m_messages, &SteamMessages::polled);
        m_messages->pollNow();
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10000);
    }

    void answer(const FakeHttpServer::Response &response)
    {
        m_server->clear(kSessions);
        m_server->on(kSessions, response);
    }

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        QDir().mkpath(data());
        m_server = new FakeHttpServer;
        MetadataEndpoints endpoints;
        endpoints.steamWeb = m_server->url();
        m_http = new MetadataHttp(cache(), endpoints);
        m_token = QStringLiteral("TOKEN");
        m_account = kMe;
        m_contacts.clear();
        m_clock = {};
        m_active = false;
        m_now = 1000000;
        make();
    }

    void cleanup()
    {
        delete m_messages;
        delete m_http;
        delete m_server;
        QDir(m_dir.path()).removeRecursively();
    }

    void startsAfterTheDelayAndPollsEveryMinute()
    {
        answer(sessions({}, 10));
        m_messages->start(10000);
        QCOMPARE(m_clock.ms, 10000);
        QCOMPARE(m_server->requestsTo(kSessions).size(), 0);

        QSignalSpy spy(m_messages, &SteamMessages::polled);
        m_clock.run();
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10000);
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
        QCOMPARE(m_clock.ms, 60000);
        QCOMPARE(m_messages->failures(), 0);

        const QByteArray target = m_server->requestsTo(kSessions).first().target;
        QVERIFY(target.contains("access_token=TOKEN"));
        QVERIFY(target.contains("lastmessage_since=0"));
    }

    void anActiveApplicationPollsEveryHalfMinute()
    {
        answer(sessions({}, 10));
        m_active = true;
        poll();
        QCOMPARE(m_clock.ms, 30000);
        m_active = false;
        poll();
        QCOMPARE(m_clock.ms, 60000);
    }

    void becomingActivePollsAtOnce()
    {
        answer(sessions({}, 10));
        poll();
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);

        m_now += 25000;
        m_active = true;
        QSignalSpy spy(m_messages, &SteamMessages::polled);
        m_messages->activeChanged();
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10000);
        QCOMPARE(m_server->requestsTo(kSessions).size(), 2);
        QCOMPARE(m_clock.ms, 30000);
    }

    void becomingInactiveDoesNotPoll()
    {
        answer(sessions({}, 10));
        m_active = true;
        poll();
        m_now += 25000;
        m_active = false;
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
    }

    void theMinimumGapDefersRatherThanSkips()
    {
        answer(sessions({}, 10));
        poll();
        m_now += 4000;
        m_active = true;
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
        QCOMPARE(m_clock.ms, 6000);

        QSignalSpy spy(m_messages, &SteamMessages::polled);
        m_now += 6000;
        m_clock.run();
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10000);
        QCOMPARE(m_server->requestsTo(kSessions).size(), 2);
    }

    void noSecondPollWhileOneRuns()
    {
        answer(sessions({}, 10));
        QSignalSpy spy(m_messages, &SteamMessages::polled);
        m_messages->pollNow();
        QVERIFY(m_messages->busy());
        m_now += 20000;
        m_active = true;
        m_messages->activeChanged();
        QTRY_COMPARE_WITH_TIMEOUT(spy.count(), 1, 10000);
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
    }

    void backoffWinsOverActive()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(failure(500, 0));
        m_active = true;
        poll();
        QCOMPARE(m_messages->failures(), 1);
        QCOMPARE(m_clock.ms, 60000);

        m_now += 25000;
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
        QCOMPARE(m_clock.ms, 60000);

        answer(failure(500, 0));
        poll();
        QCOMPARE(m_clock.ms, 120000);
    }

    void nothingBeforeTheFirstPoll()
    {
        answer(sessions({}, 10));
        m_messages->start(10000);
        m_active = true;
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 0);
        QCOMPARE(m_clock.ms, 10000);
    }

    void becomingActiveWithoutASignInOrWithTheSwitchOffSendsNothing()
    {
        answer(sessions({}, 10));
        m_account.clear();
        poll();
        m_now += 25000;
        m_active = true;
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());

        m_account = kMe;
        writeFile(data() + "/settings.toml", "[steam]\nfriend_messages = false\n");
        m_messages->activeChanged();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 0);
    }

    void aPollNowMakesTheScheduledOneStale()
    {
        answer(sessions({}, 10));
        m_messages->start(10000);
        const auto stale = m_clock.go;
        poll();
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
        QCOMPARE(m_clock.ms, 60000);
        // The start's timer was replaced by the poll's: running it now polls nothing.
        stale();
        QVERIFY(!m_messages->busy());
        QCOMPARE(m_server->requestsTo(kSessions).size(), 1);
    }

    void aFriendIsUnreadWhenTheCountIsAboveZero()
    {
        m_contacts.insert(friendId(5), {true, QStringLiteral("Ann"), QStringLiteral("/tmp/ann.jpg")});
        answer(sessions({session(5, 300, 2), session(6, 200, 0, 200), session(7, 400, 1)}, 500));
        m_server->on(kRecent, recent(QStringLiteral("hello"), 5));
        poll();

        const auto list = m_messages->messages();
        QCOMPARE(list.size(), 2);
        // Newest first; 7 is nobody the user knows.
        QCOMPARE(list.at(0).steamId, friendId(7));
        QCOMPARE(list.at(0).name, QStringLiteral("Steam user"));
        QVERIFY(list.at(0).avatar.isEmpty());
        QCOMPARE(list.at(1).steamId, friendId(5));
        QCOMPARE(list.at(1).name, QStringLiteral("Ann"));
        QCOMPARE(list.at(1).avatar, QStringLiteral("/tmp/ann.jpg"));
        QCOMPARE(list.at(1).count, 2);
        QCOMPARE(list.at(1).lastMessage, qint64(300));
        QCOMPARE(list.at(1).at, QDateTime::fromSecsSinceEpoch(300, QTimeZone::UTC));
        // One text request per unread friend, for one message each.
        QCOMPARE(m_server->requestsTo(kRecent).size(), 2);
        QVERIFY(m_server->requestsTo(kRecent).first().target.contains("count=1"));
        QVERIFY(m_server->requestsTo(kRecent).first().target.contains("steamid1=" + kMe.toUtf8()));
    }

    void theTextOfAMessageIsFetchedOncePerMessage()
    {
        answer(sessions({session(5, 300, 1)}, 500));
        m_server->on(kRecent, recent(QStringLiteral("hi there")));
        poll();
        QCOMPARE(m_messages->messages().at(0).text, QStringLiteral("hi there"));
        poll();
        QCOMPARE(m_server->requestsTo(kRecent).size(), 1);
        QCOMPARE(m_messages->messages().at(0).text, QStringLiteral("hi there"));

        // Another message from the same friend: asked again.
        answer(sessions({session(5, 350, 2)}, 600));
        m_server->clear(kRecent);
        m_server->on(kRecent, recent(QStringLiteral("and again")));
        poll();
        QCOMPARE(m_server->requestsTo(kRecent).size(), 2);
        QCOMPARE(m_messages->messages().at(0).text, QStringLiteral("and again"));
    }

    void withTheTextOffNothingIsAskedFor()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 3)}, 500));
        poll();
        QCOMPARE(m_server->requestsTo(kRecent).size(), 0);
        const auto list = m_messages->messages();
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.at(0).count, 3);
        QVERIFY(list.at(0).text.isEmpty());
    }

    void sinceFollowsTheAnswerWhileNobodyIsUnread()
    {
        answer(sessions({}, 777));
        poll();
        poll();
        const auto requests = m_server->requestsTo(kSessions);
        QVERIFY(requests.at(0).target.contains("lastmessage_since=0"));
        QVERIFY(requests.at(1).target.contains("lastmessage_since=777"));
    }

    void whileAFriendIsUnreadEveryPollAsksForAll()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        poll();
        QVERIFY(m_server->requestsTo(kSessions).at(1).target.contains("lastmessage_since=0"));

        // Read on another device: the last message didn't move, the count did.
        answer(sessions({session(5, 300, 0, 310)}, 600));
        QSignalSpy changed(m_messages, &SteamMessages::changed);
        poll();
        QVERIFY(m_messages->messages().isEmpty());
        QCOMPARE(changed.count(), 1);
        // Nobody unread again: back to the incremental asks.
        answer(sessions({}, 700));
        poll();
        QVERIFY(m_server->requestsTo(kSessions).last().target.contains("lastmessage_since=600"));
    }

    void aFriendWhoWritesWhileNobodyIsUnreadIsFound()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({}, 500));
        poll();
        // The incremental answer has only the sessions with news.
        answer(sessions({session(6, 520, 4)}, 600));
        poll();
        QVERIFY(m_server->requestsTo(kSessions).last().target.contains("lastmessage_since=500"));
        QCOMPARE(m_messages->messages().size(), 1);
        QCOMPARE(m_messages->messages().at(0).count, 4);
    }

    void failuresBackOffAndASuccessResets()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(failure(429, 0));
        poll();
        QCOMPARE(m_messages->failures(), 1);
        QCOMPARE(m_clock.ms, 60000);

        answer(failure(200, 15));
        poll();
        QCOMPARE(m_messages->failures(), 2);
        QCOMPARE(m_clock.ms, 120000);

        answer({200, "not json", 0, "x-eresult: 1\r\n"});
        poll();
        QCOMPARE(m_messages->failures(), 3);
        QCOMPARE(m_clock.ms, 300000);

        answer(failure(500, 0));
        poll();
        QCOMPARE(m_messages->failures(), 4);
        QCOMPARE(m_clock.ms, 300000);

        answer({200, R"({"response":{"timestamp":5}})", 0, "x-eresult: 1\r\n"});
        poll();
        // No message_sessions at all is an answer of the wrong shape.
        QCOMPARE(m_messages->failures(), 5);

        answer(sessions({}, 5));
        poll();
        QCOMPARE(m_messages->failures(), 0);
        QCOMPARE(m_clock.ms, 60000);
    }

    void aFailedPollKeepsWhatWasShown()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        answer(failure(429, 0));
        poll();
        QCOMPARE(m_messages->messages().size(), 1);
    }

    void aFailedTextBacksOffButStillShowsTheFriend()
    {
        answer(sessions({session(5, 300, 2)}, 500));
        m_server->on(kRecent, failure(200, 15));
        poll();
        QCOMPARE(m_messages->failures(), 1);
        QCOMPARE(m_clock.ms, 60000);
        const auto list = m_messages->messages();
        QCOMPARE(list.size(), 1);
        QVERIFY(list.at(0).text.isEmpty());

        // The next poll asks again.
        m_server->clear(kRecent);
        m_server->on(kRecent, recent(QStringLiteral("late")));
        poll();
        QCOMPARE(m_messages->failures(), 0);
        QCOMPARE(m_messages->messages().at(0).text, QStringLiteral("late"));
    }

    void withoutASignInNothingIsSentAndNothingFails()
    {
        m_token.clear();
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        QCOMPARE(m_server->requests.size(), 0);
        QCOMPARE(m_messages->failures(), 0);
        QCOMPARE(m_clock.ms, 60000);
        QVERIFY(m_messages->messages().isEmpty());
    }

    void signingOutEmptiesTheList()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        QCOMPARE(m_messages->messages().size(), 1);
        m_token.clear();
        QSignalSpy changed(m_messages, &SteamMessages::changed);
        poll();
        QVERIFY(m_messages->messages().isEmpty());
        QCOMPARE(changed.count(), 1);
    }

    void theSwitchOffSendsNothing()
    {
        writeFile(data() + "/settings.toml", "[steam]\nfriend_messages = false\n");
        QVERIFY(!m_messages->enabled());
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        QCOMPARE(m_server->requests.size(), 0);
        QVERIFY(m_messages->messages().isEmpty());
        QCOMPARE(m_clock.ms, 60000);
    }

    void aHeldSetupSendsNothing()
    {
        delete m_messages;
        SteamMessages::Setup setup;
        setup.dataDir = data();
        setup.steamId = [] { return kMe; };
        setup.held = [] { return true; };
        setup.http = [this] { return m_http; };
        setup.accessToken = [this](QObject *, std::function<void(const QString &)> done) { done(m_token); };
        setup.after = [this](int ms, std::function<void()>) { m_clock.ms = ms; };
        m_messages = new SteamMessages(setup);
        poll();
        QCOMPARE(m_server->requests.size(), 0);
    }

    void aDismissedRowStaysHiddenUntilTheFriendWritesAgain()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        poll();
        QCOMPARE(m_messages->messages().size(), 1);

        m_messages->dismiss(friendId(5));
        QVERIFY(m_messages->messages().isEmpty());
        poll();
        QVERIFY(m_messages->messages().isEmpty());

        // They write again: back.
        answer(sessions({session(5, 340, 2)}, 600));
        poll();
        QCOMPARE(m_messages->messages().size(), 1);
        QCOMPARE(m_messages->messages().at(0).count, 2);
    }

    void aDismissedFriendWhoReadsAndWritesAgainIsBack()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        m_messages->dismiss(friendId(5));
        answer(sessions({session(5, 300, 0, 320)}, 600));
        poll();
        answer(sessions({session(5, 400, 1, 320)}, 700));
        poll();
        QCOMPARE(m_messages->messages().size(), 1);
    }

    void anUnknownSenderIsNamedByTheAccessTokenOncePerRun()
    {
        m_contacts.insert(friendId(5), {true, QStringLiteral("Ann"), {}});
        answer(sessions({session(5, 300, 1), session(7, 400, 1), session(8, 350, 1)}, 500));
        m_server->on(kUsers, users({player(7, QStringLiteral("Zed")), player(8, QStringLiteral("Yan"))}));
        poll();

        // One request, for the two nobody knows, with the token and never a key.
        const auto asked = m_server->requestsTo(kUsers);
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked.first().target.contains("access_token=TOKEN"));
        QVERIFY(asked.first().target.contains(friendId(7).toUtf8()));
        QVERIFY(asked.first().target.contains(friendId(8).toUtf8()));
        QVERIFY(!asked.first().target.contains(friendId(5).toUtf8()));
        QVERIFY(!asked.first().target.contains("key="));

        const auto list = m_messages->messages();
        QCOMPARE(list.size(), 3);
        QCOMPARE(list.at(0).name, QStringLiteral("Zed"));
        QCOMPARE(list.at(1).name, QStringLiteral("Yan"));
        // The friends cache wins and is not asked about.
        QCOMPARE(list.at(2).name, QStringLiteral("Ann"));

        poll();
        // Asked again for their presence, never for a name that is already known.
        QCOMPARE(m_server->requestsTo(kUsers).size(), 2);
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Zed"));
    }

    void aFailedLookupKeepsSteamUserAndIsRetriedWithoutFailingThePoll()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n"); // names only
        answer(sessions({session(7, 400, 1)}, 500));
        m_server->on(kUsers, failure(401, 0));
        poll();
        QCOMPARE(m_messages->failures(), 0);
        QCOMPARE(m_clock.ms, 60000);
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Steam user"));

        QSignalSpy changed(m_messages, &SteamMessages::changed);
        m_server->clear(kUsers);
        m_server->on(kUsers, users({player(7, QStringLiteral("Zed"))}));
        poll();
        QCOMPARE(m_server->requestsTo(kUsers).size(), 2);
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Zed"));
        QVERIFY(changed.count() >= 1);
    }

    void anOddOrDeniedLookupAnswerNamesNobody()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n"); // names only
        answer(sessions({session(7, 400, 1)}, 500));
        m_server->on(kUsers, {200, R"({"players":[{"steamid":"1","personaname":"Wrong"}]})", 0, "x-eresult: 1\r\n"});
        m_server->on(kUsers, {200, R"({"players":[]})", 0, "x-eresult: 1\r\n"});
        m_server->on(kUsers, {200, R"({})", 0, "x-eresult: 15\r\n"});
        m_server->on(kUsers, {200, R"({"nothing":1})", 0, "x-eresult: 1\r\n"});
        for (int i = 0; i < 4; ++i) {
            poll();
            QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Steam user"));
        }
        // Each poll asked again; none of them failed.
        QCOMPARE(m_server->requestsTo(kUsers).size(), 4);
        QCOMPARE(m_messages->failures(), 0);
    }

    void aSendersPictureIsKeptApartFromTheFriendsPictures()
    {
        QImage image(8, 8, QImage::Format_RGB32);
        image.fill(Qt::red);
        QByteArray png;
        QBuffer buffer(&png);
        buffer.open(QIODevice::WriteOnly);
        image.save(&buffer, "PNG");
        m_server->on("/hash7_medium.jpg", {200, png});

        answer(sessions({session(7, 400, 1)}, 500));
        m_server->on(kUsers, users({player(7, QStringLiteral("Zed"), m_server->url(QStringLiteral("/hash7_medium.jpg")).toString())}));
        poll();

        const QString expected = cache() + "/steam-avatars/hash7_medium.jpg";
        QCOMPARE(m_messages->messages().at(0).avatar, expected);
        QVERIFY(QFile::exists(expected));
        QVERIFY(!QImage(expected).isNull());
    }

    void contactsAreKeptOnDiskAndNotAskedForAgainInTheNextRun()
    {
        answer(sessions({session(7, 400, 1)}, 500));
        m_server->on(kUsers, users({player(7, QStringLiteral("Zed"))}));
        m_server->on(kRecent, recent(QStringLiteral("secret words"), 7));
        poll();
        QCOMPARE(m_server->requestsTo(kUsers).size(), 1);

        const QString path = SteamWebApi::contactsCachePath(cache(), QStringLiteral("key"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray bytes = file.readAll();
        QVERIFY(bytes.contains("Zed"));
        QVERIFY(!bytes.contains("secret words"));
        QVERIFY(!bytes.contains("TOKEN"));

        delete m_messages;
        make();
        poll();
        // The next run asks only about presence: the name comes from the cache.
        QCOMPARE(m_server->requestsTo(kUsers).size(), 2);
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Zed"));
    }

    void anotherAccountsContactsAreIgnored()
    {
        SteamWebApi::ContactsCache other;
        other.steamId = QStringLiteral("76561198000000099");
        other.contacts.insert(friendId(7), {QStringLiteral("Old"), {}, QDateTime::currentDateTimeUtc()});
        QVERIFY(SteamWebApi::saveContactsCache(SteamWebApi::contactsCachePath(cache(), QStringLiteral("key")), other));

        answer(sessions({session(7, 400, 1)}, 500));
        m_server->on(kUsers, users({player(7, QStringLiteral("Zed"))}));
        poll();
        QCOMPARE(m_server->requestsTo(kUsers).size(), 1);
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Zed"));
    }

    void aStaleEntryIsRefreshedWithoutHidingTheOldName()
    {
        SteamWebApi::ContactsCache old;
        old.steamId = kMe;
        old.contacts.insert(friendId(7), {QStringLiteral("Old"), {}, QDateTime::currentDateTimeUtc().addDays(-8)});
        old.contacts.insert(friendId(8), {QStringLiteral("Fresh"), {}, QDateTime::currentDateTimeUtc().addDays(-1)});
        QVERIFY(SteamWebApi::saveContactsCache(SteamWebApi::contactsCachePath(cache(), QStringLiteral("key")), old));
        delete m_messages;
        make();

        answer(sessions({session(7, 400, 1), session(8, 300, 1)}, 500));
        m_server->on(kUsers, failure(500, 0));
        poll();
        // Both are asked about, for the presence of both and the name of the stale one; the old name stays.
        const auto asked = m_server->requestsTo(kUsers);
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked.first().target.contains(friendId(7).toUtf8()));
        QVERIFY(asked.first().target.contains(friendId(8).toUtf8()));
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Old"));
        QCOMPARE(m_messages->messages().at(1).name, QStringLiteral("Fresh"));

        m_server->clear(kUsers);
        m_server->on(kUsers, users({player(7, QStringLiteral("Renamed"))}));
        poll();
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Renamed"));
        poll();
        QCOMPARE(m_server->requestsTo(kUsers).size(), 3);
    }

    void theFriendsCacheWinsOverTheContactsCache()
    {
        SteamWebApi::ContactsCache cached;
        cached.steamId = kMe;
        cached.contacts.insert(friendId(7), {QStringLiteral("Contact"), {}, QDateTime::currentDateTimeUtc().addDays(-30)});
        QVERIFY(SteamWebApi::saveContactsCache(SteamWebApi::contactsCachePath(cache(), QStringLiteral("key")), cached));
        delete m_messages;
        make();
        m_contacts.insert(friendId(7), {true, QStringLiteral("Friend"), {}});
        answer(sessions({session(7, 400, 1)}, 500));
        poll();
        QCOMPARE(m_messages->messages().at(0).name, QStringLiteral("Friend"));
        QVERIFY(m_server->requestsTo(kUsers).isEmpty());
    }

    void aSendersPresenceComesFromTheAccessTokenLookupAtEveryPoll()
    {
        QJsonObject playing = player(7, QStringLiteral("Zed"));
        playing.insert("personastate", 1);
        playing.insert("gameid", "620");
        QJsonObject online = player(8, QStringLiteral("Yan"));
        online.insert("personastate", 1);
        QJsonObject offline = player(9, QStringLiteral("Xia"));
        offline.insert("personastate", 0);
        answer(sessions({session(7, 400, 1), session(8, 350, 1), session(9, 300, 1), session(10, 200, 1)}, 500));
        m_server->on(kUsers, users({playing, online, offline, player(10, QStringLiteral("Wim"))}));
        poll();

        auto list = m_messages->messages();
        QCOMPARE(list.size(), 4);
        QCOMPARE(list.at(0).presence, QStringLiteral("playing"));
        QCOMPARE(list.at(1).presence, QStringLiteral("online"));
        QCOMPARE(list.at(2).presence, QStringLiteral("offline"));
        // An answer that says nothing about it says nothing.
        QCOMPARE(list.at(3).presence, QString());

        offline.insert("personastate", 1);
        m_server->clear(kUsers);
        m_server->on(kUsers, users({playing, online, offline, player(10, QStringLiteral("Wim"))}));
        poll();
        QCOMPARE(m_messages->messages().at(2).presence, QStringLiteral("online"));
    }

    void contactsCacheRoundTrips()
    {
        SteamWebApi::ContactsCache cache;
        cache.steamId = kMe;
        cache.contacts.insert(friendId(7), {QStringLiteral("Zed"), QStringLiteral("https://a.example/h_medium.jpg"),
                                            QDateTime::fromSecsSinceEpoch(1766300000, QTimeZone::UTC)});
        SteamWebApi::ContactsCache back;
        QVERIFY(SteamWebApi::parseContactsCache(SteamWebApi::formatContactsCache(cache), &back));
        QCOMPARE(back, cache);
        QVERIFY(!SteamWebApi::parseContactsCache("{\"version\":2}", &back));
        QVERIFY(!SteamWebApi::parseContactsCache("nope", &back));
    }

    void anotherAccountStartsFromNothing()
    {
        writeFile(data() + "/settings.toml", "[steam]\nmessage_text = false\n");
        answer(sessions({session(5, 300, 1)}, 500));
        poll();
        m_account = QStringLiteral("76561198000000002");
        answer(sessions({}, 900));
        poll();
        QVERIFY(m_messages->messages().isEmpty());
        QVERIFY(m_server->requestsTo(kSessions).last().target.contains("lastmessage_since=0"));
    }
};

QTEST_GUILESS_MAIN(SteamMessagesTest)

#include "steammessages_test.moc"
