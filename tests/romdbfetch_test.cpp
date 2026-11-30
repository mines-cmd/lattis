#include "fakehttpserver.h"
#include "romdbfetch.h"
#include "testfiles.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QThread>

#include <sys/inotify.h>

namespace {
const QByteArray kDatabase = "SLUS-20312\tGran Turismo 4\n";
const QByteArray kOld = "SLUS-20001\tOld Game\n";
}

class RomDbFetchTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void keepsAnAnswerUnderTheLimit();
    void stopsABodyOverTheLimit();
    void anErrorAnswerKeepsTheOldDatabase();
    void anEmptyOrErrorPageAnswerIsNotADatabase();
    void aRedirectToHttpIsRefused();
    void aRedirectThatStaysHttpsIsFollowed();
    void aSlowAnswerIsAbortedAtTheTimeout();
    void cancelledBeforeOrDuringTheDownload();
    void anUnknownPlatformAsksNothing();
    void theFixturesModeAsksNothing();
    void aDatabaseThatCantBeWrittenKeepsTheOldOne();
    void anOldPartialFileIsRemoved();
    void theOldDatabaseIsNeverTakenAway();
    void twoDownloadsAtOnceLeaveAWholeDatabase();

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString path() const { return m_dir->filePath(QStringLiteral("ps2.tsv")); }
    QStringList files() const { return QDir(m_dir->path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot); }
};

void RomDbFetchTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    qunsetenv("LATTIS_METADATA_FIXTURES");
    qunsetenv("LATTIS_ROMDB_URL");
}

void RomDbFetchTest::keepsAnAnswerUnderTheLimit()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase});
    writeFile(path(), kOld);
    QVERIFY(RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kDatabase);
    QVERIFY(!QFile::exists(path() + ".partial"));
}

void RomDbFetchTest::stopsABodyOverTheLimit()
{
    FakeHttpServer server;
    QByteArray big = kDatabase;
    big += QByteArray(17 * 1024 * 1024, 'x');
    server.on("/ps2.tsv", {200, big});
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QVERIFY(!QFile::exists(path()));
    QVERIFY(!QFile::exists(path() + ".partial"));
}

void RomDbFetchTest::anErrorAnswerKeepsTheOldDatabase()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {404, kDatabase});
    writeFile(path(), kOld);
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kOld);
    QVERIFY(!QFile::exists(path() + ".partial"));

    server.clear("/ps2.tsv");
    server.on("/ps2.tsv", {500, "oops"});
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kOld);
}

void RomDbFetchTest::anEmptyOrErrorPageAnswerIsNotADatabase()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, {}});
    writeFile(path(), kOld);
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kOld);

    // A captive portal or a host's "not found" page, answered with a 200.
    server.clear("/ps2.tsv");
    server.on("/ps2.tsv", {200, "<!DOCTYPE html>\n<html><body><h1>Sign in to the network</h1></body></html>\n"});
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kOld);
    QVERIFY(!QFile::exists(path() + ".partial"));
}

void RomDbFetchTest::aRedirectToHttpIsRefused()
{
    FakeHttpServer plain;
    plain.on("/ps2.tsv", {200, kDatabase});
    FakeHttpServer secure;
    QVERIFY(secure.useTls(QStringLiteral(TLS_FIXTURE)));
    secure.on("/ps2.tsv", {302, {}, 0, "Location: " + plain.url("/ps2.tsv").toEncoded() + "\r\n"});
    writeFile(path(), kOld);

    QVERIFY(!RomDbFetch::download(secure.url("/").toString(), "ps2", path()));
    QCOMPARE(secure.requestsTo("/ps2.tsv").size(), 1);
    QVERIFY(plain.requests.isEmpty());
    QCOMPARE(readFile(path()), kOld);
}

void RomDbFetchTest::aRedirectThatStaysHttpsIsFollowed()
{
    FakeHttpServer secure;
    QVERIFY(secure.useTls(QStringLiteral(TLS_FIXTURE)));
    secure.on("/ps2.tsv", {302, {}, 0, "Location: " + secure.url("/moved/ps2.tsv").toEncoded() + "\r\n"});
    secure.on("/moved/ps2.tsv", {200, kDatabase});
    QVERIFY(RomDbFetch::download(secure.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kDatabase);
}

void RomDbFetchTest::aSlowAnswerIsAbortedAtTheTimeout()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase, 3000});
    writeFile(path(), kOld);
    QElapsedTimer clock;
    clock.start();
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path(), 200));
    QVERIFY2(clock.elapsed() < 2000, qPrintable(QString::number(clock.elapsed())));
    QCOMPARE(readFile(path()), kOld);
    QVERIFY(!QFile::exists(path() + ".partial"));
}

void RomDbFetchTest::cancelledBeforeOrDuringTheDownload()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase, 3000});

    // Before: nothing is asked.
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path(), 20000, [] { return true; }));
    QVERIFY(server.requests.isEmpty());

    // During: the poll sees the flag and the reply goes, long before its answer or the timeout.
    bool stop = false;
    QTimer::singleShot(150, [&] { stop = true; });
    QElapsedTimer clock;
    clock.start();
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path(), 20000, [&] { return stop; }));
    QVERIFY2(clock.elapsed() < 2000, qPrintable(QString::number(clock.elapsed())));
    QCOMPARE(server.requests.size(), 1);
    QVERIFY(!QFile::exists(path()));
    QVERIFY(!QFile::exists(path() + ".partial"));
}

void RomDbFetchTest::anUnknownPlatformAsksNothing()
{
    FakeHttpServer server;
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "no-such-platform", path()));
    QVERIFY(server.requests.isEmpty());
}

void RomDbFetchTest::theFixturesModeAsksNothing()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase});
    qputenv("LATTIS_METADATA_FIXTURES", m_dir->path().toLocal8Bit());
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QVERIFY(server.requests.isEmpty());

    // Unless the test names a database folder too.
    qputenv("LATTIS_ROMDB_URL", server.url("/").toEncoded());
    QVERIFY(RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kDatabase);
}

void RomDbFetchTest::aDatabaseThatCantBeWrittenKeepsTheOldOne()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase});

    // A folder that isn't there: nothing is made.
    const QString missing = m_dir->filePath(QStringLiteral("gone/ps2.tsv"));
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", missing));
    QVERIFY(!QFileInfo::exists(m_dir->filePath(QStringLiteral("gone"))));

    writeFile(path(), kOld);
    QVERIFY(QFile::setPermissions(m_dir->path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const auto unlock = qScopeGuard([&] {
        QFile::setPermissions(m_dir->path(),
                              QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    });
    if (QFileInfo(m_dir->path()).isWritable())
        QSKIP("a read-only folder doesn't stop this user");
    QVERIFY(!RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kOld);
    QCOMPARE(files(), QStringList{"ps2.tsv"});
}

void RomDbFetchTest::anOldPartialFileIsRemoved()
{
    // Earlier versions downloaded into this file first.
    writeFile(path() + ".partial", "SLUS-20312\tleft from a crash\n");
    RomInfo info;
    info.serial = "SLUS-20312";
    RomDb({m_dir->path(), {}}).name("ps2", {}, &info);
    QVERIFY(info.title.isEmpty());

    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase});
    QVERIFY(RomDbFetch::download(server.url("/").toString(), "ps2", path()));
    QCOMPARE(readFile(path()), kDatabase);
    QCOMPARE(files(), QStringList{"ps2.tsv"});
}

void RomDbFetchTest::theOldDatabaseIsNeverTakenAway()
{
    FakeHttpServer server;
    server.on("/ps2.tsv", {200, kDatabase});
    writeFile(path(), kOld);
    // Removing the old file before the new one is in place leaves a moment with neither, for good if the rest fails.
    const int watch = inotify_init1(IN_NONBLOCK);
    const auto closeWatch = qScopeGuard([&] { close(watch); });
    QVERIFY(inotify_add_watch(watch, QFile::encodeName(m_dir->path()).constData(), IN_DELETE | IN_MOVED_FROM) >= 0);

    QVERIFY(RomDbFetch::download(server.url("/").toString(), "ps2", path()));

    QStringList gone;
    alignas(inotify_event) char buffer[4096];
    for (ssize_t size; (size = ::read(watch, buffer, sizeof buffer)) > 0;) {
        for (const char *at = buffer; at < buffer + size;) {
            const auto *event = reinterpret_cast<const inotify_event *>(at);
            gone.append(QFile::decodeName(event->name));
            at += sizeof(inotify_event) + event->len;
        }
    }
    QVERIFY2(!gone.contains("ps2.tsv"), qPrintable(gone.join(", ")));
    QCOMPARE(readFile(path()), kDatabase);
}

// The scan and Update names have a thread each, and both can find the same database missing.
void RomDbFetchTest::twoDownloadsAtOnceLeaveAWholeDatabase()
{
    QByteArray database = kDatabase;
    for (int i = 0; i < 20000; ++i)
        database += "SLUS-" + QByteArray::number(30000 + i) + "\tAnother Game\n";
    writeFile(m_dir->filePath(QStringLiteral("source/ps2.tsv")), database);
    const QString base = QUrl::fromLocalFile(m_dir->filePath(QStringLiteral("source/"))).toString();
    const auto fetch = [base, to = path()] { RomDbFetch::download(base, "ps2", to); };

    for (int round = 0; round < 300; ++round) {
        QFile::remove(path());
        const std::unique_ptr<QThread> scan(QThread::create(fetch));
        const std::unique_ptr<QThread> updateNames(QThread::create(fetch));
        scan->start();
        updateNames->start();
        QVERIFY(scan->wait());
        QVERIFY(updateNames->wait());
        QVERIFY2(readFile(path()) == database,
                 qPrintable(QStringLiteral("round %1: %2 bytes").arg(round).arg(readFile(path()).size())));
    }
}

QTEST_GUILESS_MAIN(RomDbFetchTest)
#include "romdbfetch_test.moc"
