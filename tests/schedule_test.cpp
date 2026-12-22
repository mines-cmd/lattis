#include "backupplan.h"
#include "schedule.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

class ScheduleTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void dueAcrossIntervals();
    void dueWithoutABackup();
    void aBackupByHandPushesItBack();
    void aClockThatWentBackwardsIsDue();
    void offIsNeverDue();
    void presetsAndCustomNumbers();
    void folderOutsideBothIsFine();
    void folderInsideTheDataDirIsRefused();
    void folderInsideTheAutoFolderIsRefused();
    void aLinkIntoEitherIsRefused();
    void aMissingFolderIsJudgedByItsParent();
    void aRelativeFolderOrAFileIsRefused();
    void settingsDefaults();
    void settingsReadAPresetAndACustomNumber();
    void settingsWarnForBadValues();
    void settingsWrittenAndRemoved();
    void listRoundTrips();
    void recordingAFileAgainReplacesIt();
    void pruneKeepsTheNewest();
    void pruneNeverTouchesAnUnlistedFile();
    void pruneDropsAFileThatIsGone();
    void pruneKeepsWhatCouldNotBeTrashed();
    void pruneLeavesTheOtherKindAlone();
    void attemptsRoundTrip();

private:
    QString makeFile(const QString &path);
    Schedule::Entry entry(const QString &kind, const QString &name, int day);
    // Moves to <scratch>/trash, as QFile::moveToTrash would to the real trash.
    MovedAside::Trash fakeTrash();
    QString folder(const QString &name) const { return m_dir->filePath(name); }

    std::unique_ptr<QTemporaryDir> m_dir;
    QStringList m_trashed;
};

namespace {
QDateTime at(int month, int day, int hour = 12)
{
    return QDateTime(QDate(2026, month, day), QTime(hour, 0), QTimeZone::UTC);
}
}

void ScheduleTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_trashed.clear();
}

QString ScheduleTest::makeFile(const QString &path)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    (void)file.open(QIODevice::WriteOnly);
    file.write("x");
    return path;
}

Schedule::Entry ScheduleTest::entry(const QString &kind, const QString &name, int day)
{
    return {makeFile(folder(QStringLiteral("backups/") + name)), kind, at(3, day)};
}

MovedAside::Trash ScheduleTest::fakeTrash()
{
    return [this](const QString &path, QString *error) {
        QDir().mkpath(folder(QStringLiteral("trash")));
        if (!QDir().rename(path, folder(QStringLiteral("trash/")) + QString::number(m_trashed.size()))) {
            *error = QStringLiteral("rename failed");
            return false;
        }
        m_trashed.append(path);
        return true;
    };
}

void ScheduleTest::dueAcrossIntervals()
{
    const QDateTime last = at(3, 1);
    QVERIFY(!Schedule::due(last, 1, at(3, 2, 11)));
    QVERIFY(Schedule::due(last, 1, at(3, 2, 12)));
    QVERIFY(!Schedule::due(last, 3, at(3, 4, 11)));
    QVERIFY(Schedule::due(last, 3, at(3, 4, 12)));
    QVERIFY(!Schedule::due(last, 7, at(3, 7)));
    QVERIFY(Schedule::due(last, 7, at(3, 8)));
    QVERIFY(Schedule::due(last, 14, at(3, 15)));
    QVERIFY(!Schedule::due(last, 14, at(3, 14)));
    QVERIFY(!Schedule::due(last, 30, at(3, 30)));
    QVERIFY(Schedule::due(last, 30, at(3, 31, 12)));
    QVERIFY(Schedule::due(last, 10, at(3, 25)));
}

void ScheduleTest::dueWithoutABackup()
{
    QVERIFY(Schedule::due(QDateTime(), 7, at(3, 1)));
}

void ScheduleTest::aBackupByHandPushesItBack()
{
    const QDateTime scheduled = at(3, 1);
    QVERIFY(Schedule::due(scheduled, 7, at(3, 9)));
    // Backup::readLast gives the newest of either kind of run, so the next check sees the hand-made one.
    const QDateTime byHand = at(3, 8);
    QVERIFY(!Schedule::due(byHand, 7, at(3, 9)));
    QVERIFY(Schedule::due(byHand, 7, at(3, 15)));
}

void ScheduleTest::aClockThatWentBackwardsIsDue()
{
    QVERIFY(Schedule::due(at(3, 20), 7, at(3, 10)));
}

void ScheduleTest::offIsNeverDue()
{
    QVERIFY(!Schedule::due(QDateTime(), 0, at(3, 1)));
    QVERIFY(!Schedule::due(at(1, 1), 0, at(12, 1)));
    QVERIFY(!Schedule::due(at(1, 1), -3, at(12, 1)));
}

void ScheduleTest::presetsAndCustomNumbers()
{
    for (int days : {1, 3, 7, 14, 30})
        QVERIFY2(Schedule::isPreset(days), qPrintable(QString::number(days)));
    for (int days : {0, 2, 10, 365})
        QVERIFY2(!Schedule::isPreset(days), qPrintable(QString::number(days)));
    QCOMPARE(Schedule::defaultFolder(QStringLiteral("/home/a")), QStringLiteral("/home/a/.local/share/lattis-backups"));
}

void ScheduleTest::folderOutsideBothIsFine()
{
    QVERIFY(QDir().mkpath(folder(QStringLiteral("data"))));
    QVERIFY(QDir().mkpath(folder(QStringLiteral("auto"))));
    QVERIFY(QDir().mkpath(folder(QStringLiteral("out"))));
    QVERIFY(Schedule::folderProblem(folder(QStringLiteral("out")), folder(QStringLiteral("data")), folder(QStringLiteral("auto"))).isEmpty());
    // A sibling whose name starts like the data folder's is not inside it.
    QVERIFY(Schedule::folderProblem(folder(QStringLiteral("data-backups")), folder(QStringLiteral("data")), folder(QStringLiteral("auto"))).isEmpty());
}

void ScheduleTest::folderInsideTheDataDirIsRefused()
{
    const QString data = folder(QStringLiteral("data"));
    QVERIFY(QDir().mkpath(data + QStringLiteral("/backups")));
    QVERIFY(!Schedule::folderProblem(data, data, QString()).isEmpty());
    QVERIFY(!Schedule::folderProblem(data + QStringLiteral("/backups"), data, QString()).isEmpty());
    QVERIFY(!Schedule::folderProblem(data + QStringLiteral("/not/made/yet"), data, QString()).isEmpty());
    QVERIFY(!Schedule::folderProblem(data + QStringLiteral("/backups/../backups/"), data, QString()).isEmpty());
}

void ScheduleTest::folderInsideTheAutoFolderIsRefused()
{
    const QString data = folder(QStringLiteral("data"));
    const QString autoFolder = folder(QStringLiteral("auto"));
    QVERIFY(QDir().mkpath(autoFolder));
    QVERIFY(!Schedule::folderProblem(autoFolder, data, autoFolder).isEmpty());
    QVERIFY(!Schedule::folderProblem(autoFolder + QStringLiteral("/library"), data, autoFolder).isEmpty());
}

void ScheduleTest::aLinkIntoEitherIsRefused()
{
    const QString data = folder(QStringLiteral("data"));
    const QString autoFolder = folder(QStringLiteral("auto"));
    QVERIFY(QDir().mkpath(data + QStringLiteral("/inner")));
    QVERIFY(QDir().mkpath(autoFolder));
    QVERIFY(QFile::link(data + QStringLiteral("/inner"), folder(QStringLiteral("link-to-data"))));
    QVERIFY(QFile::link(autoFolder, folder(QStringLiteral("link-to-auto"))));
    QVERIFY(!Schedule::folderProblem(folder(QStringLiteral("link-to-data")), data, autoFolder).isEmpty());
    QVERIFY(!Schedule::folderProblem(folder(QStringLiteral("link-to-data/new")), data, autoFolder).isEmpty());
    QVERIFY(!Schedule::folderProblem(folder(QStringLiteral("link-to-auto")), data, autoFolder).isEmpty());
    // And the data folder itself being the link.
    QVERIFY(QFile::link(data, folder(QStringLiteral("data-link"))));
    QVERIFY(!Schedule::folderProblem(data + QStringLiteral("/inner"), folder(QStringLiteral("data-link")), autoFolder).isEmpty());
}

void ScheduleTest::aMissingFolderIsJudgedByItsParent()
{
    const QString data = folder(QStringLiteral("data"));
    QVERIFY(QDir().mkpath(data));
    QVERIFY(Schedule::folderProblem(folder(QStringLiteral("drive/backups")), data, QString()).isEmpty());
    QVERIFY(!QDir(folder(QStringLiteral("drive"))).exists());
}

void ScheduleTest::aRelativeFolderOrAFileIsRefused()
{
    QVERIFY(!Schedule::folderProblem(QStringLiteral("backups"), folder(QStringLiteral("data")), QString()).isEmpty());
    QVERIFY(!Schedule::folderProblem(QString(), folder(QStringLiteral("data")), QString()).isEmpty());
    const QString file = makeFile(folder(QStringLiteral("a-file")));
    QVERIFY(!Schedule::folderProblem(file, folder(QStringLiteral("data")), QString()).isEmpty());
}

void ScheduleTest::settingsDefaults()
{
    const Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings("[backup]\ncredentials = true\n", "settings.toml");
    QVERIFY(parsed.ok);
    QCOMPARE(parsed.value.schedule, Schedule::Settings());
    QVERIFY(!parsed.value.schedule.any());
    QCOMPARE(parsed.value.schedule.keep, 5);
    QVERIFY(parsed.warnings.isEmpty());
}

void ScheduleTest::settingsReadAPresetAndACustomNumber()
{
    const Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings(
        "[backup]\nschedule_library = 7\nschedule_saves = 10\nschedule_folder = \"/mnt/usb/lattis\"\nschedule_keep = 3\n",
        "settings.toml");
    QVERIFY(parsed.warnings.isEmpty());
    const Schedule::Settings &s = parsed.value.schedule;
    QCOMPARE(s.libraryDays, 7);
    QVERIFY(Schedule::isPreset(s.libraryDays));
    QCOMPARE(s.savesDays, 10);
    QVERIFY(!Schedule::isPreset(s.savesDays));
    QCOMPARE(s.days(QStringLiteral("library")), 7);
    QCOMPARE(s.days(QStringLiteral("saves")), 10);
    QCOMPARE(s.folder, QStringLiteral("/mnt/usb/lattis"));
    QCOMPARE(s.keep, 3);
    QVERIFY(s.any());

    const Parsed<BackupPlan::Settings> edge = BackupPlan::parseSettings("[backup]\nschedule_saves = 365\nschedule_library = 0\n", "settings.toml");
    QVERIFY(edge.warnings.isEmpty());
    QCOMPARE(edge.value.schedule.savesDays, 365);
    QCOMPARE(edge.value.schedule.libraryDays, 0);
}

void ScheduleTest::settingsWarnForBadValues()
{
    for (const char *line : {"schedule_library = 366", "schedule_library = -1", "schedule_library = \"weekly\"",
                             "schedule_library = 7.5", "schedule_library = true"}) {
        const Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings(QByteArray("[backup]\n") + line + "\n", "settings.toml");
        QCOMPARE(parsed.warnings.size(), 1);
        QVERIFY2(parsed.warnings.first().contains(QStringLiteral("schedule_library")), line);
        QCOMPARE(parsed.value.schedule.libraryDays, 0);
    }
    Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings(
        "[backup]\nschedule_saves = 366\nschedule_keep = 0\nschedule_folder = 4\n", "settings.toml");
    QCOMPARE(parsed.warnings.size(), 3);
    QCOMPARE(parsed.value.schedule, Schedule::Settings());
    parsed = BackupPlan::parseSettings("[backup]\nschedule_librari = 7\n", "settings.toml");
    QCOMPARE(parsed.warnings.size(), 1);
    QVERIFY(parsed.warnings.first().contains(QStringLiteral("schedule_library")));
}

void ScheduleTest::settingsWrittenAndRemoved()
{
    const QString file = folder(QStringLiteral("settings.toml"));
    const auto read = [&] {
        QFile f(file);
        (void)f.open(QIODevice::ReadOnly);
        return BackupPlan::parseSettings(f.readAll(), file);
    };
    QVERIFY(BackupPlan::saveScheduleDays(file, QStringLiteral("library"), 10));
    QVERIFY(BackupPlan::saveScheduleDays(file, QStringLiteral("saves"), 30));
    QVERIFY(BackupPlan::saveScheduleFolder(file, QStringLiteral("/mnt/usb/lattis")));
    QVERIFY(BackupPlan::saveScheduleKeep(file, 8));
    Parsed<BackupPlan::Settings> parsed = read();
    QVERIFY(parsed.warnings.isEmpty());
    QCOMPARE(parsed.value.schedule.libraryDays, 10);
    QCOMPARE(parsed.value.schedule.savesDays, 30);
    QCOMPARE(parsed.value.schedule.folder, QStringLiteral("/mnt/usb/lattis"));
    QCOMPARE(parsed.value.schedule.keep, 8);

    QVERIFY(BackupPlan::saveScheduleDays(file, QStringLiteral("library"), 0));
    QVERIFY(BackupPlan::saveScheduleDays(file, QStringLiteral("saves"), 0));
    QVERIFY(BackupPlan::saveScheduleFolder(file, QString()));
    QVERIFY(BackupPlan::saveScheduleKeep(file, Schedule::kDefaultKeep));
    parsed = read();
    QCOMPARE(parsed.value.schedule, Schedule::Settings());
    QFile f(file);
    (void)f.open(QIODevice::ReadOnly);
    QVERIFY(!f.readAll().contains("schedule_"));
}

void ScheduleTest::listRoundTrips()
{
    const QString file = folder(QStringLiteral("state/scheduled.toml"));
    QVERIFY(Schedule::readList(file).isEmpty());
    const QList<Schedule::Entry> entries = {entry(QStringLiteral("library"), QStringLiteral("a.tar.zst"), 1),
                                            entry(QStringLiteral("saves"), QStringLiteral("b.tar.zst"), 2)};
    QVERIFY(Schedule::writeList(file, entries));
    QCOMPARE(Schedule::readList(file), entries);
    QCOMPARE(Schedule::listFile(QStringLiteral("/state"), QStringLiteral("k")), QStringLiteral("/state/scheduled-backups-k.toml"));
}

void ScheduleTest::recordingAFileAgainReplacesIt()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    Schedule::Entry first = entry(QStringLiteral("library"), QStringLiteral("a.tar.zst"), 1);
    QVERIFY(Schedule::record(file, first));
    first.time = at(3, 1, 18);
    QVERIFY(Schedule::record(file, first));
    QCOMPARE(Schedule::readList(file), QList<Schedule::Entry>{first});
}

void ScheduleTest::pruneKeepsTheNewest()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    QList<Schedule::Entry> all;
    // Listed out of order: the age is the time, not the position.
    for (int day : {4, 1, 7, 2, 6, 3, 5})
        all.append(entry(QStringLiteral("library"), QStringLiteral("lib-%1.tar.zst").arg(day), day));
    QVERIFY(Schedule::writeList(file, all));

    QVERIFY(Schedule::prune(file, QStringLiteral("library"), 5, fakeTrash()).isEmpty());
    QCOMPARE(m_trashed.size(), 2);
    QVERIFY(m_trashed.contains(folder(QStringLiteral("backups/lib-1.tar.zst"))));
    QVERIFY(m_trashed.contains(folder(QStringLiteral("backups/lib-2.tar.zst"))));
    QCOMPARE(m_trashed.first(), folder(QStringLiteral("backups/lib-1.tar.zst")));
    QCOMPARE(Schedule::readList(file).size(), 5);
    for (const Schedule::Entry &e : Schedule::readList(file))
        QVERIFY(QFile::exists(e.path));

    // Nothing more to do at 5.
    m_trashed.clear();
    QVERIFY(Schedule::prune(file, QStringLiteral("library"), 5, fakeTrash()).isEmpty());
    QVERIFY(m_trashed.isEmpty());
}

void ScheduleTest::pruneNeverTouchesAnUnlistedFile()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    QList<Schedule::Entry> all;
    for (int day = 1; day <= 3; ++day)
        all.append(entry(QStringLiteral("library"), QStringLiteral("lib-%1.tar.zst").arg(day), day));
    QVERIFY(Schedule::writeList(file, all));
    // A backup made by hand into the folder, older than all of them, and one the user put there.
    const QString byHand = makeFile(folder(QStringLiteral("backups/lattis-library-2026-01-01.tar.zst")));
    const QString notes = makeFile(folder(QStringLiteral("backups/notes.txt")));

    QVERIFY(Schedule::prune(file, QStringLiteral("library"), 1, fakeTrash()).isEmpty());
    QCOMPARE(m_trashed.size(), 2);
    QVERIFY(QFile::exists(byHand));
    QVERIFY(QFile::exists(notes));
    QVERIFY(QFile::exists(folder(QStringLiteral("backups/lib-3.tar.zst"))));
}

void ScheduleTest::pruneDropsAFileThatIsGone()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    QList<Schedule::Entry> all;
    for (int day = 1; day <= 3; ++day)
        all.append(entry(QStringLiteral("saves"), QStringLiteral("saves-%1.tar.zst").arg(day), day));
    QVERIFY(Schedule::writeList(file, all));
    QVERIFY(QFile::remove(all[2].path));

    // Three listed, one gone: two remain, which fit in keep = 2, so nothing is trashed.
    QVERIFY(Schedule::prune(file, QStringLiteral("saves"), 2, fakeTrash()).isEmpty());
    QVERIFY(m_trashed.isEmpty());
    QCOMPARE(Schedule::readList(file), (QList<Schedule::Entry>{all[0], all[1]}));
}

void ScheduleTest::pruneKeepsWhatCouldNotBeTrashed()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    QList<Schedule::Entry> all;
    for (int day = 1; day <= 3; ++day)
        all.append(entry(QStringLiteral("library"), QStringLiteral("lib-%1.tar.zst").arg(day), day));
    QVERIFY(Schedule::writeList(file, all));

    const MovedAside::Trash failing = [](const QString &, QString *error) {
        *error = QStringLiteral("no trash here");
        return false;
    };
    const QString error = Schedule::prune(file, QStringLiteral("library"), 1, failing);
    QVERIFY(error.contains(QStringLiteral("no trash here")));
    QCOMPARE(Schedule::readList(file).size(), 3);
    QVERIFY(QFile::exists(all[0].path));
}

void ScheduleTest::pruneLeavesTheOtherKindAlone()
{
    const QString file = folder(QStringLiteral("scheduled.toml"));
    QList<Schedule::Entry> all;
    for (int day = 1; day <= 3; ++day) {
        all.append(entry(QStringLiteral("library"), QStringLiteral("lib-%1.tar.zst").arg(day), day));
        all.append(entry(QStringLiteral("saves"), QStringLiteral("saves-%1.tar.zst").arg(day), day));
    }
    QVERIFY(Schedule::writeList(file, all));
    QVERIFY(Schedule::prune(file, QStringLiteral("saves"), 2, fakeTrash()).isEmpty());
    QCOMPARE(m_trashed, QStringList{folder(QStringLiteral("backups/saves-1.tar.zst"))});
    QCOMPARE(Schedule::readList(file).size(), 5);
}

void ScheduleTest::attemptsRoundTrip()
{
    const QString file = Schedule::attemptsFile(folder(QStringLiteral("state")), QStringLiteral("key"));
    QVERIFY(Schedule::readAttempts(file).isEmpty());
    QVERIFY(Schedule::writeAttempt(file, QStringLiteral("library"), {at(6, 1), QStringLiteral("Not enough room: \"x\"")}));
    QVERIFY(Schedule::writeAttempt(file, QStringLiteral("saves"), {at(6, 2), {}}));
    QHash<QString, Schedule::Attempt> read = Schedule::readAttempts(file);
    QCOMPARE(read.size(), 2);
    QCOMPARE(read.value(QStringLiteral("library")).error, QStringLiteral("Not enough room: \"x\""));
    QCOMPARE(read.value(QStringLiteral("library")).time, at(6, 1));
    QVERIFY(read.value(QStringLiteral("saves")).error.isEmpty());
    // A success replaces the failure.
    QVERIFY(Schedule::writeAttempt(file, QStringLiteral("library"), {at(6, 3), {}}));
    QVERIFY(Schedule::readAttempts(file).value(QStringLiteral("library")).error.isEmpty());
}

QTEST_GUILESS_MAIN(ScheduleTest)
#include "schedule_test.moc"
