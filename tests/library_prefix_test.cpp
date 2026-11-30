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
    void uninstallLeavesAChosenFolder();
    void asksAboutTheOldPrefix();
    void movesAPrefix_data();
    void movesAPrefix();
    void aMoveThatCantBeWrittenGoesBack();
    void copiesAWinePrefix();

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

void LibraryPrefixTest::uninstallLeavesAChosenFolder()
{
    installFakeSteam();
    auto library = openLibrary();
    const QString id = add(*library, QStringLiteral("Belmont"),
                           {{"proton", "GE-Proton10-4"}, {"prefix_dir", "~/mine"}}).value("id").toString();
    writeFile(home(QStringLiteral("mine/pfx/drive_c/save")), "saved");
    QCOMPARE(library->uninstallChoices(id).value("prefix").toString(), QString());
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    QCOMPARE(library->uninstallProtonGame(id, false, true, false, QStringLiteral("keep"), false).value("error").toString(),
             QStringLiteral("Belmont's Wine prefix is in a folder you chose, which isn't deleted here"));
    QVERIFY(trashed.isEmpty());
    QVERIFY(QFileInfo::exists(home(QStringLiteral("mine/pfx/drive_c/save"))));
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
