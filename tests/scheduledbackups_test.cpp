#include "scheduledbackups.h"
#include "backup.h"
#include "backupplan.h"
#include "pluralfallback.h"
#include "testfiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

namespace {
QDateTime at(int month, int day, int hour = 12)
{
    return QDateTime(QDate(2026, month, day), QTime(hour, 0), QTimeZone::UTC);
}

// Backups as the schedule sees them: it records what it was asked, and a test finishes each run.
class FakeHost : public ScheduledBackups::Host
{
public:
    explicit FakeHost(const QString &lastFile, std::function<QDateTime()> now) : m_lastFile(lastFile), m_now(std::move(now)) {}

    bool busy() const override { return m_busy; }
    QString start(const QString &kind, const QString &path) override
    {
        if (!m_startError.isEmpty())
            return m_startError;
        started.append({kind, path});
        running = {kind, path};
        writeFile(path + QStringLiteral(".partial"), 10);
        return {};
    }
    void cancel() override { cancelled = true; QFile::remove(running.second + QStringLiteral(".partial")); }

    // The run ends: a file is written and recorded as the real job does, or `error` is the reason.
    void finish(const QString &error = {})
    {
        QFile::remove(running.second + QStringLiteral(".partial"));
        if (error.isEmpty()) {
            writeFile(running.second, 10);
            Backup::writeLast(m_lastFile, running.first, {running.second, m_now()});
        }
        emit finished(running.first, running.second, error, true);
    }

    bool m_busy = false;
    QString m_startError;
    QList<QPair<QString, QString>> started;
    QPair<QString, QString> running;
    bool cancelled = false;

private:
    QString m_lastFile;
    std::function<QDateTime()> m_now;
};
}

class ScheduledBackupsTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase() { QCoreApplication::installTranslator(new PluralFallback(qApp)); }
    void init();
    void catchUpRunsOnce();
    void offNeverRuns();
    void notDueWaitsAndSaysWhen();
    void aBackupByHandPushesTheNextBack();
    void waitsWhileAGameRunsThenRuns();
    void waitsWhileAnotherBackupRuns();
    void waitsInTheOnboarding();
    void libraryThenSaves();
    void aFailureOfOneKindStillLetsTheOtherRun();
    void aMissingFolderWaitsAndAfterThreeDaysSaysSo();
    void theDefaultFolderIsMade();
    void aFolderInsideTheDataDirFails();
    void aFailureItemIsReplacedThenRemoved();
    void aFailureIsRememberedAcrossStarts();
    void tryAgainStartsTheKindAgain();
    void aSuccessIsListedAndOldFilesGoToTheTrash();
    void quittingMidRunLeavesNoTemporaryFileAndNoItem();
    void aStartThatIsRefusedIsAFailure();
    void theTimerChecksAfterTheFirstDelay();

private:
    std::unique_ptr<ScheduledBackups> make();
    QString folder() const { return m_dir->filePath(QStringLiteral("backups")); }
    QString lastFile() const { return Backup::lastFile(m_dir->filePath(QStringLiteral("state")), QStringLiteral("key")); }
    void backedUp(const QString &kind, const QDateTime &time)
    {
        Backup::writeLast(lastFile(), kind, {folder() + QStringLiteral("/old-") + kind + QStringLiteral(".tar.zst"), time});
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    QDateTime m_now;
    Schedule::Settings m_settings;
    QStringList m_games;
    bool m_onboarding = false;
    QStringList m_trashed;
    std::unique_ptr<FakeHost> m_host;
    int m_hostMade = 0;
};

std::unique_ptr<ScheduledBackups> ScheduledBackupsTest::make()
{
    ScheduledBackups::Setup setup;
    setup.stateDir = m_dir->filePath(QStringLiteral("state"));
    setup.dataDirKey = QStringLiteral("key");
    setup.dataDir = m_dir->filePath(QStringLiteral("data"));
    setup.home = m_dir->filePath(QStringLiteral("home"));
    setup.settings = [this] { return m_settings; };
    setup.autoFolder = [] { return QString(); };
    setup.runningGames = [this] { return m_games; };
    setup.onboarding = [this] { return m_onboarding; };
    setup.now = [this] { return m_now; };
    setup.host = [this] {
        ++m_hostMade;
        return m_host.get();
    };
    setup.trash = [this](const QString &path, QString *) {
        m_trashed.append(path);
        return QFile::remove(path);
    };
    setup.firstCheckMs = 20;
    setup.checkEveryMs = 20;
    return std::make_unique<ScheduledBackups>(setup);
}

void ScheduledBackupsTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    QDir().mkpath(folder());
    QDir().mkpath(m_dir->filePath(QStringLiteral("home")));
    QDir().mkpath(m_dir->filePath(QStringLiteral("data")));
    m_now = at(6, 15);
    m_settings = {};
    m_settings.folder = folder();
    m_games.clear();
    m_onboarding = false;
    m_trashed.clear();
    m_hostMade = 0;
    m_host = std::make_unique<FakeHost>(lastFile(), [this] { return m_now; });
}

void ScheduledBackupsTest::catchUpRunsOnce()
{
    m_settings.libraryDays = 7;
    backedUp(Backup::kLibrary, m_now.addDays(-60));
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
    QCOMPARE(m_host->started[0].first, Backup::kLibrary);
    QCOMPARE(m_host->started[0].second, folder() + u'/' + BackupPlan::fileName(Backup::kLibrary, m_now.date()));
    // Not again while it runs, and not again after: the missed weeks count as one backup.
    schedule->check();
    m_host->finish();
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
}

void ScheduledBackupsTest::offNeverRuns()
{
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(m_hostMade, 0); // Backups isn't made for a check with nothing due
    QCOMPARE(schedule->nextText(Backup::kLibrary), QString());
}

void ScheduledBackupsTest::notDueWaitsAndSaysWhen()
{
    m_settings.libraryDays = 7;
    backedUp(Backup::kLibrary, m_now.addDays(-3));
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(m_hostMade, 0);
    QCOMPARE(schedule->nextText(Backup::kLibrary), QStringLiteral("next in 4 days"));
    m_now = m_now.addDays(3).addSecs(3600 * 6);
    QCOMPARE(schedule->nextText(Backup::kLibrary), QStringLiteral("next today"));
}

void ScheduledBackupsTest::aBackupByHandPushesTheNextBack()
{
    m_settings.libraryDays = 7;
    backedUp(Backup::kLibrary, m_now.addDays(-30));
    auto schedule = make();
    // A backup made by hand yesterday, say to a USB stick, is the newest one.
    backedUp(Backup::kLibrary, m_now.addDays(-1));
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(schedule->nextText(Backup::kLibrary), QStringLiteral("next in 6 days"));
}

void ScheduledBackupsTest::waitsWhileAGameRunsThenRuns()
{
    m_settings.libraryDays = 1;
    m_games = {QStringLiteral("Some game")};
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(schedule->nextText(Backup::kLibrary), QStringLiteral("Waiting for the game to close"));
    QVERIFY(schedule->failures().isEmpty());
    // The game closes.
    m_games.clear();
    schedule->gamesChanged();
    QCOMPARE(m_host->started.size(), 1);
}

void ScheduledBackupsTest::waitsWhileAnotherBackupRuns()
{
    m_settings.savesDays = 1;
    m_host->m_busy = true;
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QVERIFY(schedule->failures().isEmpty());
    m_host->m_busy = false;
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
}

void ScheduledBackupsTest::waitsInTheOnboarding()
{
    m_settings.libraryDays = 1;
    m_onboarding = true;
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(m_hostMade, 0);
    m_onboarding = false;
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
}

void ScheduledBackupsTest::libraryThenSaves()
{
    m_settings.libraryDays = 7;
    m_settings.savesDays = 1;
    auto schedule = make();
    schedule->check();
    // Never in parallel: only the library started.
    QCOMPARE(m_host->started.size(), 1);
    QCOMPARE(m_host->started[0].first, Backup::kLibrary);
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
    m_host->finish();
    QCOMPARE(m_host->started.size(), 2);
    QCOMPARE(m_host->started[1].first, Backup::kSaves);
    m_host->finish();
    QCOMPARE(m_host->started.size(), 2);
    QVERIFY(schedule->failures().isEmpty());
}

void ScheduledBackupsTest::aFailureOfOneKindStillLetsTheOtherRun()
{
    m_settings.libraryDays = 7;
    m_settings.savesDays = 7;
    auto schedule = make();
    schedule->check();
    m_host->finish(QStringLiteral("disk error"));
    // The library failed; the saves go on, and the library isn't tried twice in the same round.
    QCOMPARE(m_host->started.size(), 2);
    QCOMPARE(m_host->started[1].first, Backup::kSaves);
    m_host->finish();
    QCOMPARE(m_host->started.size(), 2);
    const QVariantList items = schedule->failures();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items[0].toMap().value(QStringLiteral("kind")).toString(), Backup::kLibrary);
}

void ScheduledBackupsTest::aMissingFolderWaitsAndAfterThreeDaysSaysSo()
{
    m_settings.libraryDays = 7;
    m_settings.folder = m_dir->filePath(QStringLiteral("usb/backups"));
    backedUp(Backup::kLibrary, m_now.addDays(-8));
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(schedule->nextText(Backup::kLibrary), QStringLiteral("Folder not found, waiting for it"));
    // Never created on another drive, and no item yet: it was due one day ago.
    QVERIFY(!QFileInfo::exists(m_settings.folder));
    QVERIFY(schedule->failures().isEmpty());

    m_now = m_now.addDays(1);
    schedule->check();
    QVERIFY(schedule->failures().isEmpty());
    m_now = m_now.addDays(1);
    schedule->check();
    const QVariantList items = schedule->failures();
    QCOMPARE(items.size(), 1);
    const QVariantMap item = items[0].toMap();
    QVERIFY(item.value(QStringLiteral("title")).toString().contains(QStringLiteral("Library backups are waiting for")));
    QVERIFY(item.value(QStringLiteral("title")).toString().contains(m_settings.folder));
    QVERIFY(!item.value(QStringLiteral("retry")).toBool());
    QCOMPARE(m_host->started.size(), 0);

    // The drive is back.
    QDir().mkpath(m_settings.folder);
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
    QVERIFY(schedule->failures().isEmpty());
}

void ScheduledBackupsTest::theDefaultFolderIsMade()
{
    m_settings.libraryDays = 7;
    m_settings.folder.clear();
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
    const QString made = Schedule::defaultFolder(m_dir->filePath(QStringLiteral("home")));
    QVERIFY(QFileInfo(made).isDir());
    QVERIFY(m_host->started[0].second.startsWith(made));
}

void ScheduledBackupsTest::aFolderInsideTheDataDirFails()
{
    m_settings.libraryDays = 7;
    m_settings.folder = m_dir->filePath(QStringLiteral("data/backups"));
    QDir().mkpath(m_settings.folder);
    auto schedule = make();
    schedule->check();
    QCOMPARE(m_host->started.size(), 0);
    QCOMPARE(schedule->failures().size(), 1);
}

void ScheduledBackupsTest::aFailureItemIsReplacedThenRemoved()
{
    m_settings.libraryDays = 7;
    auto schedule = make();
    QSignalSpy changed(schedule.get(), &ScheduledBackups::failuresChanged);
    schedule->check();
    m_host->finish(QStringLiteral("Not enough room on usb: needs 1.2 GB"));
    QVariantList items = schedule->failures();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items[0].toMap().value(QStringLiteral("title")).toString(), QStringLiteral("Scheduled library backup failed"));
    QCOMPARE(items[0].toMap().value(QStringLiteral("detail")).toString(), QStringLiteral("Not enough room on usb: needs 1.2 GB"));
    QVERIFY(items[0].toMap().value(QStringLiteral("retry")).toBool());
    QCOMPARE(schedule->problem(Backup::kLibrary), QStringLiteral("Scheduled backup failed: Not enough room on usb: needs 1.2 GB"));

    // The next check tries again, and its failure replaces the item: still one.
    schedule->check();
    QCOMPARE(m_host->started.size(), 2);
    m_host->finish(QStringLiteral("write error"));
    items = schedule->failures();
    QCOMPARE(items.size(), 1);
    QCOMPARE(items[0].toMap().value(QStringLiteral("detail")).toString(), QStringLiteral("write error"));

    // A success removes it, and the status line's reason with it.
    schedule->check();
    m_host->finish();
    QVERIFY(schedule->failures().isEmpty());
    QCOMPARE(schedule->problem(Backup::kLibrary), QString());
    QVERIFY(changed.count() >= 3);
}

void ScheduledBackupsTest::aFailureIsRememberedAcrossStarts()
{
    m_settings.libraryDays = 7;
    {
        auto schedule = make();
        schedule->check();
        m_host->finish(QStringLiteral("write error"));
    }
    // A new start: the status line still says why, but nothing needs the user until it fails again.
    auto schedule = make();
    QCOMPARE(schedule->problem(Backup::kLibrary), QStringLiteral("Scheduled backup failed: write error"));
    QVERIFY(schedule->failures().isEmpty());
    schedule->check();
    m_host->finish();
    QCOMPARE(schedule->problem(Backup::kLibrary), QString());
    auto again = make();
    QCOMPARE(again->problem(Backup::kLibrary), QString());
}

void ScheduledBackupsTest::tryAgainStartsTheKindAgain()
{
    m_settings.libraryDays = 7;
    auto schedule = make();
    schedule->check();
    m_host->finish(QStringLiteral("write error"));
    QCOMPARE(m_host->started.size(), 1);
    schedule->retry(Backup::kLibrary);
    QCOMPARE(m_host->started.size(), 2);
}

void ScheduledBackupsTest::aSuccessIsListedAndOldFilesGoToTheTrash()
{
    m_settings.libraryDays = 1;
    m_settings.keep = 2;
    // A file the user put there, and a backup made by hand into the folder: never touched.
    const QString mine = folder() + QStringLiteral("/mine.tar.zst");
    writeFile(mine, 10);
    auto schedule = make();
    for (int run = 0; run < 3; ++run) {
        m_now = m_now.addDays(1);
        schedule->check();
        QCOMPARE(m_host->started.size(), run + 1);
        m_host->finish();
    }
    QVERIFY(m_trashed.size() == 1);
    QVERIFY(m_trashed[0].endsWith(BackupPlan::fileName(Backup::kLibrary, at(6, 16).date())));
    QVERIFY(QFileInfo::exists(mine));
    const QList<Schedule::Entry> listed = Schedule::readList(Schedule::listFile(m_dir->filePath(QStringLiteral("state")), QStringLiteral("key")));
    QCOMPARE(listed.size(), 2);
    // A success is silent.
    QVERIFY(schedule->failures().isEmpty());
}

void ScheduledBackupsTest::quittingMidRunLeavesNoTemporaryFileAndNoItem()
{
    m_settings.libraryDays = 7;
    auto schedule = make();
    schedule->check();
    const QString partial = m_host->running.second + QStringLiteral(".partial");
    QVERIFY(QFileInfo::exists(partial));
    QMetaObject::invokeMethod(qApp, "aboutToQuit");
    QVERIFY(m_host->cancelled);
    QVERIFY(!QFileInfo::exists(partial));
    // The job ends with "Cancelled": no failure, nothing recorded, and nothing starts after it.
    m_host->finish(QStringLiteral("Cancelled"));
    QVERIFY(schedule->failures().isEmpty());
    QCOMPARE(schedule->problem(Backup::kLibrary), QString());
    schedule->check();
    QCOMPARE(m_host->started.size(), 1);
    QVERIFY(Schedule::readList(Schedule::listFile(m_dir->filePath(QStringLiteral("state")), QStringLiteral("key"))).isEmpty());
}

void ScheduledBackupsTest::aStartThatIsRefusedIsAFailure()
{
    m_settings.libraryDays = 7;
    m_host->m_startError = QStringLiteral("refused");
    auto schedule = make();
    schedule->check();
    QCOMPARE(schedule->failures().size(), 1);
    QCOMPARE(schedule->problem(Backup::kLibrary), QStringLiteral("Scheduled backup failed: refused"));
}

void ScheduledBackupsTest::theTimerChecksAfterTheFirstDelay()
{
    m_settings.libraryDays = 7;
    auto schedule = make();
    schedule->start();
    QCOMPARE(m_host->started.size(), 0);
    QTRY_COMPARE(m_host->started.size(), 1);
}

QTEST_MAIN(ScheduledBackupsTest)
#include "scheduledbackups_test.moc"
