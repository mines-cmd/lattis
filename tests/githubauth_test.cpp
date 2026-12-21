#include "fakehttpserver.h"
#include "githubauth.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUrlQuery>

using Status = GitHubAuth::Status;

namespace {
const QByteArray kCode = "/login/device/code";
const QByteArray kToken = "/login/oauth/access_token";
const QByteArray kUser = "/user";

FakeHttpServer::Response json(const QJsonObject &body, int status = 200)
{
    return {status, QJsonDocument(body).toJson(QJsonDocument::Compact)};
}

FakeHttpServer::Response failed(const char *error)
{
    return json({{"error", error}});
}

FakeHttpServer::Response granted()
{
    return json({{"access_token", "gho_secret"}, {"token_type", "bearer"}});
}

// A keyring: persistent, unlike the memory store it is made of.
class KeyringStore : public MemorySecretStore
{
public:
    bool persistent() const override { return true; }
    bool store(const QString &label, const Attributes &attributes, const QByteArray &secret,
               QString *error = nullptr) override
    {
        return !refuse && MemorySecretStore::store(label, attributes, secret, error);
    }
    std::optional<QByteArray> read(const Attributes &attributes) override
    {
        ++reads;
        return MemorySecretStore::read(attributes);
    }
    std::atomic<bool> refuse{false};
    std::atomic<int> reads{0};
};

struct Setup
{
    FakeHttpServer server;
    QTemporaryDir state;
    std::shared_ptr<SecretStore> store = std::make_shared<KeyringStore>();

    Setup()
    {
        server.on(kCode, json({{"device_code", "device"}, {"user_code", "ABCD-1234"},
                               {"verification_uri", "https://github.com/login/device"}, {"expires_in", 900},
                               {"interval", 0}}));
        server.on(kUser, json({{"login", "octocat"}}));
    }

    std::unique_ptr<GitHubAuth> auth()
    {
        return std::make_unique<GitHubAuth>(store, state.path(), server.url(), server.url());
    }

    QString loginFile() const { return state.filePath(QStringLiteral("github-login")); }
    int reads() const { return static_cast<KeyringStore *>(store.get())->reads; }
    bool stored() const { return store->read(GitHubAuth::itemAttributes()).has_value(); }
};

QString tokenOf(GitHubAuth &auth)
{
    std::optional<QString> got;
    auth.token(&auth, [&got](const QString &token) { got = token; });
    if (!QTest::qWaitFor([&got] { return got.has_value(); }))
        return QStringLiteral("no answer");
    return *got;
}
}

class GitHubAuthTest : public QObject
{
    Q_OBJECT

private slots:
    void signsIn()
    {
        Setup setup;
        setup.server.on(kToken, failed("authorization_pending"));
        setup.server.on(kToken, granted());
        const auto auth = setup.auth();
        QCOMPARE(auth->status(), Status::SignedOut);

        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::Waiting);
        QCOMPARE(auth->userCode(), QStringLiteral("ABCD-1234"));
        QCOMPARE(auth->verificationUrl(), QStringLiteral("https://github.com/login/device"));
        QTRY_COMPARE(auth->status(), Status::SignedIn);
        QCOMPARE(auth->login(), QStringLiteral("octocat"));
        QVERIFY(auth->userCode().isEmpty());
        QCOMPARE(tokenOf(*auth), QStringLiteral("gho_secret"));
        QTRY_VERIFY(auth->keptInKeyring());
        QVERIFY(setup.stored());

        const auto polls = setup.server.requestsTo(kToken);
        QCOMPARE(polls.size(), 2);
        const QUrlQuery form(QString::fromUtf8(polls.first().body));
        QCOMPARE(form.queryItemValue("client_id"), QStringLiteral("Ov23liu68RaUl5i8Ipz7"));
        QCOMPARE(form.queryItemValue("device_code"), QStringLiteral("device"));
        QCOMPARE(form.queryItemValue("grant_type", QUrl::FullyDecoded),
                 QStringLiteral("urn:ietf:params:oauth:grant-type:device_code"));
        QCOMPARE(polls.first().headers.value("accept"), QByteArray("application/json"));
        QCOMPARE(setup.server.requestsTo(kUser).first().headers.value("authorization"),
                 QByteArray("Bearer gho_secret"));

        QFile file(setup.loginFile());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("octocat"));
    }

    void slowsDown()
    {
        Setup setup;
        setup.server.on(kToken, failed("slow_down"));
        const auto auth = setup.auth();
        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::Waiting);
        const int interval = auth->pollIntervalMs();
        QTRY_COMPARE(auth->pollIntervalMs(), interval + 5000);
        QCOMPARE(auth->status(), Status::Waiting);
        auth->cancel();
        QCOMPARE(auth->status(), Status::SignedOut);
    }

    void endsWithoutAToken_data()
    {
        QTest::addColumn<QByteArray>("error");
        QTest::addColumn<Status>("status");
        QTest::newRow("expired") << QByteArray("expired_token") << Status::CodeExpired;
        QTest::newRow("denied") << QByteArray("access_denied") << Status::SignedOut;
    }

    void endsWithoutAToken()
    {
        QFETCH(QByteArray, error);
        QFETCH(Status, status);
        Setup setup;
        setup.server.on(kToken, failed(error.constData()));
        const auto auth = setup.auth();
        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::Waiting);
        QTRY_COMPARE(auth->status(), status);
        QVERIFY(auth->userCode().isEmpty());
        QVERIFY(!setup.stored());
        QVERIFY(!QFile::exists(setup.loginFile()));
    }

    void reportsAStartThatFails()
    {
        Setup setup;
        setup.server.clear(kCode);
        setup.server.on(kCode, json({}, 404));
        const auto auth = setup.auth();
        QSignalSpy errors(auth.get(), &GitHubAuth::errorChanged);
        auth->startSignIn();
        QTRY_COMPARE(errors.count(), 1);
        QCOMPARE(auth->status(), Status::SignedOut);
        QVERIFY(!auth->error().isEmpty());
        auth->cancel();
        QCOMPARE(errors.count(), 2);
        QVERIFY(auth->error().isEmpty());
    }

    void signsOut()
    {
        Setup setup;
        setup.server.on(kToken, granted());
        const auto auth = setup.auth();
        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::SignedIn);

        auth->signOut();
        QCOMPARE(auth->status(), Status::SignedOut);
        QVERIFY(auth->login().isEmpty());
        QVERIFY(!QFile::exists(setup.loginFile()));
        QTRY_VERIFY(!setup.stored());
        QCOMPARE(tokenOf(*auth), QString());
    }

    void restoresFromTheStore()
    {
        Setup setup;
        setup.server.on(kToken, granted());
        {
            const auto auth = setup.auth();
            auth->startSignIn();
            QTRY_COMPARE(auth->status(), Status::SignedIn);
            QTRY_VERIFY(auth->keptInKeyring());
        }
        const int reads = setup.reads();
        const auto auth = setup.auth();
        QCOMPARE(auth->status(), Status::SignedIn);
        QCOMPARE(auth->login(), QStringLiteral("octocat"));
        QCOMPARE(setup.reads(), reads);
        QCOMPARE(tokenOf(*auth), QStringLiteral("gho_secret"));
        QCOMPARE(setup.reads(), reads + 1);
    }

    void aMissingItemSignsOut()
    {
        Setup setup;
        QFile file(setup.loginFile());
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("octocat");
        file.close();
        const auto auth = setup.auth();
        QCOMPARE(auth->status(), Status::SignedIn);
        QCOMPARE(tokenOf(*auth), QString());
        QCOMPARE(auth->status(), Status::SignedOut);
        QVERIFY(!QFile::exists(setup.loginFile()));
    }

    void withoutAKeyringNothingIsRemembered()
    {
        Setup setup;
        setup.store = std::make_shared<MemorySecretStore>();
        setup.server.on(kToken, granted());
        const auto auth = setup.auth();
        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::SignedIn);
        QVERIFY(!auth->keyringAvailable());
        QVERIFY(!auth->keptInKeyring());
        QCOMPARE(tokenOf(*auth), QStringLiteral("gho_secret"));
        QVERIFY(!QFile::exists(setup.loginFile()));
    }

    void aRefusedWriteIsNotRemembered()
    {
        Setup setup;
        static_cast<KeyringStore *>(setup.store.get())->refuse = true;
        setup.server.on(kToken, granted());
        const auto auth = setup.auth();
        auth->startSignIn();
        QTRY_COMPARE(auth->status(), Status::SignedIn);
        QTRY_VERIFY(auth->keyringRefused());
        QTRY_VERIFY(!QFile::exists(setup.loginFile()));
    }
};

QTEST_GUILESS_MAIN(GitHubAuthTest)
#include "githubauth_test.moc"
