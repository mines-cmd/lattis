#include "appimageinstall.h"
#include "appupdate.h"
#include "fakehttpserver.h"
#include "ffmpegtool.h"
#include "http.h"
#include "installer.h"
#include "metadatahttp.h"
#include "problems.h"
#include "romdbfetch.h"
#include "savesmanifest.h"
#include "secretstore.h"
#include "steamauth.h"
#include "testfiles.h"

#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QPointer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QtConcurrent>

#include <atomic>

// One slot per network rule, each run against every user of Http through the user's own API. What a user lacks is a
// row that says so: the answer is taken, or waited for.
namespace {
constexpr qint64 kMiB = 1024 * 1024;
constexpr int kUnused = 20000;  // a timeout no case runs into
// Set on the download instead of its own 2 GiB, which no test sends.
constexpr qint64 kDownloadLimit = 2 * kMiB;
constexpr int kAnswerMs = 2000; // when a slow server answers

// A request a user has started. `accepted`: the user read the whole answer. `failed`: the user tells of a failure.
struct Run
{
    std::function<bool()> done;
    std::function<bool()> accepted;
    std::function<bool()> failed = {};
};

struct Context
{
    FakeHttpServer &server;
    QString dir;
    int timeoutMs = kUnused;
    // Kept until the case is over.
    std::vector<std::shared_ptr<void>> kept;

    template<typename T, typename... Args>
    T *make(Args &&...args)
    {
        auto made = std::make_shared<T>(std::forward<Args>(args)...);
        kept.push_back(made);
        return made.get();
    }
};

struct User
{
    QByteArray name;
    QByteArray path; // where it asks
    QByteArray answer;
    QByteArray padding; // goes before the padding bytes that make the answer large
    qint64 limit = 0;   // 0: the user takes any size
    bool sameOrigin = false;
    bool timesOut = true;
    bool abortsOnQuit = false;
    bool silentOnQuit = false; // and then says nothing at all
    bool proxied = false; // a fixed https: address, reached through the server as a proxy
    QByteArray headers;
    std::function<Run(Context &)> start;
};

MetadataEndpoints endpoints(const FakeHttpServer &server)
{
    MetadataEndpoints points;
    points.twitchToken = server.url(QStringLiteral("/oauth2/token"));
    points.igdb = server.url(QStringLiteral("/v4"));
    points.steamGridDb = server.url(QStringLiteral("/api/v2"));
    points.steamStore = server.url(QStringLiteral("/store"));
    points.steamStoreSearch = server.url(QStringLiteral("/search"));
    points.steamWeb = server.url(QStringLiteral("/web"));
    points.protonDb = server.url(QStringLiteral("/protondb"));
    return points;
}

MetadataHttp *metadata(Context &c)
{
    auto *http = c.make<MetadataHttp>(c.dir, endpoints(c.server));
    Credentials keys;
    keys.igdbClientId = QStringLiteral("client");
    keys.igdbClientSecret = QStringLiteral("secret");
    keys.steamGridDbKey = QStringLiteral("grid-key");
    http->setCredentials(keys);
    http->setTimeout(c.timeoutMs);
    http->setProtonDbInterval(0);
    return http;
}

using Ask = std::function<void(MetadataHttp *, MetadataHttp::Callback)>;

std::function<Run(Context &)> metadataUser(const Ask &ask)
{
    return [ask](Context &c) {
        auto reply = std::make_shared<std::optional<MetadataReply>>();
        ask(metadata(c), [reply](const MetadataReply &r) { *reply = r; });
        return Run{[reply] { return reply->has_value(); }, [reply] { return reply->has_value() && (*reply)->ok(); }};
    };
}

Run onThread(const QFuture<bool> &future)
{
    return {[future] { return future.isFinished(); }, [future] { return future.isFinished() && future.result(); }};
}

const QByteArray kReleaseTail = R"({"tag_name":"v999","assets":[]})";

QList<User> users()
{
    QList<User> out;
    const auto igdb = [](MetadataHttp *http, MetadataHttp::Callback done) {
        http->igdb(QStringLiteral("games"), "fields id;", http, done);
    };
    out.append({.name = "igdb", .path = "/v4/games", .answer = "[]", .limit = 4 * kMiB, .sameOrigin = true,
                .abortsOnQuit = true, .silentOnQuit = true, .start = metadataUser(igdb)});
    out.append({.name = "twitch token", .path = "/oauth2/token",
                .answer = R"({"access_token":"token","expires_in":5000000})", .limit = 4 * kMiB, .sameOrigin = true,
                .abortsOnQuit = true, .silentOnQuit = true, .start = metadataUser(igdb)});
    out.append({.name = "steamgriddb", .path = "/api/v2/x", .answer = R"({"success":true,"data":[]})",
                .limit = 4 * kMiB, .sameOrigin = true, .abortsOnQuit = true, .silentOnQuit = true,
                .start = metadataUser([](MetadataHttp *http, MetadataHttp::Callback done) {
                    http->steamGridDb(QStringLiteral("/x"), {}, http, done);
                })});
    out.append({.name = "steam store", .path = "/store/x", .answer = "{}", .limit = 4 * kMiB, .abortsOnQuit = true, .silentOnQuit = true,
                .start = metadataUser([](MetadataHttp *http, MetadataHttp::Callback done) {
                    http->steamStore(QStringLiteral("/x"), {}, http, done);
                })});
    out.append({.name = "steam store search", .path = "/search/x", .answer = "{}", .limit = 4 * kMiB, .abortsOnQuit = true, .silentOnQuit = true,
                .start = metadataUser([](MetadataHttp *http, MetadataHttp::Callback done) {
                    http->steamStoreSearch(QStringLiteral("/x"), {}, http, done);
                })});
    out.append({.name = "steam web", .path = "/web/x", .answer = "{}", .limit = 4 * kMiB, .abortsOnQuit = true, .silentOnQuit = true,
                .start = metadataUser([](MetadataHttp *http, MetadataHttp::Callback done) {
                    http->steamWeb(QStringLiteral("/x"), {}, http, done);
                })});
    out.append({.name = "protondb", .path = "/protondb/x", .answer = "{}", .limit = 4 * kMiB, .abortsOnQuit = true, .silentOnQuit = true,
                .start = metadataUser([](MetadataHttp *http, MetadataHttp::Callback done) {
                    http->protonDb(QStringLiteral("/x"), http, done);
                })});
    out.append({.name = "art download", .path = "/art.png", .answer = "image", .limit = 32 * kMiB,
                .abortsOnQuit = true, .silentOnQuit = true,
                .start = [](Context &c) {
                    MetadataHttp *http = metadata(c);
                    auto error = std::make_shared<std::optional<QString>>();
                    http->download(c.server.url(QStringLiteral("/art.png")), QStringLiteral("cover-1.png"), http,
                                   [error](const QString &, const QString &e, int) { *error = e; });
                    return Run{[error] { return error->has_value(); },
                               [error] { return error->has_value() && (*error)->isEmpty(); }};
                }});
    out.append({.name = "name database", .path = "/ps2.tsv", .answer = "SLUS-20312\tGran Turismo 4\n",
                .padding = "SLUS-99999\t", .limit = 16 * kMiB, .abortsOnQuit = true,
                .start = [](Context &c) {
                    // The library sets the scan's cancel flag when it goes, which is how a quit reaches this one.
                    auto *quit = c.make<std::atomic_bool>(false);
                    auto *guard = c.make<QObject>();
                    QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, guard,
                                     [quit] { *quit = true; });
                    return onThread(QtConcurrent::run(
                        [base = c.server.url(QStringLiteral("/")).toString(), path = c.dir + QStringLiteral("/ps2.tsv"),
                         timeout = c.timeoutMs, quit] {
                            return RomDbFetch::download(base, QStringLiteral("ps2"), path, timeout,
                                                        [quit] { return quit->load(); });
                        }));
                }});
    out.append({.name = "saves manifest", .path = "/manifest.yaml",
                .answer = readFile(QStringLiteral(SAVES_FIXTURE "/manifest.yaml")), .padding = "\n#",
                .limit = 64 * kMiB, .abortsOnQuit = true,
                .start = [](Context &c) {
                    // SavesSettings sets the download's cancel flag when the app quits, as here.
                    auto *quit = c.make<std::atomic_bool>(false);
                    auto *guard = c.make<QObject>();
                    QObject::connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, guard,
                                     [quit] { *quit = true; });
                    const QFuture<SavesManifest::UpdateResult> update = QtConcurrent::run(
                        [dir = c.dir, url = c.server.url(QStringLiteral("/manifest.yaml")).toString(),
                         timeout = c.timeoutMs, quit] {
                            return SavesManifest::update(dir, url, true, timeout, [quit] { return quit->load(); });
                        });
                    return Run{[update] { return update.isFinished(); },
                               [update] {
                                   return update.isFinished()
                                          && update.result().status == SavesManifest::UpdateResult::Updated;
                               },
                               [update] { return update.result().status == SavesManifest::UpdateResult::Failed; }};
                }});
    out.append({.name = "steam sign-in", .path = "/IAuthenticationService/BeginAuthSessionViaQR/v1/",
                .answer = R"({"response":{"challenge_url":"https://s.team/q/1","client_id":"1","request_id":"x",)"
                          R"("interval":60}})",
                .timesOut = false, .headers = "x-eresult: 1\r\n",
                .start = [](Context &c) {
                    auto *auth = c.make<SteamAuth>(std::make_shared<MemorySecretStore>(), c.server.url());
                    auth->startSignIn();
                    return Run{[auth] { return auth->status() == SteamAuth::Status::Waiting || !auth->error().isEmpty(); },
                               [auth] { return auth->status() == SteamAuth::Status::Waiting; }};
                }});
    out.append({.name = "emulator release", .path = "/repos/o/r/releases/latest", .answer = kReleaseTail,
                .limit = 4 * kMiB, .abortsOnQuit = true, .proxied = true,
                .start = [](Context &c) {
                    Installer::Setup setup;
                    setup.stateDir = c.dir + QStringLiteral("/state");
                    setup.cacheDir = c.dir + QStringLiteral("/cache");
                    setup.emulators = [] {
                        EmulatorDef def;
                        def.id = QStringLiteral("emu");
                        def.name = QStringLiteral("Emu");
                        def.release = QStringLiteral("github:o/r");
                        def.releaseAsset = QStringLiteral("*.AppImage");
                        return QList<EmulatorDef>{def};
                    };
                    auto *installer = c.make<Installer>(setup);
                    installer->setTransferTimeout(c.timeoutMs);
                    installer->install(QStringLiteral("emu"));
                    const auto row = [installer] { return installer->emulators().value(QStringLiteral("emu")).toMap(); };
                    return Run{[row] { return row().value(QStringLiteral("state")) != QStringLiteral("checking"); },
                               [row] {
                                   return row().value(QStringLiteral("error")).toString().contains(
                                       QStringLiteral("has no download named"));
                               },
                               [row] { return !row().value(QStringLiteral("error")).toString().isEmpty(); }};
                }});
    out.append({.name = "launcher release", .path = "/release", .answer = kReleaseTail, .limit = 4 * kMiB,
                .abortsOnQuit = true,
                .start = [](Context &c) {
                    AppUpdate::Setup setup;
                    setup.stateDir = c.dir + QStringLiteral("/state");
                    setup.cacheDir = c.dir + QStringLiteral("/cache");
                    setup.enabled = true;
                    setup.appImage = c.dir + QStringLiteral("/lattis.AppImage");
                    writeFile(setup.appImage, "old");
                    auto *update = c.make<AppUpdate>(setup);
                    update->setCurrentVersion(QStringLiteral("1.0"));
                    update->setReleaseUrl(c.server.url(QStringLiteral("/release")));
                    update->setTransferTimeout(c.timeoutMs);
                    update->check();
                    return Run{[update] { return update->state() != QStringLiteral("checking"); },
                               [update] { return update->error().contains(QStringLiteral("has no AppImage")); },
                               [update] { return !update->error().isEmpty(); }};
                }});
    out.append({.name = "ffmpeg release", .path = "/release", .answer = kReleaseTail, .limit = 4 * kMiB,
                .abortsOnQuit = true,
                .start = [](Context &c) {
                    FfmpegTool::Setup setup;
                    setup.toolsDir = c.dir + QStringLiteral("/tools");
                    auto *tool = c.make<FfmpegTool>(setup);
                    tool->setReleaseUrl(c.server.url(QStringLiteral("/release")));
                    tool->setAssetName(QStringLiteral("ffmpeg.tar.xz"));
                    tool->setTransferTimeout(c.timeoutMs);
                    tool->install();
                    return Run{[tool] { return tool->state() != QStringLiteral("checking"); },
                               [tool] { return tool->error().contains(QStringLiteral("has no download named")); },
                               [tool] { return !tool->error().isEmpty(); }};
                }});
    out.append({.name = "download", .path = "/x.AppImage", .answer = "program", .limit = kDownloadLimit,
                .abortsOnQuit = true,
                .start = [](Context &c) {
                    ReleaseAsset asset;
                    asset.name = QStringLiteral("x.AppImage");
                    asset.url = c.server.url(QStringLiteral("/x.AppImage"));
                    auto *download = c.make<AppImageDownload>(Http::manager(), asset, QString(), c.dir);
                    download->setRelaxed(true);
                    download->setRequireChecksum(false);
                    download->setTransferTimeout(c.timeoutMs);
                    download->setMaxBytes(kDownloadLimit);
                    auto end = std::make_shared<std::optional<AppImageDownload::Result>>();
                    QObject::connect(download, &AppImageDownload::finished, download,
                                     [end](const AppImageDownload::Result &result) { *end = result; });
                    download->start();
                    return Run{[end] { return end->has_value(); },
                               [end] { return end->has_value() && (*end)->ok; },
                               [end] { return !(*end)->cancelled || !(*end)->error.isEmpty(); }};
                }});
    return out;
}

// One case's server, folder and user. A token request answers for the IGDB cases that don't test it.
struct Case
{
    explicit Case(const User &user) : user(user)
    {
        if (user.proxied) {
            tls = server.useTls(QStringLiteral(TLS_FIXTURE), true);
            QNetworkProxy::setApplicationProxy(server.proxyAddress());
        }
        server.on("/oauth2/token", {200, R"({"access_token":"token","expires_in":5000000})"});
        server.on("/v4/games", {200, "[]"});
        server.clear(user.path);
    }
    ~Case()
    {
        context.kept.clear();
        QNetworkProxy::setApplicationProxy(previous);
    }

    const User &user;
    QNetworkProxy previous = QNetworkProxy::applicationProxy();
    FakeHttpServer server;
    QTemporaryDir dir;
    Context context{server, dir.path(), kUnused, {}};
    bool tls = true;
};

// The user's answer, padded to a body of exactly `size` bytes that it still reads.
QByteArray answerOfSize(const User &user, qint64 size)
{
    QByteArray body = user.answer + user.padding;
    body += QByteArray(size - body.size() - 1, user.padding.isEmpty() ? ' ' : 'x');
    body += '\n';
    return body;
}

void addUsers()
{
    QTest::addColumn<int>("index");
    const QList<User> all = users();
    for (int i = 0; i < all.size(); ++i)
        QTest::newRow(all.at(i).name.constData()) << i;
}
}

class HttpTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void redirectToAnotherOrigin_data() { addUsers(); }
    void redirectToAnotherOrigin();
    void bodyOverTheLimit_data() { addUsers(); }
    void bodyOverTheLimit();
    void bodyAtTheLimit_data() { addUsers(); }
    void bodyAtTheLimit();
    void timeout_data() { addUsers(); }
    void timeout();
    void abortOnQuit_data() { addUsers(); }
    void abortOnQuit();
    void artAndPicturesOnlyOverHttps_data();
    void artAndPicturesOnlyOverHttps();

    void refusedSchemesSendNothing();
    void aFixtureAnswersInstead();
    void aReplyGoesWithItsOwner();
    void theAppNamesItselfOnlyWhenAsked();
    void unreadableNamesTheService();
    void errorTextDropsTheQuery();
};

void HttpTest::initTestCase()
{
    qunsetenv("LATTIS_INSTALL_FIXTURES");
    qunsetenv("LATTIS_METADATA_FIXTURES");
}

void HttpTest::redirectToAnotherOrigin()
{
    QFETCH(int, index);
    const User user = users().at(index);
    Case c(user);
    QVERIFY(c.tls);
    FakeHttpServer elsewhere;
    FakeHttpServer &target = user.proxied ? c.server : elsewhere;
    const QByteArray location = user.proxied ? QByteArray("https://github.com/moved")
                                             : elsewhere.url(QStringLiteral("/moved")).toEncoded();
    // A 307 repeats the method and the body.
    c.server.on(user.path, {307, "{}", 0, "Location: " + location + "\r\n"});
    target.on("/moved", {200, user.answer, 0, user.headers});

    const Run run = user.start(c.context);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), 10000);
    QCOMPARE(run.accepted(), !user.sameOrigin);
    QCOMPARE(target.requestsTo("/moved").size(), user.sameOrigin ? 0 : 1);
    if (user.sameOrigin)
        QVERIFY(elsewhere.requests.isEmpty());
}

void HttpTest::bodyOverTheLimit()
{
    QFETCH(int, index);
    const User user = users().at(index);
    Case c(user);
    QVERIFY(c.tls);
    // Past the user's limit, or past every small limit in use for one without.
    const qint64 size = (user.limit > 0 ? user.limit : 32 * kMiB) + kMiB;
    c.server.on(user.path, {200, answerOfSize(user, size), 0, user.headers});

    const Run run = user.start(c.context);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), 30000);
    QCOMPARE(run.accepted(), user.limit == 0);
}

void HttpTest::bodyAtTheLimit()
{
    QFETCH(int, index);
    const User user = users().at(index);
    if (user.limit == 0)
        QSKIP("no limit");
    Case c(user);
    QVERIFY(c.tls);
    c.server.on(user.path, {200, answerOfSize(user, user.limit), 0, user.headers});

    const Run run = user.start(c.context);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), 30000);
    QVERIFY(run.accepted());
}

void HttpTest::timeout()
{
    QFETCH(int, index);
    const User user = users().at(index);
    Case c(user);
    QVERIFY(c.tls);
    c.server.on(user.path, {200, user.answer, kAnswerMs, user.headers});
    c.context.timeoutMs = 200;

    QElapsedTimer clock;
    clock.start();
    const Run run = user.start(c.context);
    QTRY_VERIFY_WITH_TIMEOUT(run.done(), 10000);
    QCOMPARE(run.accepted(), !user.timesOut);
    // Over before the answer would have come, or only with it.
    QVERIFY2(user.timesOut == (clock.elapsed() < kAnswerMs - 500), qPrintable(QString::number(clock.elapsed())));
}

void HttpTest::abortOnQuit()
{
    QFETCH(int, index);
    const User user = users().at(index);
    Case c(user);
    QVERIFY(c.tls);
    c.server.on(user.path, {200, user.answer, kAnswerMs, user.headers});
    Problems::instance()->clear();

    QElapsedTimer clock;
    clock.start();
    const Run run = user.start(c.context);
    // Quit once the request is on its way.
    QTimer poll;
    connect(&poll, &QTimer::timeout, this, [&] {
        if (!c.server.requestsTo(user.path).isEmpty())
            QCoreApplication::quit();
    });
    poll.start(20);
    QTimer giveUp;
    giveUp.setSingleShot(true);
    connect(&giveUp, &QTimer::timeout, QCoreApplication::instance(), &QCoreApplication::quit);
    giveUp.start(10000);
    QCoreApplication::exec();
    poll.stop();
    giveUp.stop();
    QCOMPARE(c.server.requestsTo(user.path).size(), 1);

    if (!user.abortsOnQuit) {
        QTRY_VERIFY_WITH_TIMEOUT(run.done(), 10000);
        QVERIFY(run.accepted());
        QVERIFY(clock.elapsed() >= kAnswerMs - 500);
        return;
    }
    // Dropped before the answer would have come.
    QTRY_COMPARE_WITH_TIMEOUT(c.server.dropped, 1, 5000);
    QVERIFY2(clock.elapsed() < kAnswerMs - 500, qPrintable(QString::number(clock.elapsed())));
    if (user.silentOnQuit) {
        QTest::qWait(100);
        QVERIFY(!run.done());
    } else {
        QTRY_VERIFY_WITH_TIMEOUT(run.done(), 10000);
        QVERIFY(!run.accepted());
        QVERIFY(!run.failed || !run.failed());
    }
    QVERIFY(Problems::instance()->all().isEmpty());
}

void HttpTest::artAndPicturesOnlyOverHttps_data()
{
    QTest::addColumn<QString>("url");
    QTest::newRow("plain http") << QStringLiteral("http://pictures.example/a.png");
    QTest::newRow("a host that only looks local") << QStringLiteral("http://127.0.0.1.pictures.example/a.png");
    QTest::newRow("ftp") << QStringLiteral("ftp://127.0.0.1/a.png");
    QTest::newRow("a file") << QString(); // one of the test's own
}

// MetadataHttp::download has the rule itself, so friends' pictures are held to it like the art MetadataClient asks for.
void HttpTest::artAndPicturesOnlyOverHttps()
{
    QFETCH(QString, url);
    // Anything sent to another host would arrive here, and stays on this computer.
    FakeHttpServer proxy;
    const QNetworkProxy previous = QNetworkProxy::applicationProxy();
    QNetworkProxy::setApplicationProxy(proxy.proxyAddress());
    const auto restore = qScopeGuard([&] { QNetworkProxy::setApplicationProxy(previous); });
    QTemporaryDir dir;
    if (url.isEmpty()) {
        writeFile(dir.filePath(QStringLiteral("a.png")), "local");
        url = QUrl::fromLocalFile(dir.filePath(QStringLiteral("a.png"))).toString();
    }
    MetadataHttp http(dir.path(), endpoints(proxy));
    std::optional<QString> error;
    http.download(QUrl(url), QStringLiteral("cover-1.png"), &http,
                  [&](const QString &, const QString &e, int) { error = e; });
    QTRY_VERIFY_WITH_TIMEOUT(error.has_value(), 5000);
    QCOMPARE(*error, QStringLiteral("The launcher only downloads art over https"));
    QVERIFY(proxy.requests.isEmpty());
    QVERIFY(!QFileInfo::exists(http.downloadsDir(QStringLiteral("editor")) + QStringLiteral("/cover-1.png")));
}

void HttpTest::refusedSchemesSendNothing()
{
    Http::Policy https;
    https.schemes = {QStringLiteral("https")};
    QVERIFY(Http::allows(https, QUrl(QStringLiteral("https://example.com/a"))));
    QVERIFY(!Http::allows(https, QUrl(QStringLiteral("http://example.com/a"))));
    QVERIFY(!Http::allows(https, QUrl(QStringLiteral("file:///etc/hostname"))));
    QVERIFY(!Http::allows(https, QUrl(QStringLiteral("http://127.0.0.1/a"))));
    https.localHttp = true;
    QVERIFY(Http::allows(https, QUrl(QStringLiteral("http://127.0.0.1:1234/a"))));
    QVERIFY(!Http::allows(https, QUrl(QStringLiteral("http://localhost/a"))));
    QVERIFY(Http::allows({}, QUrl(QStringLiteral("file:///etc/hostname"))));

    FakeHttpServer server;
    https.localHttp = false;
    QVERIFY(!Http::get(QNetworkRequest(server.url(QStringLiteral("/a"))), https));
    bool read = false;
    Http::fetch(QNetworkRequest(server.url(QStringLiteral("/a"))), https, [&](QNetworkReply *) { read = true; });
    QVERIFY(!read);
    QVERIFY(server.requests.isEmpty());
}

void HttpTest::aFixtureAnswersInstead()
{
    FakeHttpServer server;
    QList<QUrl> asked;
    Http::Policy policy;
    policy.fixture = [&](const QUrl &url) {
        asked.append(url);
        return true;
    };
    const QUrl url = server.url(QStringLiteral("/a"));
    QVERIFY(!Http::get(QNetworkRequest(url), policy));
    QVERIFY(!Http::post(QNetworkRequest(url), "body", policy));
    QCOMPARE(asked, (QList<QUrl>{url, url}));
    QVERIFY(server.requests.isEmpty());
}

void HttpTest::aReplyGoesWithItsOwner()
{
    FakeHttpServer server;
    server.on("/a", {200, "{}", kAnswerMs});
    auto owner = std::make_unique<QObject>();
    const QPointer<QNetworkReply> reply = Http::get(QNetworkRequest(server.url(QStringLiteral("/a"))), {}, owner.get());
    QVERIFY(reply);
    QTRY_COMPARE_WITH_TIMEOUT(server.requests.size(), 1, 5000);
    owner.reset();
    QVERIFY(!reply);
}

void HttpTest::theAppNamesItselfOnlyWhenAsked()
{
    FakeHttpServer server;
    server.on("/a", {200, "{}"});
    const auto agent = [&](bool app) {
        Http::Policy policy;
        policy.appUserAgent = app;
        const std::unique_ptr<QNetworkReply> reply(
            Http::get(QNetworkRequest(server.url(QStringLiteral("/a"))), policy));
        if (!QTest::qWaitFor([&] { return reply->isFinished(); }, 5000))
            return QByteArray("no answer");
        return server.requests.last().headers.value("user-agent");
    };
    const QString version = QCoreApplication::applicationVersion();
    QCoreApplication::setApplicationVersion(QStringLiteral("4.5.6"));
    QCOMPARE(agent(true), (QCoreApplication::applicationName() + QStringLiteral("/4.5.6")).toUtf8());
    QVERIFY(!agent(false).contains("4.5.6"));
    QCoreApplication::setApplicationVersion(version);
}

void HttpTest::unreadableNamesTheService()
{
    QCOMPARE(Http::unreadable(QStringLiteral("IGDB")), QStringLiteral("IGDB sent an answer the launcher couldn't read"));
}

void HttpTest::errorTextDropsTheQuery()
{
    FakeHttpServer server;
    server.on("/refused", {.status = 403});
    QUrl url = server.url(QStringLiteral("/refused"));
    // A space comes out decoded in Qt's text, so what follows it has no URL to be told by.
    url.setQuery(QStringLiteral("name=two words&key=sesame"));
    QNetworkReply *reply = Http::get(QNetworkRequest(url), {}, this);
    QSignalSpy finished(reply, &QNetworkReply::finished);
    QVERIFY(finished.wait());
    const QString text = Http::errorText(reply);
    QVERIFY2(text.contains(QStringLiteral("/refused")), qPrintable(text));
    QVERIFY2(!text.contains(QStringLiteral("sesame")) && !text.contains(QStringLiteral("words")), qPrintable(text));
    reply->deleteLater();
}

QTEST_GUILESS_MAIN(HttpTest)
#include "http_test.moc"
