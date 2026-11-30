#include "prefixmove.h"
#include "testfiles.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

#include <cerrno>

#include <unistd.h>

namespace fs = std::filesystem;

namespace {
enum class Step { None, Rename, Place, Folder, Link, Copy, Short, Space };

// A drive that answers as it's told to at one step.
class FakeFiles : public PrefixMove::Files
{
public:
    bool otherDrive = false;
    Step failing = Step::None;
    int error = ENOSPC;
    // Called after each copied piece.
    std::function<void()> onPiece;

    bool sameDrive(const fs::path &from, const fs::path &folder) const override
    {
        return !otherDrive && Files::sameDrive(from, folder);
    }
    qint64 freeSpace(const fs::path &folder) const override
    {
        return failing == Step::Space ? 1 : Files::freeSpace(folder);
    }
    std::error_code rename(const fs::path &from, const fs::path &to) override
    {
        const bool placing = from.native().find(".lattis-copy") != std::string::npos;
        if (failing == (placing ? Step::Place : Step::Rename))
            return fail();
        return Files::rename(from, to);
    }
    std::error_code makeFolder(const fs::path &folder) override
    {
        return failing == Step::Folder ? fail() : Files::makeFolder(folder);
    }
    std::error_code makeLink(const fs::path &target, const fs::path &at) override
    {
        return failing == Step::Link ? fail() : Files::makeLink(target, at);
    }
    std::error_code copyFile(const fs::path &from, const fs::path &to,
                             const std::function<bool(qint64)> &wrote) override
    {
        if (failing == Step::Copy)
            return fail();
        const std::error_code ec = Files::copyFile(from, to, [&](qint64 bytes) {
            const bool go = wrote(bytes);
            if (onPiece)
                onPiece();
            return go;
        });
        if (!ec && failing == Step::Short && fs::file_size(to) > 0)
            fs::resize_file(to, fs::file_size(to) - 1);
        return ec;
    }

private:
    std::error_code fail() const { return {error, std::generic_category()}; }
};

QString linkTarget(const QString &path)
{
    std::error_code ec;
    return QString::fromStdString(fs::read_symlink(path.toStdString(), ec).string());
}

// Every entry below a folder with what it is and holds, links not followed.
QStringList listing(const QString &folder)
{
    QStringList out;
    std::error_code ec;
    for (const auto &entry : fs::recursive_directory_iterator(folder.toStdString(), ec)) {
        const QString path = QString::fromStdString(entry.path().string()).mid(folder.size() + 1);
        if (entry.is_symlink())
            out.append(path + u" -> " + linkTarget(folder + u'/' + path));
        else if (entry.is_directory())
            out.append(path + u'/');
        else
            out.append(path + u' ' + QString::fromUtf8(readFile(folder + u'/' + path)));
    }
    out.sort();
    return out;
}

bool noTrash(const QString &, QString *error)
{
    *error = QStringLiteral("no trash");
    return false;
}
}

class PrefixMoveTest : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_files = {};
        m_trashed.clear();
        m_from = path(QStringLiteral("old"));
        m_to = path(QStringLiteral("new/parent/prefix"));
        writeFile(m_from + "/version", "9.0-200\n");
        writeFile(m_from + "/pfx/drive_c/users/steamuser/save.dat", "saved");
        writeFile(m_from + "/pfx/drive_c/windows/win.ini", "ini", true);
        QVERIFY(QDir().mkpath(m_from + "/pfx/drive_c/empty"));
        QVERIFY(QDir().mkpath(m_from + "/pfx/dosdevices"));
        writeFile(path(QStringLiteral("outside/keep")), "keep");
        QVERIFY(QFile::link(QStringLiteral("../drive_c"), m_from + "/pfx/dosdevices/c:"));
        QVERIFY(QFile::link(path(QStringLiteral("outside")), m_from + "/pfx/dosdevices/z:"));
        QVERIFY(QFile::link(QStringLiteral("nowhere"), m_from + "/pfx/dangling"));
        m_before = listing(m_from);
    }

    void renamesOnTheSameDrive()
    {
        PrefixMove::Move move(m_files, m_from, m_to);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::Yes);
        QCOMPARE(listing(m_to), m_before);
        QVERIFY(!QFileInfo::exists(m_from));
        QCOMPARE(move.removeSource(trash()), QString());
        QVERIFY(m_trashed.isEmpty());
    }

    void takesARenameBack()
    {
        QVERIFY(QDir().mkpath(m_to));
        PrefixMove::Move move(m_files, m_from, m_to);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::Yes);
        QCOMPARE(move.takeBack(), QString());
        QCOMPARE(listing(m_from), m_before);
        // The empty folder that was there is there again.
        QVERIFY(QFileInfo(m_to).isDir());
        QVERIFY(listing(m_to).isEmpty());
    }

    void aFailedRenameLeavesAll()
    {
        m_files.failing = Step::Rename;
        m_files.error = EACCES;
        PrefixMove::Move move(m_files, m_from, m_to);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::Failed);
        QVERIFY(error.startsWith(u"Couldn't move the folder"));
        unchanged();
    }

    // A subvolume or a bind mount looks like the same drive until the rename.
    void fallsBackToACopy()
    {
        m_files.failing = Step::Rename;
        m_files.error = EXDEV;
        PrefixMove::Move move(m_files, m_from, m_to);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::OtherDrive);
        QCOMPARE(error, QString());
        unchanged();
        copiesAndPlaces(move);
    }

    void copiesToAnotherDrive()
    {
        m_files.otherDrive = true;
        PrefixMove::Move move(m_files, m_from, m_to);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::OtherDrive);
        copiesAndPlaces(move);
        // Links are copied as links: nothing of what z: leads to came along.
        QCOMPARE(linkTarget(m_to + "/pfx/dosdevices/z:"), path(QStringLiteral("outside")));
        QCOMPARE(readFile(path(QStringLiteral("outside/keep"))), QByteArray("keep"));
        QVERIFY(QFileInfo(m_to + "/pfx/drive_c/windows/win.ini").isExecutable());
        QCOMPARE(move.removeSource(trash()), QString());
        QCOMPARE(m_trashed, QStringList{m_from});
        QCOMPARE(listing(m_to), m_before);
    }

    void keepsTheOldFolderTheTrashRefuses()
    {
        PrefixMove::Move move(m_files, m_from, m_to);
        copiesAndPlaces(move);
        QCOMPARE(move.removeSource(noTrash), m_from);
        QCOMPARE(listing(m_from), m_before);
        QCOMPARE(listing(m_to), m_before);
    }

    void takesACopyBack()
    {
        PrefixMove::Move move(m_files, m_from, m_to);
        copiesAndPlaces(move);
        QCOMPARE(move.takeBack(), QString());
        unchanged();
    }

    void copyOnlyNeverRenamesNorTrashes()
    {
        PrefixMove::Move move(m_files, m_from, m_to, true);
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::OtherDrive);
        copiesAndPlaces(move);
        QCOMPARE(move.removeSource(trash()), QString());
        QVERIFY(m_trashed.isEmpty());
        QCOMPARE(listing(m_from), m_before);
    }

    void aFailureAtAnyStageLeavesAll_data()
    {
        QTest::addColumn<Step>("step");
        QTest::addColumn<int>("number");
        QTest::addColumn<QString>("message");
        QTest::newRow("room") << Step::Space << ENOSPC << QStringLiteral("No space left on that drive.");
        QTest::newRow("folder") << Step::Folder << EACCES << QStringLiteral("Couldn't create");
        QTest::newRow("link") << Step::Link << EPERM << QStringLiteral("Couldn't copy");
        QTest::newRow("full") << Step::Copy << ENOSPC << QStringLiteral("No space left on that drive.");
        QTest::newRow("gone") << Step::Copy << ENODEV << QStringLiteral("The drive went away.");
        QTest::newRow("check") << Step::Short << 0
                               << QStringLiteral("The copy doesn't match the original: 3 files differ in size.");
    }

    void aFailureAtAnyStageLeavesAll()
    {
        QFETCH(Step, step);
        QFETCH(int, number);
        QFETCH(QString, message);
        m_files.otherDrive = true;
        m_files.failing = step;
        m_files.error = number;
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        QList<PrefixMove::Stage> stages;
        const PrefixMove::Move::Outcome outcome =
            move.copy(cancel, [&](const PrefixMove::Progress &p) { stages.append(p.stage); });
        QVERIFY(!outcome.cancelled);
        QVERIFY2(outcome.error.startsWith(message), qPrintable(outcome.error));
        unchanged();
    }

    void anUnreadableFileIsNamed()
    {
        if (::geteuid() == 0)
            QSKIP("root reads everything");
        const QString locked = m_from + "/pfx/drive_c/users/steamuser/save.dat";
        QVERIFY(QFile::setPermissions(locked, {}));
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        const PrefixMove::Move::Outcome outcome = move.copy(cancel, [](const PrefixMove::Progress &) {});
        QCOMPARE(outcome.error,
                 QStringLiteral("Couldn't read pfx/drive_c/users/steamuser/save.dat: permission denied."));
        QVERIFY(!QFileInfo::exists(path(QStringLiteral("new"))));
        QVERIFY(QFile::setPermissions(locked, QFile::ReadOwner | QFile::WriteOwner));
    }

    void aFailedPlaceRemovesTheCopy()
    {
        m_files.failing = Step::Place;
        m_files.error = EACCES;
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        QVERIFY(move.copy(cancel, [](const PrefixMove::Progress &) {}).ok());
        QVERIFY(move.place().startsWith(u"Couldn't put the copy in place"));
        unchanged();
    }

    void cancels_data()
    {
        QTest::addColumn<int>("stage");
        QTest::newRow("copying") << int(PrefixMove::Stage::Copying);
        QTest::newRow("checking") << int(PrefixMove::Stage::Checking);
    }

    void cancels()
    {
        QFETCH(int, stage);
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        bool removing = false;
        const PrefixMove::Move::Outcome outcome = move.copy(cancel, [&](const PrefixMove::Progress &p) {
            if (int(p.stage) == stage && p.done > 0)
                cancel = true;
            removing |= p.stage == PrefixMove::Stage::Removing;
        });
        QVERIFY(outcome.cancelled);
        QCOMPARE(outcome.error, QString());
        QVERIFY(removing);
        unchanged();
    }

    void aReadOnlyFolderIsCopiedAndRemovedAgain()
    {
        const QString folder = m_from + "/pfx/drive_c/windows";
        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        QVERIFY(move.copy(cancel, [](const PrefixMove::Progress &) {}).ok());
        move.discard();
        QVERIFY(!QFileInfo::exists(path(QStringLiteral("new"))));
        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    }

    void takesOnlyAFreeTarget()
    {
        writeFile(m_to + "/theirs", "x");
        PrefixMove::Move move(m_files, m_from, m_to);
        QCOMPARE(move.refusal(), m_to + QStringLiteral(" isn't empty."));
        QString error;
        QCOMPARE(move.rename(&error), PrefixMove::Move::Renamed::Failed);
        QCOMPARE(readFile(m_to + "/theirs"), QByteArray("x"));
        QCOMPARE(listing(m_from), m_before);
        PrefixMove::Move inside(m_files, m_from, m_from + "/pfx/again");
        QCOMPARE(inside.refusal(), QStringLiteral("A prefix can't be moved into itself."));
        PrefixMove::Move gone(m_files, path(QStringLiteral("none")), m_to);
        QVERIFY(gone.refusal().endsWith(u"isn't there."));
    }

    // A folder that filled up while the copy ran is left alone.
    void neverOverwritesATargetThatFilled()
    {
        PrefixMove::Move move(m_files, m_from, m_to);
        std::atomic_bool cancel = false;
        QVERIFY(move.copy(cancel, [](const PrefixMove::Progress &) {}).ok());
        writeFile(m_to + "/theirs", "x");
        QCOMPARE(move.place(), m_to + QStringLiteral(" isn't empty."));
        QCOMPARE(readFile(m_to + "/theirs"), QByteArray("x"));
        QCOMPARE(listing(m_from), m_before);
        QCOMPARE(QDir(QFileInfo(m_to).path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot),
                 QStringList{QStringLiteral("prefix")});
    }

    void movesWhatALinkLeadsTo_data()
    {
        QTest::addColumn<bool>("otherDrive");
        QTest::newRow("renamed") << false;
        QTest::newRow("copied") << true;
    }

    void movesWhatALinkLeadsTo()
    {
        QFETCH(bool, otherDrive);
        m_files.otherDrive = otherDrive;
        const QString link = path(QStringLiteral("link"));
        QVERIFY(QFile::link(m_from, link));
        PrefixMove::Move move(m_files, link, m_to);
        QString error;
        if (move.rename(&error) == PrefixMove::Move::Renamed::OtherDrive)
            copiesAndPlaces(move);
        QCOMPARE(move.removeSource([](const QString &folder, QString *) {
            return QDir(folder).removeRecursively();
        }), QString());
        QCOMPARE(listing(m_to), m_before);
        QVERIFY(!QFileInfo(link).isSymLink());
        QVERIFY(!QFileInfo::exists(m_from));
    }

    void measures()
    {
        const PrefixMove::Size size = PrefixMove::measure(m_from);
        QCOMPARE(size.error, QString());
        QCOMPARE(size.bytes, 8 + 5 + 3);
        QCOMPARE(size.files, 6);
    }

private:
    QString path(const QString &relative) const { return m_dir->filePath(relative); }
    Uninstall::Trash trash()
    {
        return [this](const QString &folder, QString *) {
            m_trashed.append(folder);
            return QDir(folder).removeRecursively();
        };
    }
    void copiesAndPlaces(PrefixMove::Move &move)
    {
        std::atomic_bool cancel = false;
        PrefixMove::Progress last;
        const PrefixMove::Move::Outcome outcome =
            move.copy(cancel, [&](const PrefixMove::Progress &p) { last = p; });
        QCOMPARE(outcome.error, QString());
        QVERIFY(!outcome.cancelled);
        QCOMPARE(last.stage, PrefixMove::Stage::Checking);
        QCOMPARE(last.done, last.total);
        QVERIFY(!QFileInfo::exists(m_to) || listing(m_to).isEmpty());
        QCOMPARE(move.place(), QString());
        QCOMPARE(listing(m_to), m_before);
    }
    // The old folder as it was, and nothing made beside the target.
    void unchanged() const
    {
        QCOMPARE(listing(m_from), m_before);
        QVERIFY(!QFileInfo::exists(path(QStringLiteral("new"))));
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    FakeFiles m_files;
    QStringList m_trashed;
    QStringList m_before;
    QString m_from;
    QString m_to;
};

QTEST_GUILESS_MAIN(PrefixMoveTest)

#include "prefixmove_test.moc"
