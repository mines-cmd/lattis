#include "librarytestbase.h"

// The library tests on a Proton game's own prefix folder: the default folder, saving it and its sync.
class LibraryPrefixTest : public LibraryTestBase
{
    Q_OBJECT

private slots:
    void newGamesGetAFolderInTheDefault();
    void defaultFolderIsChecked();
    void savingChecksTheFolder();
    void recordsWhatItMade();
    void winePrefixNeedsTheChoice();
    void shortcutFollowsTheGameFile();
    void waitsForSteamAndUndoes();
    void deletesAChosenPrefix_data();
    void deletesAChosenPrefix();
    void keepsAPrefix_data();
    void keepsAPrefix();
    void checksAgainBeforeDeleting();
    void deletingForGoodFollowsNoLink();
    void aSharedPrefixStays();
    void saysWhoSharesAPrefix();
    void asksAboutTheOldPrefix();
    void movesAPrefix_data();
    void movesAPrefix();
    void aMoveThatCantBeWrittenGoesBack();
    void copiesAWinePrefix();
    void aMoveRewritesThePaths();
    void aMoveThatFailsHalfwayChangesNothing();
    void refusesAMove_data();
    void refusesAMove();
    void aGameInsideItsPrefixGoesWithIt();
    void aPrefixInsideTheFilesGoesWithThem();
    void leavesTheUsersOwnPrefix();
    void aKeptShortcutLosesTheDeletedPrefix();

private:
    QString home(const QString &relative) const { return m_installs.home + u'/' + relative; }
    // A Proton game for a program of its own, added with "+"; returns what addGame() did.
    QVariantMap add(Library &library, const QString &title, const QVariantMap &values)
    {
        const QString exe = home(QStringLiteral("Games/%1-%2/game.exe").arg(title).arg(++m_programs));
        writeFile(exe, "MZ");
        return library.addGame(exe, QStringLiteral("proton"), title, values, {});
    }
    static GameFile fileOf(const Library &library, const QString &id)
    {
        return library.store().snapshot().content.games.value(id);
    }
    static QString save(Library &library, const QString &id, const QString &key, const QVariant &value)
    {
        return library.saveGame(id, {{key, value}});
    }
    // A Steam-layout prefix with a save, in a folder that's there or not.
    static void makePrefix(const QString &folder)
    {
        writeFile(folder + QStringLiteral("/pfx/drive_c/users/steamuser/save"), "saved");
        writeFile(folder + QStringLiteral("/version"), "GE-Proton10-4\n");
    }
    // "Delete its Wine prefix" as the dialog does it, with the path it showed.
    static QVariantMap deletePrefix(Library &library, const QString &id, bool files = false)
    {
        const QString shown = library.uninstallChoices(id).value("prefix").toString();
        return library.uninstallProtonGame(id, files, true, false, QStringLiteral("keep"), false, shown);
    }

    int m_programs = 0;
};

namespace {
const QVariantMap kGe{{QStringLiteral("proton"), QStringLiteral("GE-Proton10-4")}};
const QString kPrefixDir = QStringLiteral("prefix_dir");
}

void LibraryPrefixTest::newGamesGetAFolderInTheDefault()
{
    installFakeSteam();
    auto library = openLibrary();
    // None set: Steam's folder.
    const QString before = add(*library, QStringLiteral("Before"), kGe).value("id").toString();
    QCOMPARE(fileOf(*library, before).prefixDir, QString());

    QCOMPARE(library->setSteamValue(QStringLiteral("prefix_folder"), home(QStringLiteral("Games/prefixes"))), QString());
    QVERIFY(QFileInfo(home(QStringLiteral("Games/prefixes"))).isDir());
    QVERIFY(readFile(m_data + "/settings.toml").contains("prefix_folder = \"~/Games/prefixes\""));
    QCOMPARE(library->newPrefixFolder(QStringLiteral("Belmont: 2")), QStringLiteral("~/Games/prefixes/Belmont 2"));

    const QVariantMap first = add(*library, QStringLiteral("Belmont"), kGe);
    QCOMPARE(first.value("error").toString(), QString());
    const QString id = first.value("id").toString();
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/Games/prefixes/Belmont"));
    QCOMPARE(fileOf(*library, id).prefixMade, QStringLiteral("~/Games/prefixes/Belmont"));
    QVERIFY(QFileInfo(home(QStringLiteral("Games/prefixes/Belmont"))).isDir());
    QCOMPARE(library->protonPrefix(id), home(QStringLiteral("Games/prefixes/Belmont")));
    QVERIFY(library->game(id)->prefixMade);
    // The same title takes the next name, also while the first one's folder is gone.
    QVERIFY(QDir().rmdir(home(QStringLiteral("Games/prefixes/Belmont"))));
    const QString second = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    QCOMPARE(fileOf(*library, second).prefixDir, QStringLiteral("~/Games/prefixes/Belmont-2"));

    // A rename or another default moves nothing.
    QCOMPARE(save(*library, id, QStringLiteral("title"), QStringLiteral("Renamed")), QString());
    QCOMPARE(library->setSteamValue(QStringLiteral("prefix_folder"), QStringLiteral("~/Other")), QString());
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/Games/prefixes/Belmont"));

    // No Proton version, an empty choice, or a prefix picked in the launch options: none is written.
    const QList<QVariantMap> without = {
        {},
        {{"proton", "GE-Proton10-4"}, {"prefix_dir", ""}},
        {{"proton", "GE-Proton10-4"}, {"launch_options", "STEAM_COMPAT_DATA_PATH=/mine %command%"}},
    };
    for (const QVariantMap &values : without) {
        const QVariantMap added = add(*library, QStringLiteral("Plain"), values);
        QCOMPARE(added.value("error").toString(), QString());
        QCOMPARE(fileOf(*library, added.value("id").toString()).prefixDir, QString());
    }
    // A choice of its own wins, checked like any other.
    const QVariantMap chosen = add(*library, QStringLiteral("Chosen"),
                                   {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/Mine/Chosen"}});
    QCOMPARE(fileOf(*library, chosen.value("id").toString()).prefixDir, QStringLiteral("~/Mine/Chosen"));
    QVERIFY(QFileInfo(home(QStringLiteral("Mine/Chosen"))).isDir());
    const QVariantMap refused = add(*library, QStringLiteral("Refused"),
                                    {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/Games"}});
    QCOMPARE(refused.value("error").toString(),
             QStringLiteral("The game wasn't added: Choose an empty folder or an existing prefix"));
    QCOMPARE(refused.value("id").toString(), QString());

    // The default folder gone, as with a drive that isn't mounted: the game gets its path, nothing is made
    // there, and it can't launch until the folder is back.
    QVERIFY(QDir().rmdir(home(QStringLiteral("Other"))));
    const QVariantMap gone = add(*library, QStringLiteral("Gone"), kGe);
    QCOMPARE(gone.value("error").toString(), QString());
    const QString away = gone.value("id").toString();
    QCOMPARE(fileOf(*library, away).prefixDir, QStringLiteral("~/Other/Gone"));
    QCOMPARE(fileOf(*library, away).prefixMade, QString());
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("Other"))));
    const QString why = QStringLiteral("Gone's prefix folder isn't available: ~/Other/Gone");
    QCOMPARE(library->store().prefixUnavailable(away), why);
    QCOMPARE(library->store().preparePrefix(away), why);
    QVERIFY(QDir().mkpath(home(QStringLiteral("Other"))));
    QCOMPARE(library->store().prefixUnavailable(away), QString());
    QCOMPARE(library->store().preparePrefix(away), QString());
    QCOMPARE(fileOf(*library, away).prefixMade, QStringLiteral("~/Other/Gone"));
}

void LibraryPrefixTest::defaultFolderIsChecked()
{
    const QString root = installFakeSteam();
    auto library = openLibrary();
    const QString key = QStringLiteral("prefix_folder");
    QCOMPARE(library->setSteamValue(key, root + QStringLiteral("/prefixes")),
             QStringLiteral("That's one of Steam's own folders. To use Steam's folder, reset the prefix instead."));
    QCOMPARE(library->setSteamValue(key, QStringLiteral("relative")),
             QStringLiteral("Give the folder's full path, or one starting with ~/"));
    QVERIFY(!readFile(m_data + "/settings.toml").contains("prefix_folder"));
    // One with things in it is fine.
    writeFile(home(QStringLiteral("Games/notes.txt")), "x");
    QCOMPARE(library->setSteamValue(key, QStringLiteral("~/Games")), QString());
    QCOMPARE(library->steam().value("prefixFolder").toString(), QStringLiteral("~/Games"));
    QCOMPARE(library->setSteamValue(key, QString()), QString());
    QVERIFY(!readFile(m_data + "/settings.toml").contains("prefix_folder"));
}

void LibraryPrefixTest::savingChecksTheFolder()
{
    const QString root = installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    const QString variable = QStringLiteral("Remove STEAM_COMPAT_DATA_PATH from the launch options first");
    const QByteArray file = readFile(gamePath(id));

    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("prefixes/x")),
             QStringLiteral("prefix_dir must be a full path, or start with ~/"));
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/a %command%")),
             QStringLiteral("prefix_dir can't have a line break or %command% in it"));
    writeFile(home(QStringLiteral("used/file")), "x");
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/used")),
             QStringLiteral("Choose an empty folder or an existing prefix"));
    QCOMPARE(save(*library, id, kPrefixDir, root + QStringLiteral("/steamapps/compatdata/5")),
             QStringLiteral("That's one of Steam's own folders. To use Steam's folder, reset the prefix instead."));
    QCOMPARE(library->saveGame(id, {{kPrefixDir, "~/new"},
                                    {"launch_options", "STEAM_COMPAT_DATA_PATH=/mine %command%"}}),
             variable);
    QCOMPARE(readFile(gamePath(id)), file);
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("new"))));

    // The user's own variable is theirs without a folder, and in the way of choosing one.
    QCOMPARE(save(*library, id, QStringLiteral("launch_options"), QStringLiteral("STEAM_COMPAT_DATA_PATH=/mine %command%")),
             QString());
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/new")), variable);
    // Taken out in the same save.
    QCOMPARE(library->saveGame(id, {{kPrefixDir, "~/new"}, {"launch_options", "-x"}}), QString());
    QCOMPARE(save(*library, id, QStringLiteral("launch_options"), QStringLiteral("STEAM_COMPAT_DATA_PATH=/mine %command%")),
             variable);
    QCOMPARE(fileOf(*library, id).launchOptions, QStringLiteral("-x"));

    // Other platforms have none.
    writeFile(home(QStringLiteral("native")), "#!/bin/sh\n", true);
    const QString native = library->addGame(home(QStringLiteral("native")), QStringLiteral("linux"),
                                            QStringLiteral("Native"), {}, {}).value("id").toString();
    QCOMPARE(save(*library, native, kPrefixDir, QStringLiteral("~/n")), QStringLiteral("Only a Proton game has a prefix folder"));
}

void LibraryPrefixTest::recordsWhatItMade()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();

    // Made by Lattis, parents included.
    QCOMPARE(save(*library, id, kPrefixDir, home(QStringLiteral("p/q/Belmont"))), QString());
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/p/q/Belmont"));
    QCOMPARE(fileOf(*library, id).prefixMade, QStringLiteral("~/p/q/Belmont"));
    QVERIFY(QFileInfo(home(QStringLiteral("p/q/Belmont"))).isDir());

    // The same folder written another way stays as it is, and a save of it unchanged looks at nothing.
    QCOMPARE(save(*library, id, kPrefixDir, home(QStringLiteral("p/q/Belmont/"))), QString());
    QCOMPARE(fileOf(*library, id).prefixMade, QStringLiteral("~/p/q/Belmont"));
    QVERIFY(QDir(home(QStringLiteral("p"))).removeRecursively());
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/p/q/Belmont")), QString());
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("p"))));

    // Folders that were there: an empty one, and a prefix picked by its drive_c.
    QVERIFY(QDir().mkpath(home(QStringLiteral("empty"))));
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/empty")), QString());
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
    writeFile(home(QStringLiteral("there/pfx/drive_c/x")), "x");
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/there/pfx/drive_c")), QString());
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/there"));
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
    QVERIFY(!library->game(id)->prefixMade);

    // Cleared: both keys go.
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/again")), QString());
    QVERIFY(library->game(id)->prefixMade);
    QCOMPARE(save(*library, id, kPrefixDir, QString()), QString());
    QVERIFY(!readFile(gamePath(id)).contains("prefix_"));
    QCOMPARE(library->protonPrefix(id), QString());

    // A prefix_dir written by hand over one Lattis made isn't one it made.
    writeFile(gamePath(id), readFile(gamePath(id)) + "prefix_dir = \"~/there\"\nprefix_made = \"~/again\"\n");
    library->store().refresh();
    QTRY_COMPARE_WITH_TIMEOUT(fileOf(*library, id).prefixDir, QStringLiteral("~/there"), 5000);
    QVERIFY(!library->game(id)->prefixMade);
}

void LibraryPrefixTest::winePrefixNeedsTheChoice()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    writeFile(home(QStringLiteral("lutris/drive_c/users/alice/save")), "saved");
    writeFile(home(QStringLiteral("lutris/system.reg")), "#arch=win64\n");

    const QVariantMap check = library->checkPrefix(QStringLiteral("~/lutris/drive_c"));
    QCOMPARE(check.value("problem").toString(), QString());
    QCOMPARE(check.value("folder").toString(), QStringLiteral("~/lutris"));
    QCOMPARE(check.value("layout").toString(), QStringLiteral("wine"));
    QVERIFY(check.value("wine").toBool());
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/lutris")),
             QStringLiteral("~/lutris is a plain Wine prefix; choose whether to use a copy of it or use it as it is"));
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("lutris/pfx"))));

    QCOMPARE(library->prepareWinePrefix(QStringLiteral("~/lutris")), QString());
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/lutris")), QString());
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
}

void LibraryPrefixTest::shortcutFollowsTheGameFile()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    auto library = openLibrary();
    const QVariantMap values{{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/pre $fix/`b`"},
                             {"launch_options", "mangohud %command%"}};
    const QString id = add(*library, QStringLiteral("Belmont"), values).value("id").toString();
    const quint32 appId = quint32(fileOf(*library, id).shortcut);
    const QString wanted = QStringLiteral("STEAM_COMPAT_DATA_PATH=\"%1/pre \\$fix/\\`b\\`\" mangohud %command%")
                               .arg(m_installs.home);
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, wanted, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    QCOMPARE(fileOf(*library, id).launchOptions, QStringLiteral("mangohud %command%"));
    QCOMPARE(library->gameForEditing(id).value("launchOptions").toString(), QStringLiteral("mangohud %command%"));
    QCOMPARE(library->gameForEditing(id).value("prefixDir").toString(), QStringLiteral("~/pre $fix/`b`"));

    // In step: further scans write nothing.
    const QByteArray written = readFile(vdf);
    const QByteArray file = readFile(gamePath(id));
    for (int i = 0; i < 2; ++i) {
        library->store().refresh();
        library->store().waitForIdle();
        QCoreApplication::processEvents();
    }
    QVERIFY(library->store().snapshot().steamQueued.isEmpty());
    QCOMPARE(readFile(vdf), written);
    QCOMPARE(readFile(gamePath(id)), file);

    // Steam's Properties drop the variable: it's put back, and the game file is as it was.
    editShortcuts(vdf, [&](BinaryVdf::Node *node) {
        SteamShortcut s = shortcutIn(vdf, appId);
        s.launchOptions = QStringLiteral("mangohud %command%");
        QVERIFY(SteamShortcuts::update(node, s));
    });
    library->store().refresh();
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, wanted, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    QCOMPARE(readFile(gamePath(id)), file);

    // No Proton version: no variable; the folder is kept, and comes back with one.
    QCOMPARE(save(*library, id, QStringLiteral("proton"), QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, QStringLiteral("mangohud %command%"), 5000);
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/pre $fix/`b`"));
    QCOMPARE(save(*library, id, QStringLiteral("proton"), QStringLiteral("GE-Proton10-4")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, wanted, 5000);

    // Back to Steam's folder.
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    QCOMPARE(save(*library, id, kPrefixDir, QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, QStringLiteral("mangohud %command%"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
}

void LibraryPrefixTest::waitsForSteamAndUndoes()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/first"}}).value("id").toString();
    const quint32 appId = quint32(fileOf(*library, id).shortcut);
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions.contains("first"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    const QByteArray before = readFile(vdf);
    const auto steam = startFakeSteam(root);

    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/second")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(library->store().snapshot().steamQueued.value(id), QStringList{"prefix_dir"}, 5000);
    QCOMPARE(library->steamWaiting().first().toMap().value("changes").toString(), QStringLiteral("prefix folder"));
    const QVariantList changes = library->steam().value("queue").toList().first().toMap().value("changes").toList();
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().toMap().value("name").toString(), QStringLiteral("Prefix"));
    QVERIFY(changes.first().toMap().value("from").toString().endsWith("/first"));
    QVERIFY(changes.first().toMap().value("to").toString().endsWith("/second"));

    // Undo: the folder is the one Steam still has.
    QCOMPARE(library->undoSteamEdits(id), QString());
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/first"));
    steam->kill();
    steam->waitForFinished();
    QTest::qWait(300);
    QCOMPARE(readFile(vdf), before);
}

void LibraryPrefixTest::deletesAChosenPrefix_data()
{
    QTest::addColumn<bool>("made");
    QTest::addColumn<bool>("outside"); // the home folder and Steam's libraries
    QTest::newRow("made by Lattis, in the home") << true << false;
    QTest::newRow("another's, in the home") << false << false;
    QTest::newRow("made by Lattis, outside") << true << true;
    QTest::newRow("another's, outside") << false << true;
}

void LibraryPrefixTest::deletesAChosenPrefix()
{
    QFETCH(bool, made);
    QFETCH(bool, outside);
    const QString root = installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString folder = outside ? m_dir->filePath(QStringLiteral("drive/hades")) : home(QStringLiteral("p/hades"));
    QVERIFY(QDir().mkpath(QFileInfo(folder).path()));
    if (!made)
        makePrefix(folder);
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", folder}}).value("id").toString();
    // Not before a first run put something there.
    if (made) {
        QVERIFY(library->uninstallChoices(id).value("prefixRefused").toString().contains("pfx/drive_c"));
        makePrefix(folder);
    }
    const QString steams = root + QStringLiteral("/steamapps/compatdata/%1").arg(fileOf(*library, id).shortcut);
    QVERIFY(QDir().mkpath(steams));

    const QVariantMap choices = library->uninstallChoices(id);
    QCOMPARE(choices.value("prefixRefused").toString(), QString());
    QVERIFY(choices.value("prefixChosen").toBool());
    QCOMPARE(choices.value("prefixForeign").toBool(), !made);
    // Not under a path the user didn't see.
    QVERIFY(library->uninstallProtonGame(id, false, true, false, QStringLiteral("keep"), false)
                .value("prefixChanged").toBool());
    QVERIFY(trashed.isEmpty());

    QCOMPARE(deletePrefix(*library, id).value("error").toString(), QString());
    QCOMPARE(trashed, QStringList{folder});
    QVERIFY(QFileInfo(steams).isDir());
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
    // The setting stays; with nothing there, nothing is offered.
    QVERIFY(!fileOf(*library, id).prefixDir.isEmpty());
    QCOMPARE(library->uninstallChoices(id).value("prefix").toString(), QString());
}

void LibraryPrefixTest::keepsAPrefix_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("why");
    QTest::newRow("not a prefix") << QStringLiteral("empty") << QStringLiteral("there's no pfx/drive_c in it");
    QTest::newRow("an extra entry") << QStringLiteral("extra")
                                    << QStringLiteral("it holds “screenshots”, which Proton didn't put there");
    QTest::newRow("unplugged") << QStringLiteral("unplugged") << QStringLiteral("the folder isn't available");
    QTest::newRow("shared by two") << QStringLiteral("shared") << QStringLiteral("Richter uses it too");
    QTest::newRow("shared by three") << QStringLiteral("shared twice")
                                     << QStringLiteral("Maria and Richter use it too");
    QTest::newRow("another game's files") << QStringLiteral("files") << QStringLiteral("it holds Richter's files too");
    QTest::newRow("another game's prefix inside") << QStringLiteral("nested")
                                                  << QStringLiteral("it holds Richter's files too");
    QTest::newRow("inside another's prefix") << QStringLiteral("inside") << QStringLiteral("it's inside Richter's prefix");
    QTest::newRow("another game's own variable") << QStringLiteral("variable") << QStringLiteral("Richter uses it too");
    QTest::newRow("the home folder") << QStringLiteral("home") << QStringLiteral("that's your home folder");
    QTest::newRow("a link") << QStringLiteral("link") << QStringLiteral("it's a link to another folder");
}

void LibraryPrefixTest::keepsAPrefix()
{
    QFETCH(QString, what);
    QFETCH(QString, why);
    installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString folder = home(QStringLiteral("p/hades"));
    makePrefix(folder);
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", folder}}).value("id").toString();
    QCOMPARE(library->uninstallChoices(id).value("prefixRefused").toString(), QString());
    const QString shown = library->uninstallChoices(id).value("prefix").toString();
    const auto other = [&](const QString &title, const QVariantMap &values) {
        const QVariantMap added = add(*library, title, values);
        QCOMPARE(added.value("error").toString(), QString());
    };
    const auto ge = [](const QString &prefix) {
        return QVariantMap{{"proton", "GE-Proton10-4"}, {"prefix_dir", prefix}};
    };

    if (what == QLatin1String("empty")) {
        QVERIFY(QDir(folder + QStringLiteral("/pfx")).removeRecursively());
    } else if (what == QLatin1String("extra")) {
        QVERIFY(QDir().mkpath(folder + QStringLiteral("/screenshots")));
    } else if (what == QLatin1String("unplugged")) {
        QVERIFY(QDir().rename(home(QStringLiteral("p")), home(QStringLiteral("away"))));
    } else if (what.startsWith(QLatin1String("shared"))) {
        other(QStringLiteral("Richter"), ge(folder));
        if (what == QLatin1String("shared twice"))
            other(QStringLiteral("Maria"), ge(folder));
    } else if (what == QLatin1String("files")) {
        const QString exe = folder + QStringLiteral("/pfx/drive_c/Games/Richter/game.exe");
        writeFile(exe, "MZ");
        QCOMPARE(library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Richter"), kGe, {})
                     .value("error").toString(),
                 QString());
    } else if (what == QLatin1String("nested") || what == QLatin1String("inside")) {
        // By hand: the folder dialog refuses a prefix inside another.
        other(QStringLiteral("Richter"), kGe);
        const bool nested = what == QLatin1String("nested");
        const QString theirs = nested ? folder + QStringLiteral("/pfx/drive_c/theirs") : home(QStringLiteral("p"));
        if (!nested) {
            writeFile(home(QStringLiteral("p/pfx/drive_c/x")), "x");
        }
        const QString file = gamePath(QStringLiteral("proton-richter"));
        writeFile(file, "prefix_dir = \"" + theirs.toUtf8() + "\"\n" + readFile(file));
        QTRY_COMPARE_WITH_TIMEOUT(fileOf(*library, QStringLiteral("proton-richter")).prefixDir, theirs, 5000);
    } else if (what == QLatin1String("variable")) {
        other(QStringLiteral("Richter"),
              {{"proton", "GE-Proton10-4"},
               {"launch_options", QStringLiteral("STEAM_COMPAT_DATA_PATH=\"%1\" %command%").arg(folder)}});
    } else if (what == QLatin1String("home")) {
        const QString file = gamePath(id);
        QByteArray content = readFile(file);
        content.replace(("prefix_dir = \"~/p/hades\""), "prefix_dir = \"~\"");
        writeFile(file, content);
        QTRY_COMPARE_WITH_TIMEOUT(fileOf(*library, id).prefixDir, QStringLiteral("~"), 5000);
    } else if (what == QLatin1String("link")) {
        QVERIFY(QDir().rename(folder, home(QStringLiteral("p/real"))));
        QVERIFY(QFile::link(home(QStringLiteral("p/real")), folder));
    }
    library->store().waitForIdle();
    QCoreApplication::processEvents();

    QTRY_COMPARE_WITH_TIMEOUT(library->uninstallChoices(id).value("prefixRefused").toString(), why, 5000);
    // Asked all the same, with what the dialog showed: nothing goes.
    const QString now = library->uninstallChoices(id).value("prefix").toString();
    const QVariantMap r = library->uninstallProtonGame(id, false, true, false, QStringLiteral("keep"), false,
                                                       what == QLatin1String("home") ? now : shown);
    QCOMPARE(r.value("error").toString(),
             QStringLiteral("The prefix changed since this dialog opened, so nothing was deleted."));
    QCOMPARE(r.value("prefixRefused").toString(), why);
    QVERIFY(trashed.isEmpty());
}

void LibraryPrefixTest::checksAgainBeforeDeleting()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString folder = home(QStringLiteral("p/hades"));
    makePrefix(folder);
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", folder}}).value("id").toString();
    // Something lands in the prefix while the game's files go.
    QStringList trashed;
    const Uninstall::Trash working = fakeTrash(&trashed);
    library->setTrash([&](const QString &path, QString *error) {
        writeFile(folder + QStringLiteral("/backup"), "x");
        return working(path, error);
    });

    const QVariantMap r = deletePrefix(*library, id, true);
    QCOMPARE(r.value("error").toString(),
             QStringLiteral("The Wine prefix can't be deleted: it holds “backup”, which Proton didn't put there. "
                            "Nothing after it was done."));
    QVERIFY(r.value("prefixChanged").toBool());
    QCOMPARE(trashed.size(), 1);
    QVERIFY(QFileInfo::exists(folder + QStringLiteral("/pfx/drive_c/users/steamuser/save")));
}

void LibraryPrefixTest::deletingForGoodFollowsNoLink()
{
    installFakeSteam();
    auto library = openLibrary();
    library->setTrash([](const QString &, QString *error) {
        *error = QStringLiteral("there's no trash here");
        return false;
    });
    // A umu prefix: pfx links to the folder, and Wine's drive links lead out of it.
    const QString folder = home(QStringLiteral("p/hades"));
    writeFile(folder + QStringLiteral("/drive_c/save"), "saved");
    writeFile(home(QStringLiteral("kept/file")), "kept");
    QVERIFY(QDir().mkpath(folder + QStringLiteral("/dosdevices")));
    QVERIFY(QFile::link(home(QStringLiteral("kept")), folder + QStringLiteral("/dosdevices/y:")));
    QVERIFY(QFile::link(QStringLiteral("."), folder + QStringLiteral("/pfx")));
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", folder}}).value("id").toString();
    const QString shown = library->uninstallChoices(id).value("prefix").toString();

    QCOMPARE(library->uninstallProtonGame(id, false, true, false, QStringLiteral("keep"), true, shown)
                 .value("error").toString(),
             QString());
    QVERIFY(!QFileInfo::exists(folder));
    QCOMPARE(readFile(home(QStringLiteral("kept/file"))), QByteArray("kept"));
}

void LibraryPrefixTest::aSharedPrefixStays()
{
    installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString folder = home(QStringLiteral("shared"));
    makePrefix(folder);
    const QVariantMap values{{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/shared"}};
    const QString id = add(*library, QStringLiteral("Belmont"), values).value("id").toString();
    QCOMPARE(library->prefixQuestion(id, QStringLiteral("~/new"), false).value("ask").toString(),
             QStringLiteral("move"));
    add(*library, QStringLiteral("Richter"), values);

    const QVariantMap question = library->prefixQuestion(id, QStringLiteral("~/new"), false);
    QCOMPARE(question.value("ask").toString(), QStringLiteral("shared"));
    QCOMPARE(question.value("sharers").toString(), QStringLiteral("Richter"));
    QCOMPARE(library->prefixQuestion(id, QString(), false).value("ask").toString(), QStringLiteral("shared"));
    QCOMPARE(library->movePrefix(id, QStringLiteral("~/new"), QString()),
             QStringLiteral("Richter uses the prefix too, so it can't be moved."));
    QVERIFY(!library->prefixMove()->running());
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/shared"));
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("new"))));

    // Nor with the files of a game installed there.
    QCOMPARE(library->setGameValue(id, QStringLiteral("install_dir"), folder), QString());
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QCOMPARE(library->uninstallChoices(id).value("installDirRefused").toString(),
             QStringLiteral("It holds Richter's files too"));
    QVERIFY(trashed.isEmpty());
}

void LibraryPrefixTest::saysWhoSharesAPrefix()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString ge = QStringLiteral("GE-Proton10-4");
    makePrefix(home(QStringLiteral("shared")));
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    const auto sharing = [&](const QString &proton) {
        return library->prefixSharing(id, QStringLiteral("~/shared"), proton);
    };
    QVERIFY(sharing(ge).value("names").toStringList().isEmpty());

    const QVariantMap values{{"proton", ge}, {"prefix_dir", "~/shared"}};
    add(*library, QStringLiteral("Richter"), values);
    add(*library, QStringLiteral("Maria"), values);
    QCOMPARE(sharing(ge).value("names").toStringList(),
             (QStringList{QStringLiteral("Maria"), QStringLiteral("Richter")}));
    QCOMPARE(sharing(ge).value("listed").toString(), QStringLiteral("Maria and Richter"));
    QCOMPARE(sharing(ge).value("versionText").toString(), QString());
    QCOMPARE(sharing(ge).value("warning").toString(), QString());
    // With no Proton version the game rewrites nothing.
    QCOMPARE(sharing(QString()).value("versionText").toString(), QString());

    const QVariantMap other = sharing(QStringLiteral("proton_experimental"));
    QVERIFY(other.value("versionText").toString().startsWith(
        QStringLiteral("Maria and Richter run it with %1").arg(ge)));
    QVERIFY(other.value("warning").toString().contains(ge));
}

void LibraryPrefixTest::asksAboutTheOldPrefix()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    const auto ask = [&](const QString &folder, bool becomes = false) {
        return library->prefixQuestion(id, folder, becomes).value("ask").toString();
    };
    // No prefix yet: nothing to ask.
    QCOMPARE(ask(QStringLiteral("~/new")), QString());
    QCOMPARE(save(*library, id, kPrefixDir, QStringLiteral("~/old")), QString());
    QCOMPARE(ask(QStringLiteral("~/new")), QString());
    writeFile(home(QStringLiteral("old/pfx/drive_c/save")), "saved");
    QCOMPARE(ask(QStringLiteral("~/new")), QStringLiteral("move"));
    QCOMPARE(ask(QString()), QStringLiteral("move"));
    // The same folder, another way.
    QCOMPARE(ask(home(QStringLiteral("old"))), QString());
    // Into a prefix, or a folder about to be one.
    writeFile(home(QStringLiteral("other/pfx/drive_c/x")), "x");
    QCOMPARE(ask(QStringLiteral("~/other")), QStringLiteral("other"));
    QCOMPARE(ask(QStringLiteral("~/new"), true), QStringLiteral("other"));
    QVERIFY(library->prefixQuestion(id, QString(), false).value("toSteam").toBool());

    // Where a copy of a Wine prefix goes: the default folder, else beside it.
    QCOMPARE(library->wineCopyTarget(QStringLiteral("~/lutris/hades"), QStringLiteral("Belmont")),
             QStringLiteral("~/lutris/hades-proton"));
    QCOMPARE(library->setSteamValue(QStringLiteral("prefix_folder"), QStringLiteral("~/p")), QString());
    QCOMPARE(library->wineCopyTarget(QStringLiteral("~/lutris/hades"), QStringLiteral("Belmont")),
             QStringLiteral("~/p/Belmont"));
}

void LibraryPrefixTest::movesAPrefix_data()
{
    QTest::addColumn<bool>("otherDrive");
    QTest::newRow("same drive") << false;
    QTest::newRow("another drive") << true;
}

void LibraryPrefixTest::movesAPrefix()
{
    QFETCH(bool, otherDrive);
    struct Elsewhere : PrefixMove::Files
    {
        bool sameDrive(const std::filesystem::path &, const std::filesystem::path &) const override { return false; }
    };
    installFakeSteam();
    auto library = openLibrary();
    if (otherDrive)
        library->prefixMove()->setFiles(std::make_shared<Elsewhere>());
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/old"}}).value("id").toString();
    writeFile(home(QStringLiteral("old/pfx/drive_c/save")), "saved");
    QSignalSpy finished(library->prefixMove(), &PrefixMoveJob::finished);

    // Refused by what the runner knows: nothing moves.
    library->setPrefixGuard([](const QString &) { return QStringLiteral("Belmont is running; close it first"); });
    QCOMPARE(library->movePrefix(id, QStringLiteral("~/new"), QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QCOMPARE(finished.takeFirst().first().toMap().value("error").toString(),
             QStringLiteral("Belmont is running; close it first"));
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/old"));
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("new"))));
    library->setPrefixGuard({});

    // An Undo from before would point back at a folder that's gone.
    QSignalSpy undo(library.get(), &Library::undoOffered);
    QCOMPARE(save(*library, id, QStringLiteral("title"), QStringLiteral("Belmont II")), QString());
    const quint64 token = undo.takeFirst().first().toULongLong();

    QCOMPARE(library->movePrefix(id, QStringLiteral("~/new"), QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    const QVariantMap result = finished.takeFirst().first().toMap();
    QCOMPARE(result.value("error").toString(), QString());
    QVERIFY(result.value("ok").toBool());
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/new"));
    QCOMPARE(fileOf(*library, id).prefixMade, QStringLiteral("~/new"));
    QCOMPARE(readFile(home(QStringLiteral("new/pfx/drive_c/save"))), QByteArray("saved"));
    QCOMPARE(trashed.size(), otherDrive ? 1 : 0);
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("old"))));
    QCOMPARE(library->undo(token), QStringLiteral("Nothing to undo"));

    // Back to Steam's folder, whose empty folder counts as free.
    const QString steams = library->prefixInfo(id, QString()).value("path").toString();
    QVERIFY(QDir().mkpath(steams));
    QCOMPARE(library->movePrefix(id, QString(), QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QVERIFY(finished.takeFirst().first().toMap().value("ok").toBool());
    QCOMPARE(fileOf(*library, id).prefixDir, QString());
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
    QCOMPARE(readFile(steams + QStringLiteral("/pfx/drive_c/save")), QByteArray("saved"));
}

void LibraryPrefixTest::aMoveThatCantBeWrittenGoesBack()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/old"}}).value("id").toString();
    writeFile(home(QStringLiteral("old/pfx/drive_c/save")), "saved");
    QSignalSpy finished(library->prefixMove(), &PrefixMoveJob::finished);
    const QByteArray file = readFile(gamePath(id));
    if (::geteuid() == 0)
        QSKIP("permissions don't stop this user");
    const QString folder = QFileInfo(gamePath(id)).path();
    const QFileDevice::Permissions writable = QFile::permissions(folder);
    QVERIFY(QFile::setPermissions(folder, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const QString started = library->movePrefix(id, QStringLiteral("~/deep/new"), QString());
    QVERIFY(QFile::setPermissions(folder, writable));
    QCOMPARE(started, QString());
    // On the same drive the result comes at once.
    QCOMPARE(finished.size(), 1);
    QVERIFY(!finished.first().first().toMap().value("error").toString().isEmpty());
    QCOMPARE(readFile(gamePath(id)), file);
    QCOMPARE(readFile(home(QStringLiteral("old/pfx/drive_c/save"))), QByteArray("saved"));
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("deep"))));
}

void LibraryPrefixTest::aMoveRewritesThePaths()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    makePrefix(home(QStringLiteral("old")));
    const QString inside = QStringLiteral("~/old/pfx/drive_c/Games/Belmont");
    writeFile(home(QStringLiteral("old/pfx/drive_c/Games/Belmont/game.exe")), "MZ");
    writeFile(home(QStringLiteral("old/pfx/drive_c/Mods/Vortex.exe")), "MZ");
    writeFile(home(QStringLiteral("old/pfx/drive_c/shots/a.png")), "png");
    QVERIFY(QFile::link(home(QStringLiteral("old/pfx/drive_c/shots")), home(QStringLiteral("shots-link"))));
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/old"}}).value("id").toString();
    LibraryStore &store = library->store();
    QCOMPARE(store.setGameValues(id, {{"exe", inside + "/game.exe"},
                                      {"install_dir", inside},
                                      {"start_dir", inside},
                                      {"save_paths", QStringList{"~/old/pfx/drive_c/users", "~/elsewhere"}},
                                      {"media_folders", QStringList{"~/shots-link"}}}),
             QString());
    const QString manager = library->addModManager({{"name", "Vortex"},
                                                    {"exe", "~/old/pfx/drive_c/Mods/Vortex.exe"},
                                                    {"games", QStringList{id}}}).value("id").toString();
    QVERIFY(!manager.isEmpty());
    const QString shot = QFileInfo(home(QStringLiteral("shots-link/a.png"))).canonicalFilePath();
    QCOMPARE(library->setMediaFavorite(shot, true), QString());
    const quint32 appId = quint32(fileOf(*library, id).shortcut);
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, appId).exe.contains("/old/"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(store.snapshot().steamQueued.isEmpty(), 5000);

    QSignalSpy finished(library->prefixMove(), &PrefixMoveJob::finished);
    QCOMPARE(library->movePrefix(id, QStringLiteral("~/new"), QString()), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QCOMPARE(finished.first().first().toMap().value("error").toString(), QString());
    const QString moved = QStringLiteral("~/new/pfx/drive_c/Games/Belmont");
    const GameFile file = fileOf(*library, id);
    QCOMPARE(file.exe, moved + "/game.exe");
    QCOMPARE(file.installDir, moved);
    QCOMPARE(file.startDir, moved);
    QCOMPARE(file.savePaths, (QStringList{"~/new/pfx/drive_c/users", "~/elsewhere"}));
    QCOMPARE(file.mediaFolders, QStringList{"~/new/pfx/drive_c/shots"});
    QCOMPARE(store.snapshot().content.modManagers.value(manager).exe,
             QStringLiteral("~/new/pfx/drive_c/Mods/Vortex.exe"));
    QVERIFY(library->isMediaFavorite(QFileInfo(home(QStringLiteral("new/pfx/drive_c/shots/a.png"))).canonicalFilePath()));
    QCOMPARE(library->movedPath(inside + "/other.exe"), moved + "/other.exe");
    QCOMPARE(library->movedPath(QStringLiteral("~/elsewhere")), QStringLiteral("~/elsewhere"));
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, appId).exe.contains("/new/"), 5000);
}

void LibraryPrefixTest::aMoveThatFailsHalfwayChangesNothing()
{
    installFakeSteam();
    auto library = openLibrary();
    makePrefix(home(QStringLiteral("old")));
    writeFile(home(QStringLiteral("old/pfx/drive_c/Mods/Vortex.exe")), "MZ");
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/old"}}).value("id").toString();
    const QString manager = library->addModManager({{"name", "Vortex"},
                                                    {"exe", "~/old/pfx/drive_c/Mods/Vortex.exe"},
                                                    {"games", QStringList{id}}}).value("id").toString();
    if (::geteuid() == 0)
        QSKIP("permissions don't stop this user");
    const QByteArray file = readFile(gamePath(id));
    const QString folder = m_dir->filePath(QStringLiteral("data/library/mod-managers"));
    const QString managerFile = library->store().dataDir() + "/library/mod-managers/" + manager + ".toml";
    const QByteArray managerBytes = readFile(managerFile);
    Q_UNUSED(folder)
    const QString managers = QFileInfo(managerFile).path();
    const QFileDevice::Permissions writable = QFile::permissions(managers);
    QVERIFY(QFile::setPermissions(managers, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    QSignalSpy finished(library->prefixMove(), &PrefixMoveJob::finished);
    const QString started = library->movePrefix(id, QStringLiteral("~/new"), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QVERIFY(QFile::setPermissions(managers, writable));
    QCOMPARE(started, QString());
    QVERIFY(!finished.first().first().toMap().value("error").toString().isEmpty());
    QCOMPARE(readFile(gamePath(id)), file);
    QCOMPARE(readFile(managerFile), managerBytes);
    QCOMPARE(fileOf(*library, id).prefixDir, QStringLiteral("~/old"));
    QVERIFY(QFileInfo::exists(home(QStringLiteral("old/pfx/drive_c/Mods/Vortex.exe"))));
}

void LibraryPrefixTest::refusesAMove_data()
{
    QTest::addColumn<QString>("what");
    QTest::addColumn<QString>("why");
    QTest::newRow("another game's program") << "program" << "It holds Richter's files too";
    QTest::newRow("another's launch options") << "options" << "Richter's launch options name a folder in it";
    QTest::newRow("its own launch options") << "own" << "Belmont's launch options name a folder in it";
}

void LibraryPrefixTest::refusesAMove()
{
    QFETCH(QString, what);
    QFETCH(QString, why);
    installFakeSteam();
    auto library = openLibrary();
    makePrefix(home(QStringLiteral("old")));
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/old"}}).value("id").toString();
    const QString other = add(*library, QStringLiteral("Richter"), kGe).value("id").toString();
    QString options;
    if (what == "program") {
        writeFile(home(QStringLiteral("old/pfx/drive_c/r/game.exe")), "MZ");
        QCOMPARE(save(*library, other, QStringLiteral("exe"), QStringLiteral("~/old/pfx/drive_c/r/game.exe")), QString());
    } else if (what == "options") {
        QCOMPARE(save(*library, other, QStringLiteral("launch_options"), QStringLiteral("X=$HOME/old/x %command%")),
                 QString());
    } else {
        options = QStringLiteral("%command% \"Z:") + home(QStringLiteral("old/x")).replace(u'/', u'\\') + u'"';
    }
    const QVariantMap question = library->prefixQuestion(id, QStringLiteral("~/new"), false, options);
    QCOMPARE(question.value("ask").toString(), QStringLiteral("blocked"));
    QCOMPARE(question.value("why").toString(), why);
    QCOMPARE(library->movePrefix(id, QStringLiteral("~/new"), options), why);
    QVERIFY(QFileInfo::exists(home(QStringLiteral("old/version"))));
}

void LibraryPrefixTest::aGameInsideItsPrefixGoesWithIt()
{
    installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    makePrefix(home(QStringLiteral("p")));
    writeFile(home(QStringLiteral("p/pfx/drive_c/g/game.exe")), "MZ");
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/p"}}).value("id").toString();
    QCOMPARE(library->store().setGameValues(id, {{"exe", "~/p/pfx/drive_c/g/game.exe"},
                                                 {"install_dir", "~/p/pfx/drive_c/g"}}),
             QString());
    const QVariantMap choices = library->uninstallChoices(id);
    QVERIFY(choices.value("filesInPrefix").toBool());
    QVERIFY(!choices.value("prefixInFiles").toBool());
    QCOMPARE(choices.value("prefixRefused").toString(), QString());
    QCOMPARE(deletePrefix(*library, id).value("error").toString(), QString());
    QCOMPARE(trashed, QStringList{home(QStringLiteral("p"))});
    QVERIFY(!fileOf(*library, id).installed);
}

void LibraryPrefixTest::aPrefixInsideTheFilesGoesWithThem()
{
    installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    const QString files = QFileInfo(home(fileOf(*library, id).exe.mid(2))).path();
    QCOMPARE(save(*library, id, kPrefixDir, library->store().writtenPath(files + "/prefix")), QString());
    makePrefix(files + "/prefix");
    library->store().refresh();
    library->store().waitForIdle();
    const QVariantMap choices = library->uninstallChoices(id);
    QVERIFY(choices.value("prefixInFiles").toBool());
    QCOMPARE(choices.value("installDirRefused").toString(), QString());
    QCOMPARE(deletePrefix(*library, id, true).value("error").toString(), QString());
    QCOMPARE(trashed, QStringList{files});
    QCOMPARE(fileOf(*library, id).prefixMade, QString());
}

void LibraryPrefixTest::leavesTheUsersOwnPrefix()
{
    installFakeSteam();
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString id = add(*library, QStringLiteral("Belmont"), kGe).value("id").toString();
    const QString files = QFileInfo(home(fileOf(*library, id).exe.mid(2))).path();
    makePrefix(home(QStringLiteral("mine")));
    const auto options = [&](const QString &folder) {
        return save(*library, id, QStringLiteral("launch_options"),
                    QStringLiteral("STEAM_COMPAT_DATA_PATH=%1 %command%").arg(folder));
    };
    QCOMPARE(options(QStringLiteral("~/mine")), QString());
    QCOMPARE(library->protonPrefix(id), home(QStringLiteral("mine")));
    QVariantMap choices = library->uninstallChoices(id);
    QCOMPARE(choices.value("prefix").toString(), QStringLiteral("~/mine"));
    QVERIFY(choices.value("prefixRefused").toString().contains("STEAM_COMPAT_DATA_PATH"));
    QVERIFY(deletePrefix(*library, id).value("error").toString().contains("STEAM_COMPAT_DATA_PATH"));

    QCOMPARE(options(files + "/inner"), QString());
    QCOMPARE(library->uninstallChoices(id).value("installDirRefused").toString(),
             QStringLiteral("they hold the prefix its launch options name"));
    QCOMPARE(options(QStringLiteral("$ELSEWHERE")), QString());
    QVERIFY(library->uninstallChoices(id).value("installDirRefused").toString().startsWith("can't tell"));
    QVERIFY(!library->uninstallProtonGame(id, true, false, false, QStringLiteral("keep"), false)
                 .value("error").toString().isEmpty());
    QVERIFY(trashed.isEmpty());
}

void LibraryPrefixTest::aKeptShortcutLosesTheDeletedPrefix()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    makePrefix(home(QStringLiteral("p")));
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/p"},
                            {"launch_options", "mangohud %command%"}}).value("id").toString();
    const quint32 appId = quint32(fileOf(*library, id).shortcut);
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions.contains("STEAM_COMPAT"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    const auto steam = startFakeSteam(root);

    const QString shown = library->uninstallChoices(id).value("prefix").toString();
    QCOMPARE(library->uninstallProtonGame(id, false, true, false, QStringLiteral("remove"), false, shown)
                 .value("error").toString(), QString());
    const QString key = QStringLiteral("unprefix:%1").arg(appId);
    QTRY_COMPARE_WITH_TIMEOUT(library->store().snapshot().steamQueued.value(key), QStringList{"prefix_dir"}, 5000);
    QCOMPARE(library->steamWaiting().first().toMap().value("title").toString(), QStringLiteral("Belmont (removed)"));
    QCOMPARE(library->steam().value("queue").toList().first().toMap().value("changes").toList().size(), 1);
    // Kept across a scan.
    library->store().refresh();
    library->store().waitForIdle();
    QVERIFY(library->store().snapshot().steamQueued.contains(key));
    // And named after a restart.
    library.reset();
    library = openLibrary();
    QTRY_COMPARE_WITH_TIMEOUT(library->steamWaiting().value(0).toMap().value("title").toString(),
                              QStringLiteral("Belmont (removed)"), 5000);

    steam->kill();
    steam->waitForFinished();
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).launchOptions, QStringLiteral("mangohud %command%"), 10000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);

    // Added back while still pending: the new game doesn't take the deleted folder along.
    makePrefix(home(QStringLiteral("q")));
    const QString second = add(*library, QStringLiteral("Richter"),
                               {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/q"}}).value("id").toString();
    const quint32 next = quint32(fileOf(*library, second).shortcut);
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, next).launchOptions.contains("STEAM_COMPAT"), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);
    const auto again = startFakeSteam(root);
    const QString prefix = library->uninstallChoices(second).value("prefix").toString();
    QCOMPARE(library->uninstallProtonGame(second, false, true, false, QStringLiteral("remove"), false, prefix)
                 .value("error").toString(), QString());
    QCOMPARE(library->addSteamShortcuts({QVariant(next)}), QString());
    const QString back = library->store().snapshot().content.games.keys().filter("richter").value(0);
    QVERIFY(!back.isEmpty());
    QCOMPARE(fileOf(*library, back).launchOptions, QString());
    again->kill();
    again->waitForFinished();
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, next).launchOptions, QString(), 10000);
}

void LibraryPrefixTest::copiesAWinePrefix()
{
    installFakeSteam();
    auto library = openLibrary();
    writeFile(home(QStringLiteral("lutris/drive_c/users/alice/save")), "saved");
    writeFile(home(QStringLiteral("lutris/system.reg")), "#arch=win64\n");
    QSignalSpy finished(library->prefixMove(), &PrefixMoveJob::finished);

    QCOMPARE(library->copyPrefix(QStringLiteral("~/lutris"), QStringLiteral("~/copies/hades")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(finished.size(), 1, 5000);
    QVERIFY(finished.first().first().toMap().value("ok").toBool());
    // The copy takes Proton's links; the original is as it was.
    QVERIFY(QFileInfo(home(QStringLiteral("copies/hades/pfx"))).isSymLink());
    QCOMPARE(readFile(home(QStringLiteral("copies/hades/drive_c/users/steamuser/save"))), QByteArray("saved"));
    QVERIFY(!QFileInfo::exists(home(QStringLiteral("lutris/pfx"))));
    QVERIFY(!QFileInfo(home(QStringLiteral("lutris/drive_c/users/steamuser"))).isSymLink());
    // A folder that holds a prefix is never copied over.
    QCOMPARE(library->copyPrefix(QStringLiteral("~/lutris"), QStringLiteral("~/copies/hades")),
             QStringLiteral("Choose an empty folder or an existing prefix"));
}

QTEST_GUILESS_MAIN(LibraryPrefixTest)

#include "library_prefix_test.moc"
