#include "problemsread.h"
#include "librarytestbase.h"

namespace {
// A folder made read-only for as long as it lives. locked() is false where that does nothing (root).
class ReadOnlyFolder
{
public:
    explicit ReadOnlyFolder(const QString &path) : m_path(path)
    {
        QDir().mkpath(path);
        QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::ExeOwner);
    }
    ~ReadOnlyFolder() { open(); }
    void open() { QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner); }
    bool locked() const { return !QFileInfo(m_path).isWritable(); }

private:
    QString m_path;
};

// A file nobody may read for as long as it lives.
class UnreadableFile
{
public:
    explicit UnreadableFile(const QString &path) : m_path(path) { QFile::setPermissions(path, QFileDevice::Permissions{}); }
    ~UnreadableFile() { QFile::setPermissions(m_path, QFileDevice::ReadOwner | QFileDevice::WriteOwner); }
    bool locked() const { return !QFile(m_path).open(QIODevice::ReadOnly); }

private:
    QString m_path;
};

QStringList tagNames(const Library &library)
{
    QStringList out;
    for (const TagDef &t : library.store().snapshot().content.tags)
        out.append(t.name);
    return out;
}

QString platformName(const Library &library, const QString &id)
{
    for (const Platform &p : library.store().snapshot().content.platforms) {
        if (p.id == id)
            return p.name;
    }
    return {};
}

bool isFavorite(const Library &library, const QString &id)
{
    return library.gameAt(library.rowOfGame(id)).value("favorite").toBool();
}
}

// The library tests on writes that fail: what the user is told, and that nothing on disk or in the list changed.
class LibraryWritesTest : public LibraryTestBase
{
    Q_OBJECT

private slots:
    void gameValueInAReadOnlyFolder();
    void emptiedGameFileThatCantGo();
    void gameFileThatCantBeRead();
    void platformsFileThatCantBeWrittenOrRead();
    void tagsFileThatCantBeWrittenOrRead();
    void newGameFileThatCantBeWritten();
    void romIndexThatCantBeWritten();
    void brokenRomIndexAddsNothing();
    void modManagerThatCantBeWritten();
    void failedWritesGoToProblems();
    void whatTheFilesSayGoesToProblems();
    void onlyFilesThatCantBeReadLightTheDot();

private:
    QString games() const { return m_data + QStringLiteral("/library/games"); }
};

#define REQUIRE_LOCKED(lock)                                                                                           \
    if (!(lock).locked())                                                                                              \
        QSKIP("permissions don't stop this user (root)");

void LibraryWritesTest::gameValueInAReadOnlyFolder()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-metroid-dread");
    const QByteArray before = readFile(gamePath(id));
    QVERIFY(!isFavorite(*library, id));
    ReadOnlyFolder lock(games());
    REQUIRE_LOCKED(lock);

    const QString error = library->setGameValue(id, QStringLiteral("favorite"), true);
    lock.open();
    QVERIFY2(error.startsWith(QStringLiteral("Could not save library/games/%1.toml: ").arg(id)), qPrintable(error));
    QCOMPARE(readFile(gamePath(id)), before);
    QVERIFY(!isFavorite(*library, id));
    QCOMPARE(QDir(games()).entryList({QStringLiteral("*.toml.*")}, QDir::Files | QDir::Hidden), QStringList());
}

void LibraryWritesTest::emptiedGameFileThatCantGo()
{
    auto library = openLibrary();
    // Celeste is only in the Steam index; a favorite gives it a file that holds only that.
    const QString id = QStringLiteral("steam-504230");
    QCOMPARE(library->setGameValue(id, QStringLiteral("favorite"), true), QString());
    QCOMPARE(readFile(gamePath(id)), QByteArray("favorite = true\n"));
    ReadOnlyFolder lock(games());
    REQUIRE_LOCKED(lock);

    const QString error = library->setGameValue(id, QStringLiteral("favorite"), false);
    lock.open();
    QCOMPARE(error, QStringLiteral("Could not remove library/games/%1.toml").arg(id));
    QCOMPARE(readFile(gamePath(id)), QByteArray("favorite = true\n"));
    QVERIFY(isFavorite(*library, id));
    QCOMPARE(library->gameAt(library->rowOfGame(id)).value("title").toString(), QStringLiteral("Celeste"));

    // Once it can, the undone change takes the file with it.
    QCOMPARE(library->setGameValue(id, QStringLiteral("favorite"), false), QString());
    QVERIFY(!QFileInfo::exists(gamePath(id)));
    QVERIFY(!isFavorite(*library, id));
}

void LibraryWritesTest::gameFileThatCantBeRead()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-metroid-dread");
    const QByteArray before = readFile(gamePath(id));
    QString error;
    {
        UnreadableFile lock(gamePath(id));
        REQUIRE_LOCKED(lock);
        error = library->setGameValue(id, QStringLiteral("favorite"), true);
    }
    QVERIFY2(error.startsWith(QStringLiteral("Could not read library/games/%1.toml: ").arg(id)), qPrintable(error));
    QCOMPARE(readFile(gamePath(id)), before);
    QVERIFY(!isFavorite(*library, id));
}

void LibraryWritesTest::platformsFileThatCantBeWrittenOrRead()
{
    auto library = openLibrary();
    const QString path = m_data + QStringLiteral("/library/platforms.toml");
    const QByteArray before = readFile(path);
    const QString name = platformName(*library, QStringLiteral("switch"));
    QVERIFY(!name.isEmpty());

    QString error;
    {
        ReadOnlyFolder lock(m_data + QStringLiteral("/library"));
        REQUIRE_LOCKED(lock);
        error = library->setPlatformValue(QStringLiteral("switch"), QStringLiteral("name"), QStringLiteral("Switch!"));
    }
    QVERIFY2(error.startsWith(QStringLiteral("Could not save library/platforms.toml: ")), qPrintable(error));
    QCOMPARE(readFile(path), before);
    QCOMPARE(platformName(*library, QStringLiteral("switch")), name);

    {
        UnreadableFile lock(path);
        error = library->setPlatformValue(QStringLiteral("switch"), QStringLiteral("name"), QStringLiteral("Switch!"));
    }
    QVERIFY2(error.startsWith(QStringLiteral("Could not read library/platforms.toml: ")), qPrintable(error));
    QCOMPARE(readFile(path), before);
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QCOMPARE(platformName(*library, QStringLiteral("switch")), name);
}

void LibraryWritesTest::tagsFileThatCantBeWrittenOrRead()
{
    auto library = openLibrary();
    const QString path = m_data + QStringLiteral("/library/tags.toml");
    const QByteArray before = readFile(path);
    const QStringList tags = tagNames(*library);
    QVERIFY(!tags.isEmpty());

    QString error;
    {
        ReadOnlyFolder lock(m_data + QStringLiteral("/library"));
        REQUIRE_LOCKED(lock);
        error = library->addTag(QStringLiteral("Couch co-op"), 1);
    }
    QVERIFY2(error.startsWith(QStringLiteral("Could not save library/tags.toml: ")), qPrintable(error));
    QCOMPARE(readFile(path), before);
    QCOMPARE(tagNames(*library), tags);

    {
        UnreadableFile lock(path);
        error = library->addTag(QStringLiteral("Couch co-op"), 1);
    }
    QVERIFY2(error.startsWith(QStringLiteral("Could not read library/tags.toml: ")), qPrintable(error));
    QCOMPARE(readFile(path), before);
    QCOMPARE(tagNames(*library), tags);
}

void LibraryWritesTest::newGameFileThatCantBeWritten()
{
    const QString rom = m_installs.home + QStringLiteral("/Downloads/SUPER MARIO ODYSSEY.nsp");
    writeFile(rom, {});
    auto library = openLibrary();
    const int rows = library->rowCount();
    const QStringList before = QDir(games()).entryList(QDir::Files | QDir::Hidden);

    QVariantMap added;
    {
        ReadOnlyFolder lock(games());
        REQUIRE_LOCKED(lock);
        added = library->addGame(rom, QStringLiteral("switch"), QStringLiteral("Super Mario Odyssey"), {}, {});
    }
    const QString error = added.value("error").toString();
    QVERIFY2(error.startsWith(QStringLiteral("Could not save library/games/switch-super-mario-odyssey.toml: ")),
             qPrintable(error));
    QVERIFY(added.value("id").toString().isEmpty());
    QCOMPARE(QDir(games()).entryList(QDir::Files | QDir::Hidden), before);
    QCOMPARE(library->rowOfGame(QStringLiteral("switch-super-mario-odyssey")), -1);
    QCOMPARE(library->rowCount(), rows);

    // Asked again once it can: added under the same id.
    added = library->addGame(rom, QStringLiteral("switch"), QStringLiteral("Super Mario Odyssey"), {}, {});
    QCOMPARE(added.value("error").toString(), QString());
    QCOMPARE(added.value("id").toString(), QStringLiteral("switch-super-mario-odyssey"));
}

void LibraryWritesTest::romIndexThatCantBeWritten()
{
    auto library = openLibrary();
    const QString rom = m_data + QStringLiteral("/roms/switch/Sub/Celeste.nsp");
    writeFile(rom, {});
    const QByteArray before = readFile(romIndexPath("switch"));
    QVERIFY(!before.isEmpty());

    LibraryStore::AddedGame added;
    {
        ReadOnlyFolder lock(m_data + QStringLiteral("/library/roms"));
        REQUIRE_LOCKED(lock);
        added = library->store().addGame(rom, QStringLiteral("switch"), QStringLiteral("Celeste"));
    }
    QVERIFY2(added.error.startsWith(QStringLiteral("Could not save library/roms/switch.toml: ")), qPrintable(added.error));
    QVERIFY(added.id.isEmpty());
    QCOMPARE(readFile(romIndexPath("switch")), before);
    QCOMPARE(library->rowOfGame(QStringLiteral("switch-celeste")), -1);
    QVERIFY(library->store().gameWithRom(rom).isEmpty());
}

void LibraryWritesTest::brokenRomIndexAddsNothing()
{
    auto library = openLibrary();
    const QByteArray broken = "[roms\n\"x.nsp\" = 1\n";
    writeFile(romIndexPath("switch"), broken);
    QTRY_VERIFY_WITH_TIMEOUT(anyContains(library->problems(), QStringLiteral("library/roms/switch.toml")), 5000);
    const QString rom = m_data + QStringLiteral("/roms/switch/Sub/Celeste.nsp");
    writeFile(rom, {});

    const LibraryStore::AddedGame added =
        library->store().addGame(rom, QStringLiteral("switch"), QStringLiteral("Celeste"));
    QCOMPARE(added.error, QStringLiteral("library/roms/switch.toml has an error, so the game wasn't added"));
    QVERIFY(added.id.isEmpty());
    QCOMPARE(readFile(romIndexPath("switch")), broken);
    QVERIFY(!QFileInfo::exists(gamePath("switch-celeste")));
    QCOMPARE(library->store().setRomEntries(QStringLiteral("switch"), {}),
             QStringLiteral("library/roms/switch.toml has an error, so the change wasn't saved"));
    QCOMPARE(readFile(romIndexPath("switch")), broken);
}

void LibraryWritesTest::modManagerThatCantBeWritten()
{
    auto library = openLibrary();
    const QString folder = m_data + QStringLiteral("/library/mod-managers");
    QVariantMap added;
    {
        ReadOnlyFolder lock(m_data + QStringLiteral("/library"));
        REQUIRE_LOCKED(lock);
        added = library->addModManager({{"name", "Tool"}, {"exe", "/opt/tool.sh"}, {"games", QVariantList{}}});
    }
    const QString error = added.value("error").toString();
    QVERIFY2(error.startsWith(QStringLiteral("Could not save library/mod-managers/tool.toml: ")), qPrintable(error));
    QVERIFY(added.value("id").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(folder + QStringLiteral("/tool.toml")));
    QVERIFY(library->modManagers().isEmpty());
}

// Each of the library's writers: what fails is listed in Problems until the same file is written.
void LibraryWritesTest::failedWritesGoToProblems()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-metroid-dread");
    const QString libraryDir = m_data + QStringLiteral("/library");
    const auto failures = [](const QString &file) { return problemsFrom(QStringLiteral("library"), file); };
    QImage picture(8, 4, QImage::Format_RGB32);
    picture.fill(Qt::darkCyan);
    const QString png = m_installs.home + QStringLiteral("/hero.png");
    QVERIFY(QDir().mkpath(m_installs.home));
    QVERIFY(picture.save(png));
    QCOMPARE(library->setArt(id, QStringLiteral("hero"), png), QString());
    const QString rom = m_installs.home + QStringLiteral("/Downloads/SUPER MARIO ODYSSEY.nsp");
    writeFile(rom, {});
    Problems::instance()->clear();

    {
        ReadOnlyFolder lock(games());
        REQUIRE_LOCKED(lock);
        QVERIFY(!library->setGameValue(id, QStringLiteral("favorite"), true).isEmpty());
        library->addGame(rom, QStringLiteral("switch"), QStringLiteral("Super Mario Odyssey"), {}, {});
    }
    QCOMPARE(failures(gamePath(id)).filter(QStringLiteral("Could not save library/games/")).size(), 1);
    QCOMPARE(failures(gamePath(QStringLiteral("switch-super-mario-odyssey"))).size(), 1);
    // A scan says nothing about a write.
    library->store().refresh();
    library->store().waitForIdle();
    QCOMPARE(failures(gamePath(id)).size(), 1);
    QCOMPARE(library->setGameValue(id, QStringLiteral("favorite"), true), QString());
    QCOMPARE(failures(gamePath(id)), QStringList());

    const QString art = m_data + QStringLiteral("/art/") + id;
    {
        ReadOnlyFolder lock(art);
        QVERIFY(!library->removeArt(id, QStringLiteral("hero")).isEmpty());
    }
    QCOMPARE(failures(art + QStringLiteral("/hero.png")).size(), 1);
    QCOMPARE(library->removeArt(id, QStringLiteral("hero")), QString());
    QCOMPARE(failures(art + QStringLiteral("/hero.png")), QStringList());

    // Play history: the game file takes the play time, the history file is refused.
    const QString history = libraryDir + QStringLiteral("/history");
    const QString session = history + u'/' + id + QStringLiteral(".toml");
    {
        ReadOnlyFolder lock(history);
        QVERIFY(!library->recordPlaySession(id, 5, QDateTime::currentDateTime()).isEmpty());
    }
    QCOMPARE(failures(session).size(), 1);
    QCOMPARE(library->recordPlaySession(id, 5, QDateTime::currentDateTime()), QString());
    QCOMPARE(failures(session), QStringList());

    const QString tags = libraryDir + QStringLiteral("/tags.toml");
    const QString platforms = libraryDir + QStringLiteral("/platforms.toml");
    const QString manager = libraryDir + QStringLiteral("/mod-managers/tool.toml");
    const QString media = libraryDir + QStringLiteral("/media.toml");
    {
        ReadOnlyFolder lock(libraryDir);
        QVERIFY(!library->addTag(QStringLiteral("Couch co-op"), 1).isEmpty());
        QVERIFY(!library->setPlatformValue(QStringLiteral("switch"), QStringLiteral("name"), QStringLiteral("S")).isEmpty());
        library->addModManager({{"name", "Tool"}, {"exe", "/opt/tool.sh"}, {"games", QVariantList{}}});
        // Written on a thread of its own.
        QCOMPARE(library->setMediaFavorite(QStringLiteral("/shots/one.png"), true), QString());
        QTRY_COMPARE(failures(media).size(), 1);
    }
    QCOMPARE(failures(tags).size(), 1);
    QCOMPARE(failures(platforms).size(), 1);
    QCOMPARE(failures(manager).size(), 1);
    QCOMPARE(library->addTag(QStringLiteral("Couch co-op"), 1), QString());
    QCOMPARE(library->setMediaFavorite(QStringLiteral("/shots/two.png"), true), QString());
    QCOMPARE(failures(tags), QStringList());
    QTRY_COMPARE(failures(media), QStringList());

    // settings.toml: the list's sort, which nothing else would tell, and the Steam page's switches.
    const QString settings = m_data + QStringLiteral("/settings.toml");
    {
        ReadOnlyFolder lock(m_data);
        library->setSortDescending(!library->sortDescending());
        QVERIFY(!library->setSteamValue(QStringLiteral("friends_activity"), false).isEmpty());
    }
    QCOMPARE(failures(settings).filter(QStringLiteral("could not save")).size(), 1);
    QCOMPARE(problemsFrom(QStringLiteral("steam"), settings).size(), 1);
    library->setSortDescending(!library->sortDescending());
    QCOMPARE(library->setSteamValue(QStringLiteral("friends_activity"), false), QString());
    QCOMPARE(failures(settings), QStringList());
    QCOMPARE(problemsFrom(QStringLiteral("steam"), settings), QStringList());

    // The list's folded sections, saved half a second after a change.
    const QString state = m_installs.home + QStringLiteral("/state");
    const QString view = state + QStringLiteral("/view.json");
    library->setViewStateFile(view);
    ReadOnlyFolder lockState(state);
    library->setPlatformFilter({QStringLiteral("switch")});
    QTRY_COMPARE_WITH_TIMEOUT(failures(view).size(), 1, 5000);
    lockState.open();
    library->setPlatformFilter({});
    QTRY_COMPARE_WITH_TIMEOUT(failures(view), QStringList(), 5000);

    // Steam's sync record, the launcher's own file.
    const QString record = state + QStringLiteral("/steam-sync.toml");
    QString error;
    {
        ReadOnlyFolder lock(state);
        QVERIFY(!SteamSync::writeRecord(record, {}, m_data, &error));
    }
    QCOMPARE(problemsFrom(QStringLiteral("steam"), record), QStringList{error});
    QVERIFY(SteamSync::writeRecord(record, {}, m_data, &error));
    QCOMPARE(problemsFrom(QStringLiteral("steam"), record), QStringList());
}

void LibraryWritesTest::whatTheFilesSayGoesToProblems()
{
    auto library = openLibrary();
    Problems::instance()->clear();
    const QString file = gamePath(QStringLiteral("switch-metroid-dread"));
    const QByteArray before = readFile(file);
    writeFile(file, "title = \n");
    QTRY_VERIFY_WITH_TIMEOUT(!problemsFrom(QStringLiteral("library"), file).isEmpty(), 5000);
    QCOMPARE(problemsFrom(QStringLiteral("library")), library->problems());
    writeFile(file, before);
    QTRY_COMPARE_WITH_TIMEOUT(problemsFrom(QStringLiteral("library"), file), QStringList(), 5000);
}

void LibraryWritesTest::onlyFilesThatCantBeReadLightTheDot()
{
    writeFile(gamePath(QStringLiteral("switch-metroid-dread")), "title = \n");
    writeFile(gamePath(QStringLiteral("switch-tetris")), "nope = 1\n");
    writeFile(m_data + QStringLiteral("/library/games/Bad Name.toml"), "title = \"x\"\n");
    writeFile(m_data + QStringLiteral("/steam/steamapps/appmanifest_620.acf"), "\"AppState\"\n{\n\t\"appid\"\t\"620\n");
    writeFile(m_data + QStringLiteral("/settings.toml"),
              "[steam]\npath = \"steam\"\nuser = 12345\n[list]\nsort = 3\n[heroic]\nnope = 1\n");
    UnreadableFile unreadable(gamePath(QStringLiteral("switch-pikmin-4")));
    if (!unreadable.locked())
        QSKIP("root reads any file");
    Problems::instance()->clear();
    auto library = openLibrary();

    const QStringList listed = problemsFrom(QStringLiteral("library"));
    for (const char *ignored : {"unknown key nope", "Bad Name.toml: skipped", "sort must be", "hasn't used Steam",
                                "settings.toml:7: unknown key nope"})
        QVERIFY2(anyContains(listed, QLatin1String(ignored)), qPrintable(listed.join(u'\n')));
    const auto serious = [&] {
        const QStringList lit = seriousFrom(QStringLiteral("library"));
        return lit.size() == 3 && anyContains(lit, QStringLiteral("switch-metroid-dread.toml:1:"))
               && anyContains(lit, QStringLiteral("switch-pikmin-4.toml: could not read"))
               && anyContains(lit, QStringLiteral("appmanifest_620.acf"));
    };
    QVERIFY2(serious(), qPrintable(seriousFrom(QStringLiteral("library")).join(u'\n')));

    // The cache remembers which warnings are which.
    library.reset();
    Problems::instance()->clear();
    library = openLibrary();
    QVERIFY2(serious(), qPrintable(seriousFrom(QStringLiteral("library")).join(u'\n')));

    writeFile(m_data + QStringLiteral("/settings.toml"), "[list]\nsort = \n");
    QTRY_VERIFY_WITH_TIMEOUT(
        anyContains(seriousFrom(QStringLiteral("library")), QStringLiteral("settings.toml:2:")), 5000);
}

QTEST_GUILESS_MAIN(LibraryWritesTest)

#include "library_writes_test.moc"
