#include "datamover.h"
#include "testfiles.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include <cerrno>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace Qt::StringLiterals;

namespace {
// A drive that answers as it's told to.
class FakeFiles : public DataMover::Files
{
public:
    bool otherDrive = false;
    bool exdev = false; // renaming the data dir says "another drive" after all
    bool failLink = false;
    bool corrupt = false; // the copy of settings.toml has one byte changed
    bool failPlace = false; // a copy can't be renamed over the data dir (moving back)
    qint64 free = -2; // -2: the real one

    bool sameDrive(const fs::path &from, const fs::path &folder) const override
    {
        return !otherDrive && Files::sameDrive(from, folder);
    }
    qint64 freeSpace(const fs::path &folder) const override { return free == -2 ? Files::freeSpace(folder) : free; }
    std::error_code rename(const fs::path &from, const fs::path &to) override
    {
        if (exdev && from.filename() == "data" && to.filename() == "lattis")
            return {EXDEV, std::generic_category()};
        if (failPlace && from.filename() == "data.copying" && to.filename() == "data")
            return {EACCES, std::generic_category()};
        return Files::rename(from, to);
    }
    std::error_code makeLink(const fs::path &target, const fs::path &at) override
    {
        if (failLink && at.filename() == "data")
            return {EACCES, std::generic_category()};
        return Files::makeLink(target, at);
    }
    std::error_code copyFile(const fs::path &from, const fs::path &to,
                             const std::function<bool(qint64)> &wrote) override
    {
        const std::error_code ec = Files::copyFile(from, to, wrote);
        if (!ec && corrupt && from.filename() == "settings.toml") {
            QFile file(QString::fromStdString(to.string()));
            if (file.open(QIODevice::ReadWrite)) {
                file.seek(0);
                file.write("#");
            }
        }
        return ec;
    }
};

struct Trashed
{
    QStringList paths;
    bool refuse = false;
    bool trashFn(const QString &path, QString *error)
    {
        if (refuse) {
            *error = QStringLiteral("no trash");
            return false;
        }
        paths.append(path);
        return QDir(path).removeRecursively() || QFile::remove(path);
    }
    DataMover::Result back(FakeFiles &files, const QString &data,
                           const std::atomic_bool &cancel = std::atomic_bool(false),
                           const DataMover::Report &report = [](const DataMover::Progress &) {})
    {
        return DataMover::moveBack(files, data, cancel, report,
                                   [this](const QString &path, QString *error) { return trashFn(path, error); });
    }
    DataMover::Result run(FakeFiles &files, const QString &data, const QString &parent,
                          const std::atomic_bool &cancel = std::atomic_bool(false),
                          const DataMover::Report &report = [](const DataMover::Progress &) {})
    {
        return DataMover::move(files, data, parent, cancel, report, [this](const QString &path, QString *error) {
            if (refuse) {
                *error = QStringLiteral("no trash");
                return false;
            }
            paths.append(path);
            return QDir(path).removeRecursively() || QFile::remove(path);
        });
    }
};

class DataMoverTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QString m_data;   // <scratch>/home/data
    QString m_target; // <scratch>/drive
    int m_n = 0;

    QString at(const QString &name) const { return m_dir.path() + u'/' + name; }

    void fill(const QString &data)
    {
        writeFile(data + u"/settings.toml"_s, "[general]\nstart_fullscreen = true\n");
        writeFile(data + u"/credentials.toml"_s, "[steamgriddb]\nkey = \"k\"\n");
        writeFile(data + u"/library/games/a.toml"_s, "title = \"A\"\n");
        writeFile(data + u"/library/library.toml"_s, "format = 1\n");
        writeFile(data + u"/art/a/hero.bin"_s, qint64(3 * 1024 * 1024 + 17));
        writeFile(data + u"/run.sh"_s, "#!/bin/sh\n", true);
        QVERIFY(QDir().mkpath(data + u"/empty"_s));
        QVERIFY(QDir().mkpath(data + u"/private"_s));
        QCOMPARE(::chmod(QFile::encodeName(data + u"/private"_s).constData(), 0750), 0);
        QCOMPARE(::symlink("library/library.toml", QFile::encodeName(data + u"/link"_s).constData()), 0);
        // Older than now, to see that the times are kept.
        const timespec old[2] = {{1'600'000'000, 0}, {1'600'000'000, 0}};
        QCOMPARE(::utimensat(AT_FDCWD, QFile::encodeName(data + u"/settings.toml"_s).constData(), old, 0), 0);
    }

    void verifyMoved(const QString &data, const QString &target)
    {
        const QFileInfo link(data);
        QVERIFY(link.isSymLink());
        QCOMPARE(link.symLinkTarget(), target);
        QCOMPARE(readFile(data + u"/settings.toml"_s), QByteArray("[general]\nstart_fullscreen = true\n"));
        QCOMPARE(QFileInfo(data + u"/art/a/hero.bin"_s).size(), qint64(3 * 1024 * 1024 + 17));
        QVERIFY(QFileInfo(data + u"/empty"_s).isDir());
        QVERIFY(QFileInfo(data + u"/run.sh"_s).isExecutable());
        QVERIFY(QFileInfo(data + u"/link"_s).isSymLink());
        QCOMPARE(fs::read_symlink(fs::path(QFile::encodeName(data + u"/link"_s).constData())).string(),
                 std::string("library/library.toml"));
    }

    // The data dir is a real folder holding everything, and nothing was left beside the target.
    void verifyUntouched()
    {
        QVERIFY(!QFileInfo(m_data).isSymLink());
        QVERIFY(QFileInfo(m_data).isDir());
        QCOMPARE(readFile(m_data + u"/credentials.toml"_s), QByteArray("[steamgriddb]\nkey = \"k\"\n"));
        QCOMPARE(QFileInfo(m_data + u"/art/a/hero.bin"_s).size(), qint64(3 * 1024 * 1024 + 17));
        QVERIFY(QDir(m_target).isEmpty());
        QStringList beside = QDir(QFileInfo(m_data).absolutePath()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot);
        QCOMPARE(beside, QStringList{u"data"_s});
    }

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        const QString root = at(QString::number(++m_n));
        m_data = root + u"/home/data"_s;
        m_target = root + u"/drive"_s;
        // The names are stable per test, the folders new per test.
        QVERIFY(QDir().mkpath(m_target));
        fill(m_data);
        QVERIFY(!QTest::currentTestFailed());
        m_data = QDir::cleanPath(m_data);
    }

    void sameDriveRenames()
    {
        FakeFiles files;
        Trashed trash;
        const DataMover::Result r = trash.run(files, m_data, m_target);
        QVERIFY2(r.ok(), qPrintable(r.error));
        QVERIFY(!r.copied);
        QVERIFY(trash.paths.isEmpty());
        QCOMPARE(r.target, m_target + u"/lattis"_s);
        verifyMoved(m_data, m_target + u"/lattis"_s);
        // Renamed, not copied: the times are the originals.
        QCOMPARE(QFileInfo(m_data + u"/settings.toml"_s).lastModified().toSecsSinceEpoch(), qint64(1'600'000'000));
    }

    void otherDriveCopiesVerifiesAndTrashes()
    {
        FakeFiles files;
        files.otherDrive = true;
        Trashed trash;
        QList<DataMover::Stage> stages;
        qint64 lastDone = 0;
        const DataMover::Result r = trash.run(files, m_data, m_target, std::atomic_bool(false),
                                              [&](const DataMover::Progress &p) {
                                                  if (stages.isEmpty() || stages.last() != p.stage)
                                                      stages.append(p.stage);
                                                  if (p.stage == DataMover::Stage::Copying) {
                                                      QVERIFY(p.done >= lastDone);
                                                      lastDone = p.done;
                                                  }
                                              });
        QVERIFY2(r.ok(), qPrintable(r.error));
        QVERIFY(r.copied);
        QVERIFY(r.leftAt.isEmpty());
        QCOMPARE(trash.paths.size(), 1);
        QVERIFY(trash.paths.first().contains(u"/data.moving-"_s));
        QVERIFY(!QFileInfo::exists(trash.paths.first()));
        QVERIFY(lastDone > 3 * 1024 * 1024);
        QCOMPARE(stages, (QList<DataMover::Stage>{DataMover::Stage::Copying, DataMover::Stage::Verifying,
                                                   DataMover::Stage::Switching}));
        verifyMoved(m_data, m_target + u"/lattis"_s);
        // Times and permissions kept.
        QCOMPARE(QFileInfo(m_data + u"/settings.toml"_s).lastModified().toSecsSinceEpoch(), qint64(1'600'000'000));
        struct stat info;
        QCOMPARE(::stat(QFile::encodeName(m_target + u"/lattis/private"_s).constData(), &info), 0);
        QCOMPARE(int(info.st_mode & 07777), 0750);
        // No partial copy left beside it.
        QCOMPARE(QDir(m_target).entryList(QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{u"lattis"_s});
    }

    void renameThatCrossesDrivesFallsBackToACopy()
    {
        FakeFiles files;
        files.exdev = true;
        Trashed trash;
        // The data dir's own name is "data", the target's "lattis": the fake fails only that rename.
        const DataMover::Result r = trash.run(files, m_data, m_target);
        QVERIFY2(r.ok(), qPrintable(r.error));
        QVERIFY(r.copied);
        verifyMoved(m_data, m_target + u"/lattis"_s);
    }

    void aFailingVerifyRemovesTheCopy()
    {
        FakeFiles files;
        files.otherDrive = true;
        files.corrupt = true;
        Trashed trash;
        const DataMover::Result r = trash.run(files, m_data, m_target);
        QCOMPARE(r.reason, DataMover::Reason::VerifyFailed);
        QVERIFY(r.error.contains(u"settings.toml"_s));
        QVERIFY(trash.paths.isEmpty());
        verifyUntouched();
    }

    void aFailingLinkPutsTheDataDirBack_data()
    {
        QTest::addColumn<bool>("otherDrive");
        QTest::newRow("rename") << false;
        QTest::newRow("copy") << true;
    }
    void aFailingLinkPutsTheDataDirBack()
    {
        QFETCH(bool, otherDrive);
        FakeFiles files;
        files.otherDrive = otherDrive;
        files.failLink = true;
        Trashed trash;
        const DataMover::Result r = trash.run(files, m_data, m_target);
        QCOMPARE(r.reason, DataMover::Reason::SwitchFailed);
        QVERIFY(trash.paths.isEmpty());
        verifyUntouched();
    }

    void cancelRemovesThePartialCopy()
    {
        FakeFiles files;
        files.otherDrive = true;
        Trashed trash;
        std::atomic_bool cancel(false);
        const DataMover::Result r = trash.run(files, m_data, m_target, cancel, [&](const DataMover::Progress &p) {
            if (p.stage == DataMover::Stage::Copying && p.done > 1024 * 1024)
                cancel = true;
        });
        QVERIFY(r.cancelled());
        QVERIFY(trash.paths.isEmpty());
        verifyUntouched();
    }

    void cancelledBeforeItStarts()
    {
        FakeFiles files;
        files.otherDrive = true;
        Trashed trash;
        const DataMover::Result r = trash.run(files, m_data, m_target, std::atomic_bool(true));
        QVERIFY(r.cancelled());
        verifyUntouched();
    }

    void noRoomStopsBeforeCopying()
    {
        FakeFiles files;
        files.otherDrive = true;
        files.free = 3 * 1024 * 1024; // the data is 3 MB and a little; the check wants 10% more
        const DataMover::Check c = DataMover::check(files, m_data, m_target);
        QCOMPARE(c.reason, DataMover::Reason::NoRoom);
        QVERIFY(c.bytes > 3 * 1024 * 1024);
        QCOMPARE(c.needed, c.bytes + c.bytes / 10);
        QCOMPARE(c.free, qint64(3 * 1024 * 1024));
        Trashed trash;
        QCOMPARE(trash.run(files, m_data, m_target).reason, DataMover::Reason::NoRoom);
        verifyUntouched();

        // Enough for the data but not the extra tenth.
        files.free = c.bytes + 1;
        QCOMPARE(DataMover::check(files, m_data, m_target).reason, DataMover::Reason::NoRoom);
        files.free = c.needed;
        QVERIFY(DataMover::check(files, m_data, m_target).ok());
    }

    void aRenameNeedsNoRoom()
    {
        FakeFiles files;
        files.free = 1;
        const DataMover::Check c = DataMover::check(files, m_data, m_target);
        QVERIFY(c.ok());
        QVERIFY(c.sameDrive);
        QCOMPARE(c.needed, qint64(0));
    }

    void refusals()
    {
        FakeFiles files;
        QCOMPARE(DataMover::check(files, at(u"missing"_s), m_target).reason, DataMover::Reason::NoSource);
        QCOMPARE(DataMover::check(files, m_data, at(u"missing"_s)).reason, DataMover::Reason::NoTarget);
        QCOMPARE(DataMover::check(files, m_data, m_data + u"/empty"_s).reason, DataMover::Reason::Inside);
        QCOMPARE(DataMover::check(files, m_data, m_data).reason, DataMover::Reason::Inside);

        QVERIFY(QDir().mkpath(m_target + u"/lattis"_s));
        QCOMPARE(DataMover::check(files, m_data, m_target).reason, DataMover::Reason::Taken);
        writeFile(m_target + u"/lattis/library/library.toml"_s, "format = 1\n");
        // A library there is told apart, so a caller can offer to use it.
        QCOMPARE(DataMover::check(files, m_data, m_target).reason, DataMover::Reason::HoldsLibrary);
        Trashed trash;
        QCOMPARE(trash.run(files, m_data, m_target).reason, DataMover::Reason::HoldsLibrary);
        QVERIFY(!QFileInfo(m_data).isSymLink());
    }

    void aFolderThatCantBeWrittenIsRefused()
    {
        if (::geteuid() == 0)
            QSKIP("root can write anywhere");
        QCOMPARE(::chmod(QFile::encodeName(m_target).constData(), 0500), 0);
        FakeFiles files;
        const DataMover::Reason reason = DataMover::check(files, m_data, m_target).reason;
        QCOMPARE(::chmod(QFile::encodeName(m_target).constData(), 0700), 0);
        QCOMPARE(reason, DataMover::Reason::NotWritable);
    }

    void aTrashThatRefusesLeavesTheOldFolderAndSaysWhere()
    {
        FakeFiles files;
        files.otherDrive = true;
        Trashed trash;
        trash.refuse = true;
        const DataMover::Result r = trash.run(files, m_data, m_target);
        QVERIFY2(r.ok(), qPrintable(r.error));
        QVERIFY(r.leftAt.contains(u"/data.moving-"_s));
        QVERIFY(QFileInfo(r.leftAt + u"/settings.toml"_s).exists());
        verifyMoved(m_data, m_target + u"/lattis"_s);
    }

    void movingAgainReplacesTheLinkAndTrashesTheOldTarget_data()
    {
        QTest::addColumn<bool>("otherDrive");
        QTest::newRow("rename") << false;
        QTest::newRow("copy") << true;
    }
    void movingAgainReplacesTheLinkAndTrashesTheOldTarget()
    {
        QFETCH(bool, otherDrive);
        FakeFiles first;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        const QString second = at(u"second"_s + QString::number(m_n));
        QVERIFY(QDir().mkpath(second));

        FakeFiles files;
        files.otherDrive = otherDrive;
        trash.paths.clear();
        const DataMover::Result r = trash.run(files, m_data, second);
        QVERIFY2(r.ok(), qPrintable(r.error));
        verifyMoved(m_data, second + u"/lattis"_s);
        if (otherDrive) {
            QCOMPARE(trash.paths, QStringList{m_target + u"/lattis"_s});
            QVERIFY(!QFileInfo::exists(m_target + u"/lattis"_s));
        } else {
            QVERIFY(!QFileInfo::exists(m_target + u"/lattis"_s));
        }
        // Nothing left beside the link.
        QCOMPARE(QDir(QFileInfo(m_data).absolutePath()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"data"_s});
    }

    // The data dir is a real folder again, and nothing is left beside it.
    void verifyBack()
    {
        QVERIFY(!QFileInfo(m_data).isSymLink());
        QVERIFY(QFileInfo(m_data).isDir());
        QCOMPARE(readFile(m_data + u"/settings.toml"_s), QByteArray("[general]\nstart_fullscreen = true\n"));
        QCOMPARE(readFile(m_data + u"/credentials.toml"_s), QByteArray("[steamgriddb]\nkey = \"k\"\n"));
        QCOMPARE(QFileInfo(m_data + u"/art/a/hero.bin"_s).size(), qint64(3 * 1024 * 1024 + 17));
        QVERIFY(QFileInfo(m_data + u"/empty"_s).isDir());
        QVERIFY(QFileInfo(m_data + u"/run.sh"_s).isExecutable());
        QVERIFY(QFileInfo(m_data + u"/link"_s).isSymLink());
        QCOMPARE(QDir(at(QString::number(m_n) + u"/home"_s)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"data"_s});
    }

    void movingBackCopiesAndTrashesTheTarget_data()
    {
        QTest::addColumn<bool>("otherDrive");
        QTest::newRow("rename") << false;
        QTest::newRow("copy") << true;
    }
    void movingBackCopiesAndTrashesTheTarget()
    {
        QFETCH(bool, otherDrive);
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        trash.paths.clear();

        FakeFiles files;
        files.otherDrive = otherDrive;
        const DataMover::Check c = DataMover::checkBack(files, m_data);
        QVERIFY2(c.ok(), qPrintable(c.text));
        QCOMPARE(c.source, m_target + u"/lattis"_s);
        QCOMPARE(c.sameDrive, !otherDrive);
        QCOMPARE(c.needed > 0, otherDrive);

        QList<DataMover::Stage> stages;
        const DataMover::Result r = trash.back(files, m_data, std::atomic_bool(false),
                                               [&](const DataMover::Progress &p) { stages.append(p.stage); });
        QVERIFY2(r.ok(), qPrintable(r.error));
        QCOMPARE(r.copied, otherDrive);
        QVERIFY(r.leftAt.isEmpty());
        verifyBack();
        if (otherDrive) {
            QCOMPARE(trash.paths, QStringList{m_target + u"/lattis"_s});
            QVERIFY(stages.contains(DataMover::Stage::Verifying));
        } else {
            QVERIFY(trash.paths.isEmpty());
        }
        QVERIFY(!QFileInfo::exists(m_target + u"/lattis"_s));
        // The chosen folder itself stays.
        QVERIFY(QFileInfo(m_target).isDir());
    }

    void movingBackAfterMovingAgain()
    {
        FakeFiles files;
        files.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(files, m_data, m_target).ok());
        const QString second = at(u"second"_s + QString::number(m_n));
        QVERIFY(QDir().mkpath(second));
        QVERIFY(trash.run(files, m_data, second).ok());
        QVERIFY(trash.back(files, m_data).ok());
        verifyBack();
        QVERIFY(!QFileInfo::exists(second + u"/lattis"_s));
    }

    void movingBackRefusesAFolder()
    {
        FakeFiles files;
        QCOMPARE(DataMover::checkBack(files, m_data).reason, DataMover::Reason::NoSource);
        Trashed trash;
        QCOMPARE(trash.back(files, m_data).reason, DataMover::Reason::NoSource);
        QVERIFY(QFileInfo(m_data).isDir() && !QFileInfo(m_data).isSymLink());
    }

    void movingBackRefusesADanglingLink()
    {
        QDir(m_data).removeRecursively();
        QVERIFY(QFile::link(m_target + u"/gone"_s, m_data));
        FakeFiles files;
        QCOMPARE(DataMover::checkBack(files, m_data).reason, DataMover::Reason::NoSource);
        QVERIFY(QFileInfo(m_data).isSymLink());
    }

    void movingBackNeedsRoomOnTheDefaultDrive()
    {
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        FakeFiles files;
        files.otherDrive = true;
        files.free = 1024;
        QCOMPARE(DataMover::checkBack(files, m_data).reason, DataMover::Reason::NoRoom);
        QCOMPARE(trash.back(files, m_data).reason, DataMover::Reason::NoRoom);
        QVERIFY(QFileInfo(m_data).isSymLink());
        QVERIFY(QFileInfo::exists(m_target + u"/lattis/settings.toml"_s));
    }

    void aFailingVerifyWhenMovingBackKeepsTheLink()
    {
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        FakeFiles files;
        files.otherDrive = true;
        files.corrupt = true;
        const DataMover::Result r = trash.back(files, m_data);
        QCOMPARE(r.reason, DataMover::Reason::VerifyFailed);
        verifyMoved(m_data, m_target + u"/lattis"_s);
        QVERIFY(trash.paths.size() == 1); // only the first move's old folder
        QCOMPARE(QDir(at(QString::number(m_n) + u"/home"_s)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"data"_s});
    }

    void aFailingSwitchWhenMovingBackPutsTheLinkBack()
    {
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        trash.paths.clear();
        FakeFiles files;
        files.otherDrive = true;
        files.failPlace = true;
        const DataMover::Result r = trash.back(files, m_data);
        QCOMPARE(r.reason, DataMover::Reason::SwitchFailed);
        verifyMoved(m_data, m_target + u"/lattis"_s);
        QVERIFY(trash.paths.isEmpty());
        QCOMPARE(QDir(at(QString::number(m_n) + u"/home"_s)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"data"_s});
    }

    void cancellingMovingBackKeepsTheLink()
    {
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        trash.paths.clear();
        FakeFiles files;
        files.otherDrive = true;
        std::atomic_bool cancel(false);
        const DataMover::Result r = trash.back(files, m_data, cancel, [&](const DataMover::Progress &p) {
            if (p.stage == DataMover::Stage::Copying)
                cancel = true;
        });
        QVERIFY(r.cancelled());
        verifyMoved(m_data, m_target + u"/lattis"_s);
        QVERIFY(trash.paths.isEmpty());
        QCOMPARE(QDir(at(QString::number(m_n) + u"/home"_s)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{u"data"_s});
    }

    void aTrashThatRefusesWhenMovingBackSaysWhere()
    {
        FakeFiles first;
        first.otherDrive = true;
        Trashed trash;
        QVERIFY(trash.run(first, m_data, m_target).ok());
        trash.refuse = true;
        FakeFiles files;
        files.otherDrive = true;
        const DataMover::Result r = trash.back(files, m_data);
        QVERIFY2(r.ok(), qPrintable(r.error));
        QCOMPARE(r.leftAt, m_target + u"/lattis"_s);
        verifyBack();
        QVERIFY(QFileInfo::exists(m_target + u"/lattis/settings.toml"_s));
    }

    void movingAgainIntoTheFolderItIsInIsRefused()
    {
        FakeFiles files;
        Trashed trash;
        QVERIFY(trash.run(files, m_data, m_target).ok());
        const DataMover::Check c = DataMover::check(files, m_data, m_target);
        QCOMPARE(c.reason, DataMover::Reason::Taken);
        QVERIFY(c.text.contains(u"stored in"_s));
        QCOMPARE(trash.run(files, m_data, m_target).reason, DataMover::Reason::Taken);
        verifyMoved(m_data, m_target + u"/lattis"_s);
    }

    void rateNeedsASecondOfSamples()
    {
        DataMover::Rate rate;
        QCOMPARE(rate.perSecond(), qint64(-1));
        rate.add(0, 0);
        rate.add(500, 5'000'000);
        QCOMPARE(rate.perSecond(), qint64(-1));
        QCOMPARE(rate.secondsLeft(5'000'000, 100'000'000), qint64(-1));
        rate.add(1000, 10'000'000);
        QCOMPARE(rate.perSecond(), qint64(10'000'000));
        QCOMPARE(rate.secondsLeft(10'000'000, 100'000'000), qint64(9));
        QCOMPARE(rate.secondsLeft(100'000'000, 100'000'000), qint64(0));
        QCOMPARE(rate.secondsLeft(0, 0), qint64(-1));
    }

    void rateForgetsWhatIsOlderThanItsWindow()
    {
        DataMover::Rate rate;
        rate.add(0, 0);
        rate.add(1000, 100'000'000); // a fast start
        rate.add(10'000, 101'000'000);
        rate.add(11'000, 102'000'000);
        QCOMPARE(rate.perSecond(), qint64(1'000'000));
        rate.clear();
        QCOMPARE(rate.perSecond(), qint64(-1));
    }

    void noRoomIsShortByWhatIsMissing()
    {
        DataMover::Check c;
        c.reason = DataMover::Reason::NoRoom;
        c.needed = 1100;
        c.free = 640;
        QCOMPARE(c.shortBy(), qint64(460));
        c.free = -1;
        QCOMPARE(c.shortBy(), qint64(0));
        c.reason = DataMover::Reason::None;
        c.free = 10;
        QCOMPARE(c.shortBy(), qint64(0));
    }

    void measureCountsFilesAndBytes()
    {
        const DataMover::Size size = DataMover::measure(m_data);
        QVERIFY(size.error.isEmpty());
        QVERIFY(size.bytes > 3 * 1024 * 1024);
        // settings, credentials, a.toml, library.toml, hero.bin, run.sh and the link
        QCOMPARE(size.files, qint64(7));
    }
};
}

QTEST_GUILESS_MAIN(DataMoverTest)

#include "datamover_test.moc"
