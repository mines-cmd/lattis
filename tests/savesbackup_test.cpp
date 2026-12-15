#include "savesbackup.h"
#include "backuparchive.h"
#include "savesbackupindex.h"
#include "savesmanifest.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <toml++/toml.hpp>

using namespace SavesBackup;

namespace {
void write(const QString &path, const QByteArray &content)
{
    QDir().mkpath(QFileInfo(path).path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(content);
}

QDateTime at(int seconds)
{
    return QDateTime(QDate(2026, 11, 3), QTime(12, 0, 0)).addSecs(seconds);
}
}

class SavesBackupTest : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    QString m_home;
    QString m_manifestDir;
    QString m_folder;
    QStringList m_trashed;

    Trash fakeTrash()
    {
        return [this](const QString &path, QString *) {
            m_trashed.append(path);
            return QFile::remove(path);
        };
    }

    Input input(const QString &title = QStringLiteral("Celeste"))
    {
        Input in;
        in.gameId = QStringLiteral("linux-celeste");
        in.title = title;
        in.env.home = m_home;
        in.env.xdgData = m_home + "/.local/share";
        in.env.xdgConfig = m_home + "/.config";
        in.env.user = "someone";
        SavesFinder::Query q;
        q.id = in.gameId;
        q.title = title;
        in.copies.append(q);
        in.manifestDir = m_manifestDir;
        in.options.folder = m_folder;
        in.appVersion = "1.2.3";
        in.now = at(0);
        in.trash = fakeTrash();
        return in;
    }

    void saveSlot(const QByteArray &content = "slot")
    {
        write(m_home + "/.local/share/Celeste/Saves/0.celeste", content);
    }

private slots:
    void init()
    {
        QVERIFY(m_dir.isValid());
        QDir(m_dir.path()).removeRecursively();
        m_home = m_dir.filePath("home");
        m_manifestDir = m_dir.filePath("manifest");
        m_folder = m_dir.filePath("backups");
        m_trashed.clear();
        QDir().mkpath(m_home);
        QDir().mkpath(m_manifestDir);
        SavesIndex index;
        SavesGame celeste;
        celeste.name = "Celeste";
        celeste.paths.append(SavesPath{"<xdgData>/Celeste/Saves", {}});
        index.games.append(celeste);
        QVERIFY(SavesIndexFile::save(m_manifestDir + "/index.bin", index));
    }

    void aGameOwnChoiceWinsOverItsPlatform()
    {
        QVERIFY(SavesBackup::autoBackupResolved(-1, true));
        QVERIFY(!SavesBackup::autoBackupResolved(-1, false));
        QVERIFY(SavesBackup::autoBackupResolved(1, false));
        QVERIFY(!SavesBackup::autoBackupResolved(0, true));
    }
    void writesTheSavesAndAManifest();
    void unchangedSavesMakeNoNewBackup();
    void keepsTheLastFewAndTrashesTheRest();
    void aGameOverTheSizeCapIsSkipped();
    void aSaveFolderThatIsALinkIsBackedUp();
    void aLinkInsideTheSaveFolderIsNotFollowed();
    void noMatchAndNoOwnPathsWritesNothing();
    void ownPathsBackUpWithoutAMatch();
    void aProtonGameWithNoMatchFallsBackToItsPrefix();
    void aFailureLeavesNoPartialFile();
    void anEmulatorBacksUpItsWholeSaveFolders();
    void twoGamesOfOneEmulatorShareOneBackup();

    void theIndexListsAKeyPerGameAndEmulator();
    void aStrangerKeyTakesItsTitleFromTheNewestManifest();
    void aMissingOrBrokenManifestFallsBackToTheFolderName();
    void aNothingFoundFolderIsListedQuietly();
    void aNamedArchiveIsCounted();
    void anEmptyOrMissingFolderListsNothing();
    void theIndexSortsYourKeysFirst();

    void aSessionEndMakesTheBackup();
    void anEpicGameSessionEndBacksUpEpicsSaveFolder();
    void aNativeEpicGameUsesTheManifestWithoutAPrefix();
    void aSessionShorterThanTheMinimumMakesNone();
    void waitsForTheGameAndItsManagersToClose();
    void aGameWithBackupOffMakesNone();
    void failuresAndTheCapShowAMessage();
};

void SavesBackupTest::writesTheSavesAndAManifest()
{
    saveSlot();
    const Result result = run(input());
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.files, 1);
    QCOMPARE(result.archive, m_folder + "/linux-celeste/2026-11-03-120000.tar.zst");
    QVERIFY(QFileInfo::exists(result.archive));
    QVERIFY(!QFileInfo::exists(result.archive + ".partial"));
    QVERIFY(!(QFile::permissions(result.archive) & (QFileDevice::ReadGroup | QFileDevice::ReadOther | QFileDevice::WriteGroup | QFileDevice::WriteOther)));
    QVERIFY(QFile::permissions(result.archive) & QFileDevice::ReadOwner);

    QString error;
    const std::optional<QByteArray> bytes = Archive::readFirst(result.archive, "manifest.toml", &error);
    QVERIFY2(bytes, qPrintable(error));
    const toml::table manifest = toml::parse(std::string_view(bytes->constData(), size_t(bytes->size())));
    QCOMPARE(QString::fromStdString(manifest["kind"].value_or(std::string())), QStringLiteral("game-saves"));
    QCOMPARE(manifest["format"].value_or(0), 1);
    QCOMPARE(QString::fromStdString(manifest["game"].value_or(std::string())), QStringLiteral("linux-celeste"));
    QCOMPARE(QString::fromStdString(manifest["matched"].value_or(std::string())), QStringLiteral("Celeste"));
    QCOMPARE(QString::fromStdString(manifest["app_version"].value_or(std::string())), QStringLiteral("1.2.3"));
    QCOMPARE(manifest["files"].value_or(0), 1);
    const toml::table *path = manifest["path"][0].as_table();
    QVERIFY(path);
    QCOMPARE(QString::fromStdString((*path)["from"].value_or(std::string())),
             QStringLiteral("~/.local/share/Celeste/Saves"));
    QCOMPARE(QString::fromStdString((*path)["type"].value_or(std::string())), QStringLiteral("folder"));

    QProcess tar;
    tar.start("tar", {"--zstd", "-tf", result.archive});
    if (!tar.waitForFinished() || tar.exitCode() != 0)
        QSKIP("tar can't list a zstd archive here");
    const QString listing = QString::fromUtf8(tar.readAllStandardOutput());
    QVERIFY2(listing.contains("files/0/0.celeste"), qPrintable(listing));
    QVERIFY(listing.contains("manifest.toml"));
}

void SavesBackupTest::unchangedSavesMakeNoNewBackup()
{
    saveSlot();
    QCOMPARE(run(input()).status, Status::Written);
    Input later = input();
    later.now = at(60);
    QCOMPARE(run(later).status, Status::Unchanged);
    QCOMPARE(backups(m_folder, "linux-celeste").size(), 1);

    saveSlot("a longer slot");
    later.now = at(120);
    QCOMPARE(run(later).status, Status::Written);
    QCOMPARE(backups(m_folder, "linux-celeste").size(), 2);

    write(m_home + "/.local/share/Celeste/Saves/1.celeste", "new");
    later.now = at(180);
    QCOMPARE(run(later).status, Status::Written);

    QFile touched(m_home + "/.local/share/Celeste/Saves/1.celeste");
    QVERIFY(touched.open(QIODevice::ReadWrite));
    QVERIFY(touched.setFileTime(QDateTime(QDate(2020, 1, 1), QTime(0, 0)), QFileDevice::FileModificationTime));
    touched.close();
    later.now = at(240);
    QCOMPARE(run(later).status, Status::Written); // same names and sizes, another modification time
}

void SavesBackupTest::keepsTheLastFewAndTrashesTheRest()
{
    for (int i = 0; i < 4; ++i) {
        saveSlot(QByteArray(10 + i, 'x'));
        Input in = input();
        in.now = at(i * 60);
        in.options.keep = 2;
        QCOMPARE(run(in).status, Status::Written);
    }
    const QStringList left = backups(m_folder, "linux-celeste");
    QCOMPARE(left.size(), 2);
    QVERIFY(left.first().endsWith("2026-11-03-120300.tar.zst"));
    QVERIFY(left.last().endsWith("2026-11-03-120200.tar.zst"));
    QCOMPARE(m_trashed.size(), 2); // the oldest, after the third backup and again after the fourth
}

void SavesBackupTest::aGameOverTheSizeCapIsSkipped()
{
    saveSlot(QByteArray(2048, 'x'));
    Input in = input();
    in.options.maxBytes = 1024;
    const Result result = run(in);
    QCOMPARE(result.status, Status::TooBig);
    QCOMPARE(result.bytes, 2048);
    QVERIFY(!QFileInfo::exists(m_folder));
}

void SavesBackupTest::aSaveFolderThatIsALinkIsBackedUp()
{
    // The save folder was moved to another drive and a link left in its place.
    write(m_home + "/moved/Saves/0.celeste", QByteArray(2048, 'x'));
    QDir().mkpath(m_home + "/.local/share/Celeste");
    QVERIFY(QFile::link(m_home + "/moved/Saves", m_home + "/.local/share/Celeste/Saves"));

    Input capped = input();
    capped.options.maxBytes = 1024;
    const Result tooBig = run(capped);
    QCOMPARE(tooBig.status, Status::TooBig);
    QCOMPARE(tooBig.bytes, 2048);

    const Result result = run(input());
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.bytes, 2048);
    QProcess tar;
    tar.start("tar", {"--zstd", "-tf", result.archive});
    if (!tar.waitForFinished() || tar.exitCode() != 0)
        QSKIP("tar can't list a zstd archive here");
    const QString listing = QString::fromUtf8(tar.readAllStandardOutput());
    QVERIFY2(listing.contains("files/0/0.celeste"), qPrintable(listing));
    tar.start("tar", {"--zstd", "-xOf", result.archive, "manifest.toml"});
    QVERIFY(tar.waitForFinished());
    QVERIFY(tar.readAllStandardOutput().contains("type = \"folder\""));
}

void SavesBackupTest::aLinkInsideTheSaveFolderIsNotFollowed()
{
    saveSlot();
    write(m_dir.filePath("secret/big.dat"), QByteArray(4096, 'x'));
    QVERIFY(QFile::link(m_dir.filePath("secret"), m_home + "/.local/share/Celeste/Saves/inside"));
    const Result result = run(input());
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.bytes, 4); // "slot": the link counts for nothing and its target isn't entered
    QProcess tar;
    tar.start("tar", {"--zstd", "-tf", result.archive});
    if (!tar.waitForFinished() || tar.exitCode() != 0)
        QSKIP("tar can't list a zstd archive here");
    QVERIFY(!QString::fromUtf8(tar.readAllStandardOutput()).contains("big.dat"));
}

void SavesBackupTest::noMatchAndNoOwnPathsWritesNothing()
{
    saveSlot();
    const Result lacking = run(input("A game the manifest lacks"));
    QCOMPARE(lacking.status, Status::Nothing);
    QVERIFY(backups(m_folder, lacking.gameId).isEmpty());
    QVERIFY(QFileInfo::exists(m_folder + u'/' + lacking.gameId + u'/' + kNothingFound));

    QCOMPARE(run(input()).status, Status::Written);
    QVERIFY(!QFileInfo::exists(m_folder + u"/linux-celeste/" + kNothingFound));
    QDir(m_home).removeRecursively();
    QDir().mkpath(m_home);
    Input in = input();
    in.now = at(60);
    QCOMPARE(run(in).status, Status::Nothing); // the matched path is gone
    QCOMPARE(backups(m_folder, "linux-celeste").size(), 1);
    QVERIFY(QFileInfo::exists(m_folder + u"/linux-celeste/" + kNothingFound));
}

void SavesBackupTest::ownPathsBackUpWithoutAMatch()
{
    write(m_home + "/games/mine/save.dat", "data");
    Input in = input("Not in the manifest");
    in.copies[0].savePaths = {"~/games/mine"};
    const Result result = run(in);
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.files, 1);
}

void SavesBackupTest::aProtonGameWithNoMatchFallsBackToItsPrefix()
{
    const QString prefix = m_dir.filePath("compatdata/77");
    write(prefix + "/tracked_files", "drive_c/windows/system32/kernel32.dll\n");
    write(prefix + "/pfx/drive_c/users/steamuser/Documents/Game/save.dat", "progress");
    write(prefix + "/pfx/drive_c/windows/system32/kernel32.dll", "proton's");
    write(prefix + "/pfx/user.reg", "reg");

    Input in = input("Not in the manifest");
    in.protonPrefix = prefix;
    const Result result = run(in);
    QCOMPARE(result.status, Status::Written);
    QVERIFY(result.files >= 2);

    QString error;
    const std::optional<QByteArray> bytes = Archive::readFirst(result.archive, "manifest.toml", &error);
    QVERIFY(bytes);
    QVERIFY(bytes->contains("prefix = true"));
    QVERIFY(bytes->contains("compatdata/77"));
    QVERIFY(bytes->contains("in_prefix = "));

    QProcess tar;
    tar.start("tar", {"--zstd", "-tf", result.archive});
    if (tar.waitForFinished() && tar.exitCode() == 0) {
        const QString listing = QString::fromUtf8(tar.readAllStandardOutput());
        QVERIFY(listing.contains("Game/save.dat"));
        QVERIFY(!listing.contains("kernel32.dll"));
    }

    // A prefix Proton didn't list files for isn't backed up whole.
    in.protonPrefix = m_dir.filePath("compatdata/78");
    QCOMPARE(run(in).status, Status::Nothing);
}

void SavesBackupTest::aFailureLeavesNoPartialFile()
{
    saveSlot();
    write(m_folder + "/linux-celeste", "a file where the folder should go");
    const Result result = run(input());
    QCOMPARE(result.status, Status::Failed);
    QVERIFY(!result.error.isEmpty());
    QVERIFY(backups(m_folder, "linux-celeste").isEmpty());
}

namespace {
// An archive holding only a manifest (empty `manifest`: an archive with no manifest in it).
void makeArchive(const QString &path, const QByteArray &manifest)
{
    QDir().mkpath(QFileInfo(path).path());
    Archive::Writer writer;
    QVERIFY(writer.open(path));
    QVERIFY(writer.addData(manifest.isEmpty() ? QStringLiteral("other.txt") : QStringLiteral("manifest.toml"),
                           manifest.isEmpty() ? QByteArray("x") : manifest));
    QVERIFY(writer.finish());
}

const SavesBackupIndex::Key *keyOf(const SavesBackupIndex::Listing &listing, const QString &name)
{
    for (const SavesBackupIndex::Key &key : listing.keys) {
        if (key.key == name)
            return &key;
    }
    return nullptr;
}
}

void SavesBackupTest::theIndexListsAKeyPerGameAndEmulator()
{
    makeArchive(m_folder + "/linux-celeste/2026-11-01-100000.tar.zst", "title = \"Celeste\"\n");
    makeArchive(m_folder + "/linux-celeste/2026-11-03-120000.tar.zst", "title = \"Celeste\"\n");
    makeArchive(m_folder + "/emulator-ryujinx/2026-11-02-090000.tar.zst", "title = \"Ryujinx\"\n");
    QHash<QString, SavesBackupIndex::Owner> owners;
    owners.insert("linux-celeste", {"Celeste", false, "linux-celeste", 0, {}});
    owners.insert("emulator-ryujinx", {"Ryujinx", true, {}, 3, "Nintendo Switch"});

    const SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder, owners);
    QVERIFY(listing.exists);
    QCOMPARE(listing.keys.size(), 2);
    QCOMPARE(listing.archives, 3);
    QVERIFY(listing.bytes > 0);
    QCOMPARE(listing.backedUp(), (QSet<QString>{"linux-celeste", "emulator-ryujinx"}));

    const SavesBackupIndex::Key *game = keyOf(listing, "linux-celeste");
    QVERIFY(game);
    QCOMPARE(game->kind, SavesBackupIndex::Key::Kind::Game);
    QCOMPARE(game->title, QString("Celeste"));
    QCOMPARE(game->gameId, QString("linux-celeste"));
    QCOMPARE(game->archives.size(), 2);
    QCOMPARE(game->archives.first().path, m_folder + "/linux-celeste/2026-11-03-120000.tar.zst"); // newest first
    QCOMPARE(game->archives.first().when, QDateTime(QDate(2026, 11, 3), QTime(12, 0, 0)));
    QCOMPARE(game->newest, game->archives.first().when);
    QCOMPARE(game->bytes, game->archives.at(0).size + game->archives.at(1).size);

    const SavesBackupIndex::Key *emulator = keyOf(listing, "emulator-ryujinx");
    QVERIFY(emulator);
    QCOMPARE(emulator->kind, SavesBackupIndex::Key::Kind::Emulator);
    QCOMPARE(emulator->title, QString("Ryujinx"));
    QCOMPARE(emulator->games, 3);
    QCOMPARE(emulator->platform, QString("Nintendo Switch"));
}

void SavesBackupTest::aStrangerKeyTakesItsTitleFromTheNewestManifest()
{
    makeArchive(m_folder + "/gone-game/2026-11-01-100000.tar.zst", "title = \"Old name\"\n");
    makeArchive(m_folder + "/gone-game/2026-11-03-120000.tar.zst", "title = \"Gone Game\"\n");
    QStringList opened;
    const SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder, {}, [&opened](const QString &archive) {
        opened.append(archive);
        return SavesBackup::archiveTitle(archive);
    });
    const SavesBackupIndex::Key *key = keyOf(listing, "gone-game");
    QVERIFY(key);
    QCOMPARE(key->kind, SavesBackupIndex::Key::Kind::Stranger);
    QCOMPARE(key->title, QString("Gone Game"));
    QVERIFY(!key->untitled);
    QCOMPARE(opened, QStringList{m_folder + "/gone-game/2026-11-03-120000.tar.zst"}); // only the newest is opened

    // Without a way to read titles, nothing is opened: the folder's name stands in.
    const SavesBackupIndex::Listing plain = SavesBackupIndex::read(m_folder);
    QCOMPARE(keyOf(plain, "gone-game")->title, QString("gone-game"));
}

void SavesBackupTest::aMissingOrBrokenManifestFallsBackToTheFolderName()
{
    makeArchive(m_folder + "/no-manifest/2026-11-03-120000.tar.zst", {});
    makeArchive(m_folder + "/bad-toml/2026-11-03-120000.tar.zst", "title = \n[[");
    makeArchive(m_folder + "/no-title/2026-11-03-120000.tar.zst", "game = \"no-title\"\n");
    write(m_folder + "/not-an-archive/2026-11-03-120000.tar.zst", "garbage");
    const SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder, {}, &SavesBackup::archiveTitle);
    for (const QString &name : {"no-manifest", "bad-toml", "no-title", "not-an-archive"}) {
        const SavesBackupIndex::Key *key = keyOf(listing, name);
        QVERIFY2(key, qPrintable(name));
        QCOMPARE(key->title, name);
        QVERIFY(key->untitled);
        QCOMPARE(key->archives.size(), 1);
    }
}

void SavesBackupTest::aNothingFoundFolderIsListedQuietly()
{
    write(m_folder + "/checked-game/" + kNothingFound, {});
    makeArchive(m_folder + "/linux-celeste/2026-11-03-120000.tar.zst", "title = \"Celeste\"\n");
    QDir().mkpath(m_folder + "/empty-folder"); // neither an archive nor the marker: not a key
    QHash<QString, SavesBackupIndex::Owner> owners;
    owners.insert("checked-game", {"Checked", false, "checked-game", 0, {}});
    const SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder, owners);
    QCOMPARE(listing.keys.size(), 2);
    const SavesBackupIndex::Key *key = keyOf(listing, "checked-game");
    QVERIFY(key);
    QVERIFY(key->nothingFound);
    QVERIFY(key->archives.isEmpty());
    QCOMPARE(key->bytes, qint64(0));
    QVERIFY(key->checked.isValid());
    QCOMPARE(key->title, QString("Checked"));
    QVERIFY(!keyOf(listing, "empty-folder"));
    QCOMPARE(listing.nothingFound(), QSet<QString>{"checked-game"});
    QCOMPARE(listing.backedUp(), QSet<QString>{"linux-celeste"}); // the marker isn't a backup
    QCOMPARE(listing.archives, 1);

    // The marker of a key that has since been backed up is no key's state: the archive wins.
    write(m_folder + "/linux-celeste/" + kNothingFound, {});
    QVERIFY(!keyOf(SavesBackupIndex::read(m_folder), "linux-celeste")->nothingFound);
}

void SavesBackupTest::aNamedArchiveIsCounted()
{
    const QString a = m_folder + "/linux-celeste/2026-11-01-100000.tar.zst";
    makeArchive(a, "title = \"Celeste\"\n");
    makeArchive(m_folder + "/linux-celeste/2026-11-03-120000.tar.zst", "title = \"Celeste\"\n");
    QVERIFY(setBackupName(a, "Before the boss").isEmpty());
    const SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder);
    const SavesBackupIndex::Key *key = keyOf(listing, "linux-celeste");
    QVERIFY(key);
    QCOMPARE(key->named, 1);
    QCOMPARE(listing.named, 1);
    QCOMPARE(key->archives.at(0).name, QString());
    QCOMPARE(key->archives.at(1).name, QString("Before the boss"));
    QCOMPARE(listing.archives, 2); // the .name file isn't an archive
}

void SavesBackupTest::anEmptyOrMissingFolderListsNothing()
{
    QDir().mkpath(m_folder);
    SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder);
    QVERIFY(listing.exists);
    QVERIFY(listing.keys.isEmpty());
    QCOMPARE(listing.archives, 0);
    QVERIFY(!listing.last.isValid());

    listing = SavesBackupIndex::read(m_dir.filePath("no/such/folder"));
    QVERIFY(!listing.exists);
    QVERIFY(listing.keys.isEmpty());
    QVERIFY(!SavesBackupIndex::read(QString()).exists);
}

void SavesBackupTest::theIndexSortsYourKeysFirst()
{
    makeArchive(m_folder + "/a-game/2026-11-01-100000.tar.zst", "title = \"A\"\n");
    makeArchive(m_folder + "/b-game/2026-11-03-100000.tar.zst", "title = \"B\"\n");
    makeArchive(m_folder + "/b-game/2026-11-03-110000.tar.zst", "title = \"B\"\n");
    makeArchive(m_folder + "/stranger/2026-11-04-100000.tar.zst", "title = \"Zed\"\n");
    write(m_folder + "/c-game/" + kNothingFound, {});
    QHash<QString, SavesBackupIndex::Owner> owners;
    for (const QString &id : {"a-game", "b-game", "c-game"})
        owners.insert(id, {id.left(1).toUpper(), false, id, 0, {}});
    SavesBackupIndex::Listing listing = SavesBackupIndex::read(m_folder, owners, &SavesBackup::archiveTitle);
    const auto order = [&](SavesBackupIndex::Order by) {
        QList<SavesBackupIndex::Key> keys = listing.keys;
        SavesBackupIndex::sortKeys(keys, by);
        QStringList names;
        for (const SavesBackupIndex::Key &key : keys)
            names.append(key.key);
        return names;
    };
    QCOMPARE(order(SavesBackupIndex::Order::Size), (QStringList{"b-game", "a-game", "c-game", "stranger"}));
    QCOMPARE(order(SavesBackupIndex::Order::Title), (QStringList{"a-game", "b-game", "c-game", "stranger"}));
    QCOMPARE(order(SavesBackupIndex::Order::Last), (QStringList{"b-game", "a-game", "c-game", "stranger"}));
    QCOMPARE(SavesBackupIndex::orderFrom("last"), SavesBackupIndex::Order::Last);
    QCOMPARE(SavesBackupIndex::orderFrom("whatever"), SavesBackupIndex::Order::Size);
}

void SavesBackupTest::anEmulatorBacksUpItsWholeSaveFolders()
{
    const QString saves = m_home + "/.local/share/ryujinx/saves";
    write(saves + "/0001/data.sav", "one");
    write(saves + "/0002/data.sav", "two");
    write(m_home + "/Roms/Pikmin 4.sav", "beside");
    const auto emulator = [&] {
        Input in = input(QStringLiteral("Ryujinx"));
        in.copies.clear();
        in.emulatorId = QStringLiteral("ryujinx");
        in.gameId = backupKey(in);
        in.emulatorPaths = {saves, m_home + "/Roms/Pikmin 4.sav"};
        return in;
    };
    QCOMPARE(backupKey(emulator()), QStringLiteral("emulator-ryujinx"));

    const Result result = run(emulator());
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.gameId, QStringLiteral("emulator-ryujinx"));
    QCOMPARE(result.files, 3);
    QCOMPARE(backups(m_folder, "emulator-ryujinx").size(), 1);

    QString error;
    const std::optional<QByteArray> bytes =
        Archive::readFirst(result.archive, QStringLiteral("manifest.toml"), &error);
    QVERIFY2(bytes, qPrintable(error));
    const toml::table manifest = toml::parse(std::string_view(bytes->constData(), size_t(bytes->size())));
    QCOMPARE(QString::fromStdString(manifest["kind"].value_or(std::string())), kKind);
    QCOMPARE(QString::fromStdString(manifest["game"].value_or(std::string())), QStringLiteral("emulator-ryujinx"));
    QCOMPARE(QString::fromStdString(manifest["emulator"].value_or(std::string())), QStringLiteral("ryujinx"));
    QCOMPARE(manifest["path"].as_array()->size(), size_t(2));

    Input later = emulator();
    later.now = at(60);
    QCOMPARE(run(later).status, Status::Unchanged);
    write(saves + "/0003/data.sav", "three");
    later.now = at(120);
    QCOMPARE(run(later).status, Status::Written);

    Input none = emulator();
    none.emulatorPaths = {m_home + "/gone"};
    QCOMPARE(run(none).status, Status::Nothing);
}

void SavesBackupTest::twoGamesOfOneEmulatorShareOneBackup()
{
    const QString saves = m_home + "/.local/share/ryujinx/saves";
    write(saves + "/0001/data.sav", "one");
    int gathered = 0;
    Service service(
        [&](const QString &) -> std::optional<Input> {
            ++gathered;
            Input in = input(QStringLiteral("Ryujinx"));
            in.copies.clear();
            in.emulatorId = QStringLiteral("ryujinx");
            in.gameId = backupKey(in);
            in.emulatorPaths = {saves};
            return in;
        },
        {}, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);

    service.started("switch-pikmin-4");
    service.started("switch-zelda");
    service.ended("switch-pikmin-4");
    service.ended("switch-zelda");
    QVERIFY(finished.wait(10000));
    QTest::qWait(100);
    QCOMPARE(gathered, 2);
    QCOMPARE(finished.size(), 1);
    QCOMPARE(backups(m_folder, "emulator-ryujinx").size(), 1);
}

void SavesBackupTest::aSessionEndMakesTheBackup()
{
    saveSlot();
    QStringList asked;
    Service service(
        [&](const QString &id) -> std::optional<Input> {
            asked.append(id);
            return input();
        },
        {}, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);
    QSignalSpy message(&service, &Service::message);

    service.started("linux-celeste");
    QVERIFY(asked.isEmpty()); // nothing is made before or while the game runs
    service.ended("linux-celeste");
    QVERIFY(finished.wait(10000));
    QCOMPARE(asked, QStringList{"linux-celeste"});
    const Result result = finished.first().first().value<Result>();
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(backups(m_folder, "linux-celeste").size(), 1);
    QCOMPARE(message.size(), 1);
    QVERIFY(message.first().first().toString().contains("Celeste"));
    const QVariantMap written = message.first().at(2).toMap();
    QCOMPARE(written.value("kind").toString(), QStringLiteral("openPath"));
    QCOMPARE(written.value("path").toString(), QFileInfo(result.archive).absolutePath());

    service.ended("linux-celeste"); // a second end without a start makes nothing
    QTest::qWait(50);
    QCOMPARE(finished.size(), 1);
}

void SavesBackupTest::anEpicGameSessionEndBacksUpEpicsSaveFolder()
{
    const QString root = m_dir.filePath("heroic");
    const QString prefix = m_dir.filePath("prefix");
    write(root + "/GamesConfig/EpicApp.json",
          QByteArray(R"({"EpicApp": {"winePrefix": ")") + prefix.toUtf8()
              + R"(", "autoSyncSaves": true, "wineVersion": {"type": "proton"}}})");
    write(root + "/legendaryConfig/legendary/metadata/EpicApp.json",
          R"({"metadata": {"customAttributes": {"CloudSaveFolder": {"value": "{AppData}/../LocalLow/Studio/Game/"}}}})");
    write(prefix + "/drive_c/users/steamuser/AppData/LocalLow/Studio/Game/slot.sav", "epic");
    // The title also finds a manifest game, whose file must stay out of an Epic folder's backup.
    saveSlot();

    Input in = input();
    in.gameId = in.copies[0].id = QStringLiteral("epic-celeste");
    in.copies[0].heroicRoot = root;
    in.copies[0].heroicApp = QStringLiteral("EpicApp");
    Service service([&](const QString &) -> std::optional<Input> { return in; }, {}, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);

    service.started("epic-celeste");
    service.ended("epic-celeste");
    QVERIFY(finished.wait(10000));
    const Result result = finished.first().first().value<Result>();
    QCOMPARE(result.status, Status::Written);
    QCOMPARE(result.files, 1);
    QCOMPARE(backups(m_folder, "epic-celeste").size(), 1);

    const SavesIndex none;
    const SavesFinder::Found found = SavesFinder::find(SavesFinder::Matcher(none), in.copies, in.env);
    QCOMPARE(found.match, SavesFinder::Match::Epic);
    QVERIFY(found.cloudSync);
}

void SavesBackupTest::aNativeEpicGameUsesTheManifestWithoutAPrefix()
{
    const QString root = m_dir.filePath("heroic");
    write(root + "/GamesConfig/NativeApp.json", R"({"NativeApp": {"winePrefix": "/nowhere"}})");
    write(root + "/legendaryConfig/legendary/installed.json", R"({"NativeApp": {"platform": "Linux"}})");
    write(root + "/legendaryConfig/legendary/metadata/NativeApp.json",
          R"({"metadata": {"customAttributes": {"CloudSaveFolder": {"value": "{AppData}/Studio"}}}})");
    saveSlot();

    Input in = input();
    in.copies[0].heroicRoot = root;
    in.copies[0].heroicApp = QStringLiteral("NativeApp");
    SavesIndex index = *SavesManifest::loadIndex(m_manifestDir);
    const SavesFinder::Found found = SavesFinder::find(SavesFinder::Matcher(index), in.copies, in.env);
    QCOMPARE(found.match, SavesFinder::Match::Title);
    QCOMPARE(found.paths, QStringList{m_home + "/.local/share/Celeste/Saves"});
    QVERIFY(!found.cloudSync);
}

void SavesBackupTest::aSessionShorterThanTheMinimumMakesNone()
{
    saveSlot();
    int asked = 0;
    Service service(
        [&](const QString &) -> std::optional<Input> {
            ++asked;
            return input();
        },
        {}, [] { return 3600; });
    QSignalSpy finished(&service, &Service::finished);
    service.started("linux-celeste");
    service.ended("linux-celeste");
    QTest::qWait(100);
    QCOMPARE(asked, 0);
    QVERIFY(finished.isEmpty());
    QVERIFY(!QFileInfo::exists(m_folder));
}

void SavesBackupTest::waitsForTheGameAndItsManagersToClose()
{
    saveSlot();
    bool managerOpen = true;
    Service service(
        [&](const QString &id) -> std::optional<Input> {
            return id == "linux-celeste" ? std::optional<Input>(input()) : std::nullopt;
        },
        [&](const QString &) { return managerOpen; }, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);

    service.started("linux-celeste");
    service.started("manager:vortex");
    service.ended("linux-celeste");
    QTest::qWait(100);
    QVERIFY(finished.isEmpty());

    managerOpen = false;
    service.ended("manager:vortex"); // the manager closing is what lets the game's backup go
    QVERIFY(finished.wait(10000));
    QCOMPARE(finished.size(), 1);
    QCOMPARE(finished.first().first().value<Result>().gameId, QStringLiteral("linux-celeste"));
}

void SavesBackupTest::aGameWithBackupOffMakesNone()
{
    saveSlot();
    Service service([](const QString &) -> std::optional<Input> { return std::nullopt; }, {}, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);
    service.started("linux-celeste");
    service.ended("linux-celeste");
    QTest::qWait(100);
    QVERIFY(finished.isEmpty());
    QVERIFY(!service.running());
}

void SavesBackupTest::failuresAndTheCapShowAMessage()
{
    saveSlot(QByteArray(2048, 'x'));
    Input in = input();
    Service service([&](const QString &) -> std::optional<Input> { return in; }, {}, [] { return 0; });
    QSignalSpy finished(&service, &Service::finished);
    QSignalSpy message(&service, &Service::message);

    in.options.maxBytes = 1024;
    service.started("linux-celeste");
    service.ended("linux-celeste");
    QVERIFY(finished.wait(10000));
    QCOMPARE(message.size(), 1);
    QVERIFY(message.first().first().toString().contains("Celeste"));
    QCOMPARE(message.first().at(2).toMap().value("kind").toString(), QStringLiteral("settings"));

    in.options.maxBytes = qint64(1) << 30;
    write(m_folder + "/linux-celeste", "in the way");
    service.started("linux-celeste");
    service.ended("linux-celeste");
    QVERIFY(finished.wait(10000));
    QCOMPARE(message.size(), 2);
    QVERIFY(message.last().first().toString().contains("Celeste"));
}

QTEST_MAIN(SavesBackupTest)
#include "savesbackup_test.moc"
