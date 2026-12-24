#include "fakehttpserver.h"
#include "githubauth.h"
#include "releasefetcher.h"

#include <QFile>
#include <QNetworkProxy>
#include <QTemporaryDir>
#include <QTest>

namespace {
const QByteArray kPath = "/repos/o/r/releases/latest";
const QByteArray kRelease = R"({"tag_name":"v1.0","assets":[]})";

class KeyringStore : public MemorySecretStore
{
public:
    bool persistent() const override { return true; }
};

// The proxy stands in for api.github.com, over TLS; `auth` is signed in until a test says otherwise.
struct Setup
{
    FakeHttpServer server;
    QTemporaryDir dir;
    std::unique_ptr<GitHubAuth> auth;
    bool tls = false;

    explicit Setup(bool signedIn = true)
    {
        tls = server.useTls(QStringLiteral(TLS_FIXTURE), true);
        QNetworkProxy::setApplicationProxy(server.proxyAddress());
        const auto store = std::make_shared<KeyringStore>();
        if (signedIn) {
            store->store({}, GitHubAuth::itemAttributes(), "gho_secret");
            QFile file(dir.filePath(QStringLiteral("github-login")));
            if (file.open(QIODevice::WriteOnly))
                file.write("octocat");
        }
        auth = std::make_unique<GitHubAuth>(store, dir.path());
        ReleaseFetcher::setAuth([this] { return auth.get(); });
    }

    ~Setup()
    {
        ReleaseFetcher::setAuth({});
        QNetworkProxy::setApplicationProxy(QNetworkProxy::NoProxy);
    }

    ReleaseFetcher::Request request() const
    {
        return {.source = *ReleaseSources::parse(QStringLiteral("github:o/r")),
                .cacheFile = dir.filePath(QStringLiteral("release.json"))};
    }

    ReleaseFetcher::Answer ask(const ReleaseFetcher::Request &request)
    {
        std::optional<ReleaseFetcher::Answer> got;
        ReleaseFetcher::fetch(request, auth.get(), [&got](const ReleaseFetcher::Answer &answer) { got = answer; });
        if (!QTest::qWaitFor([&got] { return got.has_value(); }))
            return {.networkError = QStringLiteral("no answer")};
        return *got;
    }

    // Without the CONNECTs that open the tunnels.
    QList<FakeHttpServer::Request> gets() const
    {
        QList<FakeHttpServer::Request> out;
        for (const auto &request : server.requests) {
            if (request.method == "GET")
                out.append(request);
        }
        return out;
    }
};

FakeHttpServer::Response limited(int status)
{
    return {status, R"({"message":"API rate limit exceeded"})", 0,
            "x-ratelimit-remaining: 0\r\nx-ratelimit-reset: 1800000000\r\n"};
}
}

class ReleaseFetcherTest : public QObject
{
    Q_OBJECT

private slots:
    void sendsTheTokenToApiGitHub()
    {
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(kPath, {200, kRelease});
        QCOMPARE(setup.ask(setup.request()).json, kRelease);
        QCOMPARE(setup.gets().first().headers.value("authorization"), QByteArray("Bearer gho_secret"));
    }

    void keepsTheTokenFromOthers_data()
    {
        QTest::addColumn<QUrl>("url");
        QTest::addColumn<QByteArray>("path");
        QTest::newRow("other host") << QUrl(QStringLiteral("https://github.com/x")) << QByteArray("/x");
        QTest::newRow("http") << QUrl(QStringLiteral("http://api.github.com/x"))
                              << QByteArray("http://api.github.com/x");
    }

    void keepsTheTokenFromOthers()
    {
        QFETCH(QUrl, url);
        QFETCH(QByteArray, path);
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(path, {200, kRelease});
        ReleaseFetcher::Request request = setup.request();
        request.url = url;
        QCOMPARE(setup.ask(request).json, kRelease);
        QVERIFY(!setup.gets().first().headers.contains("authorization"));
    }

    void doesNotFollowARedirectElsewhere()
    {
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(kPath, {302, {}, 0, "Location: https://localhost/elsewhere\r\n"});
        setup.server.on("/elsewhere", {200, kRelease});
        QVERIFY(!setup.ask(setup.request()).networkError.isEmpty());
        QVERIFY(setup.server.requestsTo("/elsewhere").isEmpty());
    }

    void retriesWithoutARefusedToken()
    {
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(kPath, {401, R"({"message":"Bad credentials"})"});
        setup.server.on(kPath, {200, kRelease});
        QCOMPARE(setup.ask(setup.request()).json, kRelease);
        const auto gets = setup.gets();
        QCOMPARE(gets.size(), 2);
        QVERIFY(gets.at(0).headers.contains("authorization"));
        QVERIFY(!gets.at(1).headers.contains("authorization"));
        QCOMPARE(setup.auth->status(), GitHubAuth::Status::SignedOut);
    }

    void saysWhenTheLimitResets_data()
    {
        QTest::addColumn<bool>("signedIn");
        QTest::addColumn<int>("status");
        QTest::newRow("signed in, 403") << true << 403;
        QTest::newRow("signed out, 429") << false << 429;
    }

    void saysWhenTheLimitResets()
    {
        QFETCH(bool, signedIn);
        QFETCH(int, status);
        Setup setup(signedIn);
        QVERIFY(setup.tls);
        setup.server.on(kPath, limited(status));
        const ReleaseFetcher::Request request = setup.request();
        QString reason;
        QVERIFY(!ReleaseFetcher::read(request, setup.ask(request), &reason));
        QVERIFY2(reason.startsWith(QStringLiteral("GitHub's request limit is used up until ")), qPrintable(reason));
        QCOMPARE(reason.contains(QStringLiteral("Sign in to GitHub in Settings")), !signedIn);
    }

    void answersAnUnchangedReleaseFromTheCache()
    {
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(kPath, {200, kRelease, 0, "ETag: \"abc\"\r\n"});
        setup.server.on(kPath, {304, {}});
        const ReleaseFetcher::Request request = setup.request();
        QString reason;
        QVERIFY(ReleaseFetcher::read(request, setup.ask(request), &reason));

        QFile cache(request.cacheFile);
        QVERIFY(cache.open(QIODevice::ReadWrite));
        const QDateTime old = QDateTime::currentDateTime().addDays(-1);
        QVERIFY(cache.setFileTime(old, QFileDevice::FileModificationTime));
        cache.close();

        const ReleaseFetcher::Answer answer = setup.ask(request);
        QCOMPARE(setup.gets().last().headers.value("if-none-match"), QByteArray("\"abc\""));
        QCOMPARE(answer.json, kRelease);
        QVERIFY(answer.notModified);
        QVERIFY(!answer.fromCache);
        QVERIFY(QFileInfo(request.cacheFile).lastModified() > old.addSecs(3600));
        QVERIFY(ReleaseFetcher::read(request, answer, &reason));
    }

    void sendsNoEtagSignedOut()
    {
        Setup setup(false);
        QVERIFY(setup.tls);
        setup.server.on(kPath, {200, kRelease, 0, "ETag: \"abc\"\r\n"});
        const ReleaseFetcher::Request request = setup.request();
        QString reason;
        QVERIFY(ReleaseFetcher::read(request, setup.ask(request), &reason));
        setup.ask(request);
        QVERIFY(!setup.gets().last().headers.contains("if-none-match"));
    }

    void anAbortedCallAnswersNothing()
    {
        Setup setup;
        QVERIFY(setup.tls);
        setup.server.on(kPath, {200, kRelease});
        bool answered = false;
        ReleaseFetcher::Call *call = ReleaseFetcher::fetch(setup.request(), setup.auth.get(),
                                                           [&answered](const ReleaseFetcher::Answer &) { answered = true; });
        const QPointer<ReleaseFetcher::Call> watch = call;
        // Still reading the token.
        call->abort();
        QTRY_VERIFY(!watch);
        QTest::qWait(100);
        QVERIFY(!answered);
        QVERIFY(setup.gets().isEmpty());
    }
};

QTEST_GUILESS_MAIN(ReleaseFetcherTest)
#include "releasefetcher_test.moc"
