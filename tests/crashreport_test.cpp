#include "backuparchive.h"
#include "crashreport.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

namespace {
void write(const QString &path, const QByteArray &bytes)
{
    QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}
}

class CrashReportTest : public QObject
{
    Q_OBJECT

private slots:
    void zipHoldsTheTwoLogsAndTheLaunchLogsWithoutHomeOrSecrets();
    void keepsTheFiveNewestReports();
    void anUnknownLogIsAnError();
    void hideHomeLeavesLongerNames();
};

void CrashReportTest::zipHoldsTheTwoLogsAndTheLaunchLogsWithoutHomeOrSecrets()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString logs = dir.filePath(QStringLiteral("logs"));
    const QString home = QStringLiteral("/home/someone");
    write(logs + "/lattis-20261221-090000.log", "oldest run\n");
    write(logs + "/lattis-20261222-100000.log", "earlier run in " + home.toUtf8() + "/games\n");
    write(logs + "/lattis-20261223-110000.log", "this run\ncrashed: SIGSEGV\n");
    write(logs + "/launch/game.log", "token=hunter2 in " + home.toUtf8() + "/.wine\nplain\n");
    write(logs + "/launch/stale.log", "from before\n");
    // Older than the earlier run's start, so it is not part of these two runs.
    QFile stale(logs + "/launch/stale.log");
    QVERIFY(stale.open(QIODevice::ReadWrite));
    QVERIFY(stale.setFileTime(QDateTime(QDate(2026, 12, 1), QTime(0, 0)), QFileDevice::FileModificationTime));
    stale.close();

    CrashReport::Options options;
    options.logDir = logs;
    options.log = logs + "/lattis-20261223-110000.log";
    options.home = home;
    options.now = QDateTime(QDate(2026, 12, 23), QTime(11, 5, 6));
    const CrashReport::Result result = CrashReport::make(options);
    QVERIFY2(result.error.isEmpty(), qPrintable(result.error));
    QCOMPARE(result.path, logs + "/lattis-report-20261223-110506.zip");

    const auto entry = [&](const QString &name) {
        QString error;
        return Archive::readFirst(result.path, name, &error);
    };
    QCOMPARE(entry("lattis-20261223-110000.log").value_or(QByteArray()), QByteArray("this run\ncrashed: SIGSEGV\n"));
    QCOMPARE(entry("lattis-20261222-100000.log").value_or(QByteArray()), QByteArray("earlier run in ~/games\n"));
    QVERIFY(!entry("lattis-20261221-090000.log"));
    QVERIFY(!entry("launch/stale.log"));
    const QByteArray game = entry("launch/game.log").value_or(QByteArray());
    QVERIFY(!game.contains("hunter2"));
    QVERIFY(!game.contains(home.toUtf8()));
    QVERIFY(game.contains("~/.wine"));
    QVERIFY(game.contains("plain"));
}

void CrashReportTest::keepsTheFiveNewestReports()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    write(dir.filePath("lattis-20261223-110000.log"), "run\n");
    for (int second = 1; second <= 7; ++second) {
        CrashReport::Options options;
        options.logDir = dir.path();
        options.log = dir.filePath("lattis-20261223-110000.log");
        options.now = QDateTime(QDate(2026, 12, 23), QTime(12, 0, second));
        QVERIFY(CrashReport::make(options).error.isEmpty());
    }
    const QStringList reports = QDir(dir.path()).entryList({"lattis-report-*.zip"}, QDir::Files, QDir::Name);
    QCOMPARE(reports.size(), CrashReport::kKeep);
    QCOMPARE(reports.constFirst(), QStringLiteral("lattis-report-20261223-120003.zip"));
    QCOMPARE(reports.constLast(), QStringLiteral("lattis-report-20261223-120007.zip"));
}

void CrashReportTest::anUnknownLogIsAnError()
{
    QTemporaryDir dir;
    CrashReport::Options options;
    options.logDir = dir.path();
    options.log = dir.filePath("lattis-20261223-110000.log");
    const CrashReport::Result result = CrashReport::make(options);
    QVERIFY(result.path.isEmpty());
    QVERIFY(!result.error.isEmpty());
}

void CrashReportTest::hideHomeLeavesLongerNames()
{
    QCOMPARE(CrashReport::hideHome("/home/me/x /home/me2/y /home/me", "/home/me"),
             QByteArray("~/x /home/me2/y ~"));
    QCOMPARE(CrashReport::hideHome("/home/me/x", "/"), QByteArray("/home/me/x"));
}

QTEST_GUILESS_MAIN(CrashReportTest)
#include "crashreport_test.moc"
