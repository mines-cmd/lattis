#include "fakehttpserver.h"
#include "steamsession.h"
#include "steamauth.h"

#include <QDir>
#include <QDirIterator>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

namespace {
const QByteArray kBegin = "/IAuthenticationService/BeginAuthSessionViaQR/v1/";
const QByteArray kPoll = "/IAuthenticationService/PollAuthSessionStatus/v1/";
const QByteArray kAccess = "/IAuthenticationService/GenerateAccessTokenForApp/v1/";
const QString kSteamId = QStringLiteral("76561198000000001");
const QString kFirefox = QStringLiteral("Mozilla/5.0 (X11; Linux x86_64; rv:146.0) Gecko/20100101 Firefox/146.0");
const QByteArray kFinalize = "/jwt/finalizelogin";
const QByteArray kRefresh = "/jwt/refresh";
const QByteArray kTransferStore = "/transfer/store";

QByteArray jwt(const QString &subject, qint64 expiresIn)
{
    const auto part = [](const QJsonObject &o) {
        return QJsonDocument(o).toJson(QJsonDocument::Compact).toBase64(QByteArray::Base64UrlEncoding
                                                                         | QByteArray::OmitTrailingEquals);
    };
    return part({{"alg", "none"}}) + "." + part({{"sub", subject}, {"exp", QDateTime::currentSecsSinceEpoch() + expiresIn}})
        + ".sig";
}

FakeHttpServer::Response answer(int eresult, const QJsonObject &response = {})
{
    return {200, QJsonDocument(QJsonObject{{"response", response}}).toJson(QJsonDocument::Compact), 0,
            "x-eresult: " + QByteArray::number(eresult) + "\r\n"};
}

QJsonObject inputOf(const FakeHttpServer::Request &request)
{
    const QUrlQuery form(QString::fromUtf8(request.body));
    return QJsonDocument::fromJson(form.queryItemValue(QStringLiteral("input_json"), QUrl::FullyDecoded).toUtf8())
        .object();
}

// Counts the keyring's writes and deletes.
class SpyStore : public MemorySecretStore
{
public:
    bool persistent() const override { return true; }
    bool remove(const Attributes &attributes, QString *error = nullptr) override
    {
        ++removals;
        return MemorySecretStore::remove(attributes, error);
    }
    std::atomic<int> removals{0};
};

// A keyring whose write waits (a locked keyring and a prompt) or is refused.
class SlowStore : public MemorySecretStore
{
public:
    bool persistent() const override { return true; }
    bool store(const QString &label, const Attributes &attributes, const QByteArray &secret,
               QString *error = nullptr) override
    {
        QThread::msleep(300);
        if (refuse)
            return false;
        return MemorySecretStore::store(label, attributes, secret, error);
    }
    std::atomic<bool> refuse{false};
};

QStringList listing(const QString &dir)
{
    QStringList all;
    QDirIterator it(dir, QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext())
        all.append(it.next());
    all.sort();
    return all;
}
}

class SteamAuthTest : public QObject
{
    Q_OBJECT

    FakeHttpServer *m_server = nullptr;
    std::shared_ptr<SpyStore> m_store;
    SteamAuth *m_auth = nullptr;

    void signedInTokens(const QByteArray &refresh)
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(1, {{"refresh_token", QString::fromUtf8(refresh)},
                                       {"access_token", QString::fromUtf8(jwt(kSteamId, 3600))},
                                       {"account_name", "someone"}}));
    }

private slots:
    void init()
    {
        m_server = new FakeHttpServer;
        m_store = std::make_shared<SpyStore>();
        m_auth = new SteamAuth(m_store, m_server->url(), m_server->url(), m_server->url());
    }

    void cleanup()
    {
        delete m_auth;
        delete m_server;
    }

    void readsTheTokenClaims()
    {
        const auto claims = SteamAuth::parseToken(jwt(kSteamId, 100));
        QVERIFY(claims.valid);
        QCOMPARE(claims.subject, kSteamId);
        QVERIFY(claims.expires > QDateTime::currentDateTimeUtc());
        QVERIFY(!SteamAuth::parseToken("nonsense").valid);
        QVERIFY(!SteamAuth::parseToken("a.b.c").valid);
    }

    void approvedSignInKeepsTheTokenInTheKeyring()
    {
        const QByteArray refresh = jwt(kSteamId, 86400 * 200);
        signedInTokens(refresh);
        m_auth->startSignIn();
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QCOMPARE(m_auth->steamId(), kSteamId);
        QCOMPARE(m_auth->accountName(), QStringLiteral("someone"));
        QVERIFY(m_auth->challengeUrl().isEmpty());
        QTRY_VERIFY(m_auth->keptInKeyring());
        QCOMPARE(m_store->read(SteamAuth::itemAttributes(kSteamId)), std::optional<QByteArray>(refresh));

        const auto beginRequest = m_server->requestsTo(kBegin).first();
        const QJsonObject begin = inputOf(beginRequest);
        QCOMPARE(begin.value("platform_type").toInt(), 2);
        QCOMPARE(begin.value("website_id").toString(), QStringLiteral("Store"));
        const QJsonObject details = begin.value("device_details").toObject();
        QCOMPARE(details.value("platform_type").toInt(), 2);
        QVERIFY(details.value("device_friendly_name").toString().contains("Firefox"));
        QCOMPARE(QString::fromUtf8(beginRequest.headers.value("user-agent")), kFirefox);
        QCOMPARE(details.value("device_friendly_name").toString(), kFirefox);
        const QJsonObject poll = inputOf(m_server->requestsTo(kPoll).first());
        QCOMPARE(poll.value("client_id").toString(), QStringLiteral("100"));
        QCOMPARE(poll.value("request_id").toString(), QStringLiteral("cmVx"));
    }

    void theCodeRotatesWhileWaiting()
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(1, {{"new_challenge_url", "https://s.team/q/1/200"}, {"new_client_id", "200"}}));
        m_server->on(kPoll, answer(1));
        m_auth->startSignIn();
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::Waiting);
        QCOMPARE(m_auth->challengeUrl(), QStringLiteral("https://s.team/q/1/100"));
        QTRY_COMPARE(m_auth->challengeUrl(), QStringLiteral("https://s.team/q/1/200"));
        QTRY_VERIFY(m_server->requestsTo(kPoll).size() >= 3);
        QCOMPARE(inputOf(m_server->requestsTo(kPoll).at(2)).value("client_id").toString(), QStringLiteral("200"));
        QCOMPARE(m_auth->status(), SteamAuth::Status::Waiting);
    }

    void anExpiredCodeCanBeReplaced()
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(27));
        m_auth->startSignIn();
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::CodeExpired);
        QVERIFY(m_auth->challengeUrl().isEmpty());
        const int polls = m_server->requestsTo(kPoll).size();
        QTest::qWait(60);
        QCOMPARE(m_server->requestsTo(kPoll).size(), polls);

        m_server->clear(kBegin);
        m_server->clear(kPoll);
        signedInTokens(jwt(kSteamId, 86400));
        m_auth->startSignIn();
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
    }

    void cancellingStopsPolling()
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(1));
        m_auth->startSignIn();
        QTRY_VERIFY(m_server->requestsTo(kPoll).size() >= 2);
        m_auth->cancel();
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedOut);
        QVERIFY(m_auth->challengeUrl().isEmpty());
        QTest::qWait(30);
        const int polls = m_server->requestsTo(kPoll).size();
        QTest::qWait(80);
        QCOMPARE(m_server->requestsTo(kPoll).size(), polls);
        QVERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void aRefusedBeginShowsAnError()
    {
        m_server->on(kBegin, answer(2));
        m_auth->startSignIn();
        QTRY_VERIFY(!m_auth->error().isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedOut);
    }

    void anUnreadableRefreshTokenClearsTheCode()
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(1, {{"refresh_token", "nonsense"}, {"account_name", "someone"}}));
        m_auth->startSignIn();
        QTRY_VERIFY(!m_auth->error().isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedOut);
        QVERIFY(m_auth->challengeUrl().isEmpty());
    }

    void signOutAndCancelAnswerWaitingCallbacks()
    {
        m_server->on(kBegin, answer(1, {{"challenge_url", "https://s.team/q/1/100"},
                                        {"client_id", "100"},
                                        {"request_id", "cmVx"},
                                        {"interval", 0.01}}));
        m_server->on(kPoll, answer(1, {{"refresh_token", QString::fromUtf8(jwt(kSteamId, 86400))},
                                       {"account_name", "someone"}}));
        m_auth->startSignIn();
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        // No access token came with the sign-in, so asking for one is a request that stays waiting.
        FakeHttpServer::Response slow = finalizeAnswer(*m_server, kSteamId);
        slow.delayMs = 300;
        m_server->on(kFinalize, slow);
        QStringList errors;
        m_auth->accessToken(this, [&](const QString &, const QString &error) { errors.append(error); });
        m_auth->accessToken(this, [&](const QString &, const QString &error) { errors.append(error); });
        QVERIFY(errors.isEmpty());
        m_auth->signOut();
        QCOMPARE(errors, (QStringList{QStringLiteral("Signed out"), QStringLiteral("Signed out")}));
    }

    void signOutDeletesTheItemAndTheTokens()
    {
        signedInTokens(jwt(kSteamId, 86400));
        m_auth->startSignIn();
        QTRY_VERIFY(m_auth->keptInKeyring());
        m_auth->signOut();
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedOut);
        QTRY_VERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
        bool called = false;
        m_auth->accessToken(this, [&](const QString &token, const QString &error) {
            called = true;
            QVERIFY(token.isEmpty());
            QVERIFY(!error.isEmpty());
        });
        QVERIFY(called);
    }

    void anOldClientTokenIsExchangedThroughTheWebApi()
    {
        const QByteArray refresh = steamJwt(kSteamId, 86400 * 100, {"client", "renew"});
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), refresh);
        const QString access = QString::fromUtf8(jwt(kSteamId, 86400));
        m_server->on(kAccess, answer(1, {{"access_token", access}}));

        QSignalSpy restored(m_auth, &SteamAuth::restored);
        m_auth->restore(kSteamId);
        QTRY_COMPARE(restored.size(), 1);
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QVERIFY(m_auth->keptInKeyring());

        QStringList got;
        for (int i = 0; i < 2; ++i) {
            m_auth->accessToken(this, [&](const QString &token, const QString &error) {
                QVERIFY2(error.isEmpty(), qPrintable(error));
                got.append(token);
            });
        }
        QTRY_COMPARE(got.size(), 2);
        QCOMPARE(got, (QStringList{access, access}));
        QCOMPARE(m_server->requestsTo(kAccess).size(), 1);
        const QJsonObject input = inputOf(m_server->requestsTo(kAccess).first());
        QCOMPARE(input.value("refresh_token").toString(), QString::fromUtf8(refresh));
        QCOMPARE(input.value("steamid").toString(), kSteamId);

        m_auth->accessToken(this, [&](const QString &token, const QString &) { got.append(token); });
        QCOMPARE(got.size(), 3);
        QCOMPARE(m_server->requestsTo(kAccess).size(), 1);
    }

    void aRefusedOldTokenDeletesTheItem()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), steamJwt(kSteamId, 86400, {"mobile"}));
        m_server->on(kAccess, answer(15));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);

        QString error;
        m_auth->accessToken(this, [&](const QString &, const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::TokenRefused);
        QTRY_COMPARE(m_store->removals.load(), 1);
        QVERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void aSteamOutageKeepsAnOldTokensItem()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), steamJwt(kSteamId, 86400, {"client"}));
        m_server->on(kAccess, answer(20));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QString error;
        m_auth->accessToken(this, [&](const QString &, const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QCOMPARE(m_store->removals.load(), 0);
        QVERIFY(m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void anExpiredStoredTokenIsDeleted()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, -10));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::TokenRefused);
        QTRY_VERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void anotherAccountsItemIsNotRestored()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400));
        m_auth->restore(QStringLiteral("76561198000000002"));
        QTest::qWait(50);
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedOut);
    }

    void withoutAKeyringTheSessionLastsInMemory()
    {
        auto memory = std::make_shared<MemorySecretStore>();
        SteamAuth auth(memory, m_server->url(), m_server->url(), m_server->url());
        signedInTokens(jwt(kSteamId, 86400));
        auth.startSignIn();
        QTRY_COMPARE(auth.status(), SteamAuth::Status::SignedIn);
        QTest::qWait(30);
        QVERIFY(!auth.keptInKeyring());

        auth.signOut();
        QCOMPARE(auth.status(), SteamAuth::Status::SignedOut);
    }

    void aSignOutDuringASlowKeyringWriteLeavesNoToken()
    {
        auto slow = std::make_shared<SlowStore>();
        SteamAuth auth(slow, m_server->url(), m_server->url(), m_server->url());
        signedInTokens(jwt(kSteamId, 86400));
        auth.startSignIn();
        QTRY_COMPARE(auth.status(), SteamAuth::Status::SignedIn);
        auth.signOut();
        QTest::qWait(900);
        QVERIFY(!slow->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void aRefusedKeyringWriteIsReported()
    {
        auto refusing = std::make_shared<SlowStore>();
        refusing->refuse = true;
        SteamAuth auth(refusing, m_server->url(), m_server->url(), m_server->url());
        signedInTokens(jwt(kSteamId, 86400));
        auth.startSignIn();
        QTRY_COMPARE(auth.status(), SteamAuth::Status::SignedIn);
        QTRY_VERIFY(auth.keyringRefused());
        QVERIFY(!auth.keptInKeyring());
        auth.signOut();
        QVERIFY(!auth.keyringRefused());
    }

    void nothingIsWrittenToTheDataDir()
    {
        QTemporaryDir data;
        QVERIFY(data.isValid());
        qputenv("LATTIS_DATA", data.path().toUtf8());
        const QStringList before = listing(data.path());
        signedInTokens(jwt(kSteamId, 86400));
        answerBrowserSession(*m_server, kSteamId);
        m_auth->startSignIn();
        QTRY_VERIFY(m_auth->keptInKeyring());
        QString token;
        m_auth->accessToken(this, [&](const QString &t, const QString &) { token = t; });
        QTRY_VERIFY(!token.isEmpty());
        m_auth->signOut();
        QTest::qWait(50);
        qunsetenv("LATTIS_DATA");
        QCOMPARE(listing(data.path()), before);
    }

    void finalizingTheLoginGivesTheStoreCookieAsTheToken()
    {
        const QByteArray refresh = jwt(kSteamId, 86400 * 100);
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), refresh);
        answerBrowserSession(*m_server, kSteamId);
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        // Nothing is asked for before the first token is.
        QVERIFY(m_server->requests.isEmpty());

        QStringList got;
        for (int i = 0; i < 2; ++i) {
            m_auth->accessToken(this, [&](const QString &token, const QString &error) {
                QVERIFY2(error.isEmpty(), qPrintable(error));
                got.append(token);
            });
        }
        QTRY_COMPARE(got.size(), 2);
        QCOMPARE(got.first(), got.last());
        const auto claims = SteamAuth::parseToken(got.first().toUtf8());
        QVERIFY(claims.valid);
        QCOMPARE(claims.subject, kSteamId);
        QCOMPARE(claims.audience, QStringList{QStringLiteral("web:store")});

        QCOMPARE(m_server->requestsTo(kFinalize).size(), 1);
        const QUrlQuery finalize(QString::fromUtf8(m_server->requestsTo(kFinalize).first().body));
        QCOMPARE(finalize.queryItemValue("nonce", QUrl::FullyDecoded), QString::fromUtf8(refresh));
        QVERIFY(!finalize.queryItemValue("sessionid").isEmpty());
        QVERIFY(finalize.queryItemValue("redir", QUrl::FullyDecoded).endsWith("/login/home/?goto="));

        QCOMPARE(m_server->requestsTo(kTransferStore).size(), 1);
        const QUrlQuery transfer(QString::fromUtf8(m_server->requestsTo(kTransferStore).first().body));
        QCOMPARE(transfer.queryItemValue("nonce"), QStringLiteral("transfer-nonce"));
        QCOMPARE(transfer.queryItemValue("auth"), QStringLiteral("transfer-auth"));
        QCOMPARE(transfer.queryItemValue("steamID"), kSteamId);

        for (const auto &request : m_server->requests)
            QCOMPARE(QString::fromUtf8(request.headers.value("user-agent")), kFirefox);
        QVERIFY(m_server->requestsTo(kAccess).isEmpty());
    }

    // The cookie outlives the minute a token is renewed early by about a second, so a short wait makes it due.
    void aTokenDueIsRenewedByTheRefreshEndpoint()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400 * 100));
        answerBrowserSession(*m_server, kSteamId, 62);
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QString first;
        m_auth->accessToken(this, [&](const QString &token, const QString &) { first = token; });
        QTRY_VERIFY(!first.isEmpty());
        QTest::qWait(2300);

        m_server->on(kRefresh, {302, {}, 0, "Location: " + m_server->url("/login/settoken").toString().toUtf8() + "\r\n"});
        FakeHttpServer::Response settoken = storeCookie(kSteamId, 86400);
        settoken.status = 302;
        settoken.extraHeaders += "Location: " + m_server->url("/").toString().toUtf8() + "\r\n";
        m_server->on("/login/settoken", settoken);
        QString renewed;
        m_auth->accessToken(this, [&](const QString &token, const QString &error) {
            QVERIFY2(error.isEmpty(), qPrintable(error));
            renewed = token;
        });
        QTRY_VERIFY(!renewed.isEmpty());
        QVERIFY(renewed != first);
        QCOMPARE(m_server->requestsTo(kFinalize).size(), 1);
        const auto refresh = m_server->requestsTo(kRefresh);
        QCOMPARE(refresh.size(), 1);
        QVERIFY(refresh.first().target.contains("redir=http"));
        QVERIFY(refresh.first().headers.value("cookie").contains("steamLoginSecure="));
        QCOMPARE(QString::fromUtf8(refresh.first().headers.value("user-agent")), kFirefox);
        QVERIFY(SteamAuth::parseToken(renewed.toUtf8()).expires > QDateTime::currentDateTimeUtc().addSecs(3600));
    }

    void aFailedRefreshFallsBackToFinalizingAgain()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400 * 100));
        m_server->on(kFinalize, finalizeAnswer(*m_server, kSteamId));
        m_server->on(kTransferStore, storeCookie(kSteamId, 62));
        m_server->on(kTransferStore, storeCookie(kSteamId, 86400));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QString first;
        m_auth->accessToken(this, [&](const QString &token, const QString &) { first = token; });
        QTRY_VERIFY(!first.isEmpty());
        QTest::qWait(2300);

        m_server->on(kRefresh, {400, QByteArray("{}")});
        QString second;
        m_auth->accessToken(this, [&](const QString &token, const QString &error) {
            QVERIFY2(error.isEmpty(), qPrintable(error));
            second = token;
        });
        QTRY_VERIFY(!second.isEmpty());
        QVERIFY(second != first);
        QCOMPARE(m_server->requestsTo(kRefresh).size(), 1);
        QCOMPARE(m_server->requestsTo(kFinalize).size(), 2);
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
    }

    void aRefusedBrowserRefreshTokenDeletesTheItem()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400 * 100));
        m_server->on(kFinalize, {200, QByteArray(R"({"success":false,"error":5})")});
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);

        QString error;
        m_auth->accessToken(this, [&](const QString &, const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::TokenRefused);
        QCOMPARE(error, QStringLiteral("Your Steam sign-in expired"));
        QTRY_COMPARE(m_store->removals.load(), 1);
        QVERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void networkErrorsAndTransientResultsKeepTheBrowserItem()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400 * 100));
        m_server->on(kFinalize, {503, QByteArray("busy")});
        m_server->on(kFinalize, {200, QByteArray(R"({"success":false,"error":20})")});
        m_server->on(kFinalize, {200, QByteArray("<html>try later</html>")});
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        for (int i = 0; i < 3; ++i) {
            QString error;
            bool done = false;
            m_auth->accessToken(this, [&](const QString &, const QString &e) {
                error = e;
                done = true;
            });
            QTRY_VERIFY(done);
            QVERIFY(!error.isEmpty());
        }
        QCOMPARE(m_server->requestsTo(kFinalize).size(), 3);
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QCOMPARE(m_store->removals.load(), 0);
        QVERIFY(m_store->read(SteamAuth::itemAttributes(kSteamId)));
    }

    void anOldClientTokenIsUsedThenDropped()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId),
                       steamJwt(kSteamId, 86400 * 100, {"client", "renew"}));
        // The first access token is about to run out, so the next call asks Steam again.
        m_server->on(kAccess, answer(1, {{"access_token", QString::fromUtf8(jwt(kSteamId, 30))}}));
        m_server->on(kAccess, answer(15));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);

        QString token;
        m_auth->accessToken(this, [&](const QString &t, const QString &) { token = t; });
        QTRY_VERIFY(!token.isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::SignedIn);

        QString error;
        m_auth->accessToken(this, [&](const QString &, const QString &e) { error = e; });
        QTRY_VERIFY(!error.isEmpty());
        QCOMPARE(m_auth->status(), SteamAuth::Status::TokenRefused);
        QTRY_VERIFY(!m_store->read(SteamAuth::itemAttributes(kSteamId)));
        QVERIFY(m_server->requestsTo(kFinalize).isEmpty());
    }

    void theBrowserUserAgentGoesOnlyToSteamsHosts()
    {
        m_store->store(QStringLiteral("x"), SteamAuth::itemAttributes(kSteamId), jwt(kSteamId, 86400 * 100));
        const QJsonObject own{{"url", m_server->url(kTransferStore).toString()},
                              {"params", QJsonObject{{"nonce", "n"}, {"auth", "a"}}}};
        // Another host name for the same fixture server: asking it would show in the server's log.
        QUrl foreign = m_server->url(QStringLiteral("/transfer/other"));
        foreign.setHost(QStringLiteral("localhost"));
        const QJsonObject other{{"url", foreign.toString()}, {"params", QJsonObject{{"nonce", "n"}, {"auth", "a"}}}};
        m_server->on(kFinalize, {200, QJsonDocument(QJsonObject{{"steamID", kSteamId},
                                                                  {"transfer_info", QJsonArray{other, own}}})
                                          .toJson(QJsonDocument::Compact)});
        m_server->on(kTransferStore, storeCookie(kSteamId, 86400));
        m_server->on("/transfer/other", storeCookie(kSteamId, 86400));
        m_auth->restore(kSteamId);
        QTRY_COMPARE(m_auth->status(), SteamAuth::Status::SignedIn);
        QString token;
        m_auth->accessToken(this, [&](const QString &t, const QString &) { token = t; });
        QTRY_VERIFY(!token.isEmpty());

        QVERIFY(m_server->requestsTo("/transfer/other").isEmpty());
        QCOMPARE(m_server->requestsTo(kTransferStore).size(), 1);
        for (const auto &request : m_server->requests)
            QCOMPARE(QString::fromUtf8(request.headers.value("user-agent")), kFirefox);
    }
};

QTEST_MAIN(SteamAuthTest)
#include "steamauth_test.moc"
