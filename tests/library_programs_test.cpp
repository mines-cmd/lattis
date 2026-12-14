#include "flatpakid.h"
#include "installedapps.h"
#include "librarytestbase.h"

// The library tests on Proton and Linux games: shortcuts, adding programs, their install folders.
class LibraryProgramsTest : public LibraryTestBase
{
    Q_OBJECT

private slots:
    void protonGames();
    void protonEditing();
    void protonKeysElsewhere();
    void installingGame();
    void installingGameProblems();
    void installerElsewhere();
    void installFolderSetting();
    void linuxGamesInList();
    void linuxGameInstalledStates();
    void linuxGameKeys();
    void flatpakGames();
    void flatpakGameKeys();
    void flatpakAppIds_data();
    void flatpakAppIds();
    void installedApps();
    void appImageTitles_data();
    void appImageTitles();
    void pickedFlatpakLauncher();
    void oneGamePerFlatpak();
    void flatpakPresetsAndScope();
    void protonGamesNeedSteam();
    void addExistingShortcuts();
    void steamAndShortcutsReportNewGames();
    void addShortcutsReadOnly();
    void shortcutRestore();
    void shortcutFollowsBothSides();
    void shortcutQueuedWhileSteamRuns();
    void shortcutsReadOnly();
    void protonInstallDir();
    void addProgram();
    void addProgramRefused();
    void addProgramWhileSteamRuns();
    void addProgramReadOnly();
    void linuxInstallDir();
    void linuxProgramKind();
    void addLinuxProgram();
    void addLinuxProgramRefused();
    void addKeepsAGameFileOnDisk();
    void addLinuxProgramReadOnly();
    void protonArtToSteam();
};

void LibraryProgramsTest::protonGames()
{
    installFakeSteam();
    // Cave Story is the fake Steam's shortcut 2900000001, with play time and a last played.
    const QString folder = m_installs.home + QStringLiteral("/Games/Cave Story");
    writeFile(folder + QStringLiteral("/Doukutsu.exe"), QByteArray(1000, 'x'));
    writeFile(folder + QStringLiteral("/data/stage.pbm"), QByteArray(234, 'x'));
    writeFile(gamePath("proton-cave-story"), "title = \"Cave Story\"\nplatform = \"proton\"\n"
                                             "exe = \"~/Games/Cave Story/Doukutsu.exe\"\ninstall_dir = \"~/Games/Cave Story\"\n"
                                             "shortcut = 2900000001\nproton = \"GE-Proton10-4\"\n");
    // Uninstalled and kept: its program is still there, but it isn't installed.
    writeFile(gamePath("proton-kept"), "title = \"Kept\"\nplatform = \"proton\"\n"
                                       "exe = \"~/Games/Cave Story/Doukutsu.exe\"\nshortcut = 3000000000\n"
                                       "installed = false\n");
    auto library = openLibrary();
    QVERIFY2(library->problems().isEmpty(), qPrintable(library->problems().join(u'\n')));

    const Game *cave = library->game(QStringLiteral("proton-cave-story"));
    QVERIFY(cave);
    QVERIFY(cave->installed);
    QCOMPARE(cave->platformName, QStringLiteral("Proton"));
    QCOMPARE(cave->exe, folder + QStringLiteral("/Doukutsu.exe"));
    QCOMPARE(cave->installDir, folder);
    QCOMPARE(cave->sizeBytes, 1234);
    QCOMPARE(cave->shortcut, 2900000001u);
    QCOMPARE(cave->proton, QStringLiteral("GE-Proton10-4"));
    // Steam's, from the signed app ID's block and the shortcut.
    QCOMPARE(cave->playMinutes, 575);
    QCOMPARE(cave->lastPlayed, QDateTime::fromSecsSinceEpoch(1788000000));
    const QVariantMap row = library->gameAt(library->rowOfGame(QStringLiteral("proton-cave-story")));
    QVERIFY(row.value("installed").toBool());
    QVERIFY(!row.value("gameNotFound").toBool());

    // "Installed only" hides the one not found (the demo's Diablo IV) and the one kept.
    QCOMPARE(library->rowOfGame(QStringLiteral("proton-diablo-iv")), -1);
    QCOMPARE(library->rowOfGame(QStringLiteral("proton-kept")), -1);
    library->setInstalledOnly(false);
    const QVariantMap diablo = library->gameAt(library->rowOfGame(QStringLiteral("proton-diablo-iv")));
    QVERIFY(!diablo.value("installed").toBool());
    QVERIFY(diablo.value("gameNotFound").toBool());
    const QVariantMap kept = library->gameAt(library->rowOfGame(QStringLiteral("proton-kept")));
    QVERIFY(!kept.value("installed").toBool());
    QVERIFY(!kept.value("gameNotFound").toBool());
    QVERIFY(library->game(QStringLiteral("proton-kept"))->uninstalled);

    // The size is added up once: from the cache on the next start, and not again while the
    // folder is the same.
    library.reset();
    writeFile(folder + QStringLiteral("/data/save.dat"), QByteArray(100, 'x'));
    library = std::make_unique<Library>(m_data, m_cache);
    QCOMPARE(library->game(QStringLiteral("proton-cave-story"))->sizeBytes, 1234);
    library.reset();
    library = openLibrary();
    QCOMPARE(library->game(QStringLiteral("proton-cave-story"))->sizeBytes, 1234);
    // Another folder is added up.
    QCOMPARE(library->setGameValue(QStringLiteral("proton-cave-story"), QStringLiteral("install_dir"),
                                   QStringLiteral("~/Games/Cave Story/data")),
             QString());
    library->store().refresh();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QCOMPARE(library->game(QStringLiteral("proton-cave-story"))->sizeBytes, 334);

    // The program gone: "Game not found".
    QVERIFY(QFile::remove(folder + QStringLiteral("/Doukutsu.exe")));
    library->store().refresh();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QVERIFY(!library->game(QStringLiteral("proton-cave-story"))->installed);
    QVERIFY(!library->game(QStringLiteral("proton-cave-story"))->uninstalled);
}

void LibraryProgramsTest::protonEditing()
{
    installFakeSteam();
    const QString folder = m_installs.home + QStringLiteral("/Games/Cave Story");
    writeFile(folder + QStringLiteral("/Doukutsu.exe"), "x");
    writeFile(folder + QStringLiteral("/v2/Doukutsu.exe"), "x");
    writeFile(gamePath("proton-cave-story"), "title = \"Cave Story\"\nplatform = \"proton\"\n"
                                             "exe = \"~/Games/Cave Story/Doukutsu.exe\"\ninstall_dir = \"~/Games/Cave Story\"\n"
                                             "shortcut = 2900000001\nproton = \"GE-Proton10-4\"\n");
    writeFile(gamePath("proton-kept"), "title = \"Kept\"\nplatform = \"proton\"\n"
                                       "exe = \"~/Games/Cave Story/Doukutsu.exe\"\nshortcut = 3000000000\n"
                                       "installed = false\n");
    auto library = openLibrary();

    // The keys as written, the tools and presets for the Launch card, Steam's play time.
    const QVariantMap cave = library->gameForEditing(QStringLiteral("proton-cave-story"));
    QCOMPARE(cave.value("exe").toString(), QStringLiteral("~/Games/Cave Story/Doukutsu.exe"));
    QCOMPARE(cave.value("exePath").toString(), folder + QStringLiteral("/Doukutsu.exe"));
    QCOMPARE(cave.value("installDir").toString(), QStringLiteral("~/Games/Cave Story"));
    QCOMPARE(cave.value("installPath").toString(), folder);
    QCOMPARE(cave.value("startDir").toString(), QString());
    QCOMPARE(cave.value("proton").toString(), QStringLiteral("GE-Proton10-4"));
    QVERIFY(!cave.value("protonTools").toList().isEmpty());
    QCOMPARE(cave.value("playMinutes").toInt(), 575);
    QVERIFY(!cave.value("gameNotFound").toBool());
    QVERIFY(!cave.value("uninstalled").toBool());
    QVERIFY(library->gameForEditing(QStringLiteral("proton-diablo-iv")).value("gameNotFound").toBool());
    const QVariantMap kept = library->gameForEditing(QStringLiteral("proton-kept"));
    QVERIFY(kept.value("uninstalled").toBool());
    QVERIFY(!kept.value("gameNotFound").toBool());

    // What the editor saves: the program, a start folder, then back to the program's own.
    QCOMPARE(library->saveGame(QStringLiteral("proton-cave-story"),
                               {{QStringLiteral("exe"), QStringLiteral("~/Games/Cave Story/v2/Doukutsu.exe")},
                                {QStringLiteral("start_dir"), QStringLiteral("~/Games/Cave Story")}}),
             QString());
    QCoreApplication::processEvents();
    QByteArray file = readFile(gamePath("proton-cave-story"));
    QVERIFY(file.contains("exe = \"~/Games/Cave Story/v2/Doukutsu.exe\"\n"));
    QVERIFY(file.contains("start_dir = \"~/Games/Cave Story\"\n"));
    QCOMPARE(library->gameForEditing(QStringLiteral("proton-cave-story")).value("startDir").toString(),
             QStringLiteral("~/Games/Cave Story"));
    QCOMPARE(library->saveGame(QStringLiteral("proton-cave-story"), {{QStringLiteral("start_dir"), QVariant()}}), QString());
    QVERIFY(!readFile(gamePath("proton-cave-story")).contains("start_dir"));

    // Located again from the editor: installed = false goes.
    QCOMPARE(library->saveGame(QStringLiteral("proton-kept"),
                               {{QStringLiteral("exe"), QStringLiteral("~/Games/Cave Story/v2/Doukutsu.exe")},
                                {QStringLiteral("installed"), QVariant()}}),
             QString());
    file = readFile(gamePath("proton-kept"));
    QVERIFY(!file.contains("installed"));
    QVERIFY(!library->game(QStringLiteral("proton-kept"))->uninstalled);
}

void LibraryProgramsTest::protonKeysElsewhere()
{
    installFakeSteam();
    // Proton's keys on another platform, and play time on a Proton game.
    writeFile(gamePath("switch-pikmin-4"), readFile(gamePath("switch-pikmin-4"))
                                               + "exe = \"~/x.exe\"\nshortcut = 3000000000\ninstalled = false\n");
    writeFile(gamePath("proton-played"), "title = \"Played\"\nplatform = \"proton\"\nexe = \"~/x.exe\"\n"
                                         "shortcut = 3000000000\nplay_minutes = 60\n");
    writeFile(gamePath("proton-bare"), "title = \"Bare\"\nplatform = \"proton\"\n");
    auto library = openLibrary();
    QCOMPARE(library->problems(),
             (QStringList{
                 "library/games/proton-bare.toml: no exe; add exe = \"<the game's .exe>\"",
                 "library/games/proton-bare.toml: no shortcut; add it from Steam with Settings → Steam → "
                 "Add existing shortcuts",
                 "library/games/proton-played.toml: play_minutes and last_played are Steam's for a Proton game; ignored",
                 "library/games/switch-pikmin-4.toml: exe, installed are for Proton and Linux games; ignored",
                 "library/games/switch-pikmin-4.toml: shortcut is for Proton games; ignored",
             }));
    // Ignored: Pikmin is installed like before.
    QVERIFY(library->game(QStringLiteral("switch-pikmin-4"))->installed);
    QCOMPARE(library->game(QStringLiteral("proton-played"))->playMinutes, 0);
}

void LibraryProgramsTest::installingGame()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    writeFile(m_installs.home + QStringLiteral("/Downloads/setup_sky.exe"), "x");
    writeFile(m_installs.home + QStringLiteral("/Games/Sky/Sky.exe"), "x");
    // No exe: nothing to run yet. With one, as a hand edit may leave it, it is still installing and not synced.
    writeFile(gamePath("proton-sky"), "title = \"Sky\"\nplatform = \"proton\"\n"
                                      "installer = \"~/Downloads/setup_sky.exe\"\ninstall_state = \"installing\"\n"
                                      "install_dir = \"~/Games/Sky\"\nshortcut = 3999999999\nproton = \"proton_9\"\n");
    writeFile(gamePath("proton-sky-umu"), "title = \"Sky umu\"\nplatform = \"proton\"\nrun_with = \"umu\"\n"
                                          "installer = \"~/Downloads/setup_sky.exe\"\ninstall_state = \"installing\"\n"
                                          "shortcut = 3999999998\n");
    writeFile(gamePath("proton-sky-hand"), "title = \"Sky by hand\"\nplatform = \"proton\"\n"
                                           "exe = \"~/Games/Sky/Sky.exe\"\ninstaller = \"~/Downloads/setup_sky.exe\"\n"
                                           "install_state = \"installing\"\nshortcut = 3999999997\n");
    auto library = openLibrary();
    QVERIFY2(library->problems().isEmpty(), qPrintable(library->problems().join(u'\n')));

    const Game *sky = library->game(QStringLiteral("proton-sky"));
    QVERIFY(sky);
    QVERIFY(sky->installing);
    QVERIFY(!sky->installed);
    QCOMPARE(sky->installer, m_installs.home + QStringLiteral("/Downloads/setup_sky.exe"));
    QVERIFY(sky->exe.isEmpty());
    QCOMPARE(sky->shortcut, 3999999999u);
    // Whatever exe says, the file's state is the truth until a program is picked.
    const Game *hand = library->game(QStringLiteral("proton-sky-hand"));
    QVERIFY(hand->installing);
    QVERIFY(!hand->installed);
    QVERIFY(library->game(QStringLiteral("proton-sky-umu"))->installing);
    // The others are not installing.
    QVERIFY(!library->game(QStringLiteral("proton-diablo-iv"))->installing);

    // SteamSync leaves them alone: the demo's other Proton games get their shortcuts, these three don't.
    QTRY_COMPARE_WITH_TIMEOUT(shortcutsIn(vdf).size(), 5, 5000);
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    for (const SteamShortcut &s : shortcutsIn(vdf))
        QVERIFY2(s.appId < 3999999997u || s.appId > 3999999999u, qPrintable(s.name));
    QVERIFY(!pending(*library, QStringLiteral("proton-sky")));
    QVERIFY(!pending(*library, QStringLiteral("proton-sky-hand")));
    QVERIFY(readFile(gamePath("proton-sky")).contains("install_state = \"installing\"\n"));

    // Picked: the state goes and the game is an ordinary one, with its shortcut added under the kept app ID.
    QCOMPARE(library->saveGame(QStringLiteral("proton-sky"),
                               {{QStringLiteral("exe"), QStringLiteral("~/Games/Sky/Sky.exe")},
                                {QStringLiteral("install_state"), QVariant()}}),
             QString());
    QVERIFY(!readFile(gamePath("proton-sky")).contains("install_state"));
    QVERIFY(readFile(gamePath("proton-sky")).contains("installer = "));
    QVERIFY(!library->game(QStringLiteral("proton-sky"))->installing);
    QVERIFY(library->game(QStringLiteral("proton-sky"))->installed);
    QTRY_VERIFY_WITH_TIMEOUT(shortcutIn(vdf, 3999999999u).appId == 3999999999u, 5000);
}

void LibraryProgramsTest::installingGameProblems()
{
    installFakeSteam();
    writeFile(gamePath("proton-no-installer"), "title = \"No installer\"\nplatform = \"proton\"\n"
                                               "install_state = \"installing\"\nshortcut = 3999999999\n");
    writeFile(gamePath("proton-no-shortcut"), "title = \"No shortcut\"\nplatform = \"proton\"\n"
                                              "installer = \"~/setup.exe\"\ninstall_state = \"installing\"\n");
    writeFile(gamePath("proton-no-shortcut-umu"), "title = \"No shortcut umu\"\nplatform = \"proton\"\nrun_with = \"umu\"\n"
                                                  "installer = \"~/setup.exe\"\ninstall_state = \"installing\"\n");
    // Kept after the install: not installing, so exe and shortcut are asked for again.
    writeFile(gamePath("proton-kept"), "title = \"Kept\"\nplatform = \"proton\"\ninstaller = \"~/setup.exe\"\n");
    writeFile(gamePath("proton-badstate"), "title = \"Bad state\"\nplatform = \"proton\"\ninstall_state = \"done\"\n"
                                           "exe = \"~/x.exe\"\nshortcut = 3000000000\n");
    auto library = openLibrary();
    const QStringList problems = library->problems();
    const auto has = [&](const QString &text) { return problems.contains(text); };
    QVERIFY2(has("library/games/proton-no-installer.toml: install_state needs an installer; add installer = "
                 "\"<the installer's .exe>\""),
             qPrintable(problems.join(u'\n')));
    QVERIFY(has("library/games/proton-no-shortcut.toml: install_state needs a shortcut, the game's app ID"));
    QVERIFY(has("library/games/proton-no-shortcut-umu.toml: install_state needs a shortcut, the game's app ID"));
    QVERIFY(has("library/games/proton-kept.toml: no exe; add exe = \"<the game's .exe>\""));
    QVERIFY(has("library/games/proton-badstate.toml: install_state must be one of \"installing\""));
    // No "no exe" for an installing game.
    for (const QString &p : problems) {
        QVERIFY2(!(p.contains(QLatin1String("no exe")) && (p.contains(QLatin1String("no-installer"))
                                                           || p.contains(QLatin1String("no-shortcut")))),
                 qPrintable(p));
    }
    QVERIFY(!library->game(QStringLiteral("proton-badstate"))->installing);
}

void LibraryProgramsTest::installerElsewhere()
{
    writeFile(gamePath("switch-pikmin-4"), readFile(gamePath("switch-pikmin-4"))
                                               + "installer = \"~/setup.exe\"\ninstall_state = \"installing\"\n");
    auto library = openLibrary();
    QVERIFY(library->problems().contains(
        "library/games/switch-pikmin-4.toml: installer, install_state are for Proton games; ignored"));
    const Game *pikmin = library->game(QStringLiteral("switch-pikmin-4"));
    QVERIFY(!pikmin->installing);
    QVERIFY(pikmin->installer.isEmpty());
    QVERIFY(pikmin->installed);
}

void LibraryProgramsTest::installFolderSetting()
{
    auto library = openLibrary();
    // Unset: ~/Games. The folder needn't exist.
    QCOMPARE(library->store().installFolder(), m_installs.home + QStringLiteral("/Games"));
    QCOMPARE(library->setSteamValue(QStringLiteral("install_folder"), m_installs.home + QStringLiteral("/Windows games")),
             QString());
    QVERIFY(readFile(m_data + "/settings.toml").contains("install_folder = \"~/Windows games\""));
    QVERIFY(!QFileInfo::exists(m_installs.home + QStringLiteral("/Windows games")));
    QCOMPARE(library->store().installFolder(), m_installs.home + QStringLiteral("/Windows games"));
    // A relative path or a file is refused and nothing changes.
    QVERIFY(!library->setSteamValue(QStringLiteral("install_folder"), QStringLiteral("games")).isEmpty());
    writeFile(m_installs.home + QStringLiteral("/afile"), "x");
    QVERIFY(!library->setSteamValue(QStringLiteral("install_folder"), m_installs.home + QStringLiteral("/afile")).isEmpty());
    QVERIFY(readFile(m_data + "/settings.toml").contains("install_folder = \"~/Windows games\""));
    // Cleared: back to the default.
    QCOMPARE(library->setSteamValue(QStringLiteral("install_folder"), QString()), QString());
    QVERIFY(!readFile(m_data + "/settings.toml").contains("install_folder"));
    QCOMPARE(library->store().installFolder(), m_installs.home + QStringLiteral("/Games"));
}

void LibraryProgramsTest::linuxGamesInList()
{
    auto library = openLibrary();
    library->setInstalledOnly(false);
    QVERIFY2(library->problems().isEmpty(), qPrintable(library->problems().join(u'\n')));

    // SuperTuxKart: its program is a script in the data dir, so it's installed, with the
    // install folder added up, and its play time from its file.
    const Game *kart = library->game(QStringLiteral("linux-supertuxkart"));
    QVERIFY(kart);
    const QString folder = m_data + QStringLiteral("/linux-games/SuperTuxKart");
    QCOMPARE(kart->platformName, QStringLiteral("Linux"));
    QVERIFY(kart->installed);
    QVERIFY(!kart->uninstalled);
    QCOMPARE(kart->exe, folder + QStringLiteral("/run_game.sh"));
    QCOMPARE(kart->installDir, folder);
    QCOMPARE(kart->sizeBytes, QFileInfo(folder + QStringLiteral("/run_game.sh")).size());
    QCOMPARE(kart->playMinutes, 640);
    QCOMPARE(kart->lastPlayed, QDateTime::fromString(QStringLiteral("2026-09-20T21:14:00-03:00"), Qt::ISODate));
    QCOMPARE(kart->steamPlayMinutes, -1);

    // Factorio: its program isn't there ("Game not found"), and it isn't uninstalled.
    const Game *factorio = library->game(QStringLiteral("linux-factorio"));
    QVERIFY(factorio);
    QVERIFY(!factorio->installed);
    QVERIFY(!factorio->uninstalled);
    QCOMPARE(factorio->exe, m_installs.home + QStringLiteral("/Games/factorio/bin/x64/factorio"));
    QCOMPARE(factorio->installDir, m_installs.home + QStringLiteral("/Games/factorio"));
    QCOMPARE(factorio->sizeBytes, 0);
    QCOMPARE(factorio->playMinutes, 2310);

    // Installed later: the next scan finds it.
    const QString exe = m_installs.home + QStringLiteral("/Games/factorio/bin/x64/factorio");
    QVERIFY(QDir().mkpath(QFileInfo(exe).absolutePath()));
    writeFile(exe, "#!/bin/sh\n");
    QVERIFY(QFile::setPermissions(exe, QFile::permissions(exe) | QFile::ExeUser));
    library->store().refresh();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QVERIFY(library->game(QStringLiteral("linux-factorio"))->installed);
    QCOMPARE(library->game(QStringLiteral("linux-factorio"))->sizeBytes, 10);
}

void LibraryProgramsTest::linuxGameInstalledStates()
{
    // Not executable: not installed until it is.
    const QString exe = m_data + QStringLiteral("/linux-games/SuperTuxKart/run_game.sh");
    QVERIFY(QFile::setPermissions(exe, QFile::ReadOwner | QFile::WriteOwner));
    // Kept after Uninstall: not installed, whatever its program.
    writeFile(gamePath("linux-kept"), "title = \"Kept\"\nplatform = \"linux\"\n"
                                      "exe = \"linux-games/SuperTuxKart/run_game.sh\"\ninstalled = false\n");
    writeFile(gamePath("linux-bare"), "title = \"Bare\"\nplatform = \"linux\"\n");
    auto library = openLibrary();
    QVERIFY(!library->game(QStringLiteral("linux-supertuxkart"))->installed);
    QVERIFY(!library->game(QStringLiteral("linux-supertuxkart"))->uninstalled);
    QVERIFY(!library->game(QStringLiteral("linux-kept"))->installed);
    QVERIFY(library->game(QStringLiteral("linux-kept"))->uninstalled);
    QVERIFY(!library->game(QStringLiteral("linux-bare"))->installed);
    QCOMPARE(library->problems(),
             QStringList{"library/games/linux-bare.toml: no exe; add exe = \"<the game's program>\""});

    QVERIFY(QFile::setPermissions(exe, QFile::permissions(exe) | QFile::ExeOwner | QFile::ExeUser));
    library->store().refresh();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QVERIFY(library->game(QStringLiteral("linux-supertuxkart"))->installed);
    QVERIFY(!library->game(QStringLiteral("linux-kept"))->installed); // still kept
}

void LibraryProgramsTest::linuxGameKeys()
{
    // A Linux game takes launch_options; Proton's own keys are ignored, and so is
    // launch_options on a ROM game.
    writeFile(gamePath("linux-supertuxkart"),
              readFile(gamePath("linux-supertuxkart"))
                  + "launch_options = \"mangohud %command% --no-start-screen\"\nstart_dir = \"linux-games\"\n"
                    "proton = \"proton_experimental\"\nshortcut = 3000000000\nskip_steam_art = [\"hero\"]\n");
    writeFile(gamePath("switch-pikmin-4"),
              readFile(gamePath("switch-pikmin-4")) + "launch_options = \"%command%\"\n");
    auto library = openLibrary();
    QCOMPARE(library->problems(),
             (QStringList{
                 "library/games/linux-supertuxkart.toml: proton, skip_steam_art are for Steam and Proton games; ignored",
                 "library/games/linux-supertuxkart.toml: shortcut is for Proton games; ignored",
                 "library/games/switch-pikmin-4.toml: launch_options is for Steam, Proton and Linux games; ignored",
             }));
    const Game *kart = library->game(QStringLiteral("linux-supertuxkart"));
    QCOMPARE(kart->launchOptions, QStringLiteral("mangohud %command% --no-start-screen"));
    QCOMPARE(kart->proton, QString());
    QCOMPARE(kart->shortcut, 0u);
    QVERIFY(kart->installed);
    QCOMPARE(library->game(QStringLiteral("switch-pikmin-4"))->launchOptions, QString());
}

void LibraryProgramsTest::flatpakGames()
{
    const QString apps = m_installs.flatpakDirs.first();
    const QString app = apps + QStringLiteral("/net.sourceforge.ExtremeTuxRacer");
    // `installed = false` doesn't keep a Flatpak game out: only the app does.
    writeFile(gamePath("linux-extreme-tux-racer"), "title = \"Extreme Tux Racer\"\nplatform = \"linux\"\n"
                                                   "flatpak = \"net.sourceforge.ExtremeTuxRacer\"\ninstalled = false\n");
    auto library = openLibrary();
    QVERIFY2(library->problems().isEmpty(), qPrintable(library->problems().join(u'\n')));
    const auto game = [&] { return library->game(QStringLiteral("linux-extreme-tux-racer")); };
    QCOMPARE(game()->flatpak, QStringLiteral("net.sourceforge.ExtremeTuxRacer"));
    QCOMPARE(game()->exe, QString());
    QCOMPARE(game()->installDir, QString());
    QVERIFY(!game()->installed);
    QVERIFY(!game()->uninstalled);
    library->setInstalledOnly(false);
    const QVariantMap row = library->gameAt(library->rowOfGame(QStringLiteral("linux-extreme-tux-racer")));
    QVERIFY(!row.value("gameNotFound").toBool());
    QCOMPARE(row.value("flatpak").toString(), game()->flatpak);

    // Back by itself when the app is, and gone again with it. Flatpak ends both by touching .changed.
    const auto touch = [&] { writeFile(apps + QStringLiteral("/../.changed"), ""); };
    QVERIFY(QDir().mkpath(app + QStringLiteral("/current/active")));
    touch();
    QTRY_VERIFY_WITH_TIMEOUT(game() && game()->installed, 5000);
    QVERIFY(QDir(app).removeRecursively());
    touch();
    QTRY_VERIFY_WITH_TIMEOUT(game() && !game()->installed, 5000);
}

void LibraryProgramsTest::flatpakGameKeys()
{
    writeFile(gamePath("linux-both"), "title = \"Both\"\nplatform = \"linux\"\nflatpak = \"org.example.Game\"\n"
                                      "exe = \"linux-games/SuperTuxKart/run_game.sh\"\nstart_dir = \"linux-games\"\n"
                                      "install_dir = \"linux-games\"\n");
    writeFile(gamePath("linux-bad"), "title = \"Bad\"\nplatform = \"linux\"\nflatpak = \"../../etc\"\n");
    writeFile(gamePath("switch-pikmin-4"),
              readFile(gamePath("switch-pikmin-4")) + "flatpak = \"org.example.Game\"\n");
    // Would count as installed if the id went into a path unchecked.
    QVERIFY(QDir().mkpath(m_installs.flatpakDirs.first() + QStringLiteral("/../../etc/current")));
    auto library = openLibrary();
    QStringList problems = library->problems();
    problems.sort();
    QCOMPARE(problems,
             (QStringList{
                 "library/games/linux-bad.toml: flatpak \"../../etc\" isn't a Flatpak app id, like org.example.Game",
                 "library/games/linux-both.toml: exe, start_dir, install_dir are not used with flatpak; ignored",
                 "library/games/switch-pikmin-4.toml: flatpak is for Linux games; ignored",
             }));
    QCOMPARE(library->game(QStringLiteral("linux-both"))->exe, QString());
    QCOMPARE(library->game(QStringLiteral("linux-both"))->installDir, QString());
    QVERIFY(!library->game(QStringLiteral("linux-bad"))->installed);
    QCOMPARE(library->game(QStringLiteral("switch-pikmin-4"))->flatpak, QString());
}

void LibraryProgramsTest::flatpakAppIds_data()
{
    QTest::addColumn<QString>("id");
    QTest::addColumn<bool>("valid");
    QTest::newRow("plain") << "net.sourceforge.ExtremeTuxRacer" << true;
    QTest::newRow("dash in the last element") << "org.DolphinEmu.dolphin-emu" << true;
    QTest::newRow("underscore") << "org.azahar_emu.Azahar" << true;
    QTest::newRow("empty") << "" << false;
    QTest::newRow("two elements") << "org.Game" << false;
    QTest::newRow("dash before the last") << "org.my-team.Game" << false;
    QTest::newRow("digit first") << "org.0ad.Game" << false;
    QTest::newRow("option") << "--command=sh.a.b" << false;
    QTest::newRow("slash") << "org.example.Game/x" << false;
    QTest::newRow("empty element") << "org..Game" << false;
    QTest::newRow("trailing newline") << "org.example.Game\n" << false;
    QTest::newRow("too long") << "org.example." + QString(250, u'a') << false;
}

void LibraryProgramsTest::flatpakAppIds()
{
    QFETCH(QString, id);
    QFETCH(bool, valid);
    QCOMPARE(Flatpak::validAppId(id), valid);
}

// A Flatpak as an installation holds it; `apps` is the installation's `app` folder.
static void installFlatpak(const QString &apps, const QString &id, const QByteArray &entry)
{
    QDir().mkpath(apps + u'/' + id + QStringLiteral("/current/active"));
    writeFile(apps + QStringLiteral("/../exports/share/applications/") + id + QStringLiteral(".desktop"),
              "[Desktop Entry]\n" + entry);
}

void LibraryProgramsTest::installedApps()
{
    const QString user = m_installs.flatpakDirs.first();
    const QString system = m_dir->filePath(QStringLiteral("flatpak-system/app"));
    m_installs.flatpakDirs << system;
    m_installs.menuDirs = {m_installs.home + QStringLiteral("/.local/share/applications")};
    m_installs.applicationsDirs = {m_installs.home + QStringLiteral("/Applications")};

    installFlatpak(system, "net.sourceforge.ExtremeTuxRacer", "Name=Extreme Tux Racer\nCategories=Game;ArcadeGame;\n");
    installFlatpak(system, "org.DolphinEmu.dolphin-emu", "Name=Dolphin\nCategories=Game;Emulator;\n");
    installFlatpak(system, "org.videolan.VLC", "Name=VLC\nCategories=AudioVideo;\n");
    writeFile(system + QStringLiteral("/../exports/share/applications/org.videolan.VLC-opencda.desktop"),
              "[Desktop Entry]\nName=VLC CD\n");
    installFlatpak(system, "org.example.Hidden", "Name=Hidden\nNoDisplay=true\n");
    installFlatpak(system, "org.example.Lattis", "Name=Lattis\nCategories=Game;\n");
    installFlatpak(system, "org.example.Twice", "Name=Twice, system\n");
    installFlatpak(user, "org.example.Twice", "Name=Twice\n");

    // Not executable, so none of them could have been run to read it.
    QByteArray appImage = elf(2, 62);
    appImage.replace(8, 3, "AI\x02");
    const QString folder = m_installs.applicationsDirs.first();
    for (const QString &name : {QStringLiteral("SuperTuxKart-1.4-x86_64.AppImage"),
                                QStringLiteral("veloren-nightly.AppImage"), QStringLiteral("Obsidian-1.7.7.AppImage"),
                                QStringLiteral("pcsx2-v2.0.AppImage"), QStringLiteral("Lattis-0.1.0-x86_64.AppImage")})
        writeFile(folder + u'/' + name, appImage);
    writeFile(folder + QStringLiteral("/notes.AppImage"), "#!/bin/sh\n");
    const auto entry = [&](const QString &file, const QString &name, const QString &program, const QString &category) {
        writeFile(m_installs.menuDirs.first() + u'/' + file,
                  QStringLiteral("[Desktop Entry]\nName=%1\nExec=env A=1 \"%2\" %U\nCategories=%3;\n")
                      .arg(name, program, category).toUtf8());
    };
    entry("stk.desktop", "SuperTuxKart", folder + QStringLiteral("/SuperTuxKart-1.4-x86_64.AppImage"), "Game");
    entry("obsidian.desktop", "Obsidian", folder + QStringLiteral("/Obsidian-1.7.7.AppImage"), "Office");
    entry("gone.desktop", "Gone", folder + QStringLiteral("/Gone.AppImage"), "Game");

    auto library = openLibrary();
    QStringList titles;
    QStringList games;
    const QVariantList apps = library->installedApps();
    for (const QVariant &value : apps) {
        const QVariantMap app = value.toMap();
        titles << app.value("title").toString();
        if (app.value("game").toBool())
            games << titles.last();
    }
    QCOMPARE(titles, (QStringList{"Dolphin", "Extreme Tux Racer", "Obsidian", "Pcsx2", "SuperTuxKart", "Twice",
                                  "Veloren", "VLC"}));
    QCOMPARE(games, (QStringList{"Extreme Tux Racer", "SuperTuxKart", "Veloren"}));
    QCOMPARE(apps.at(1).toMap().value("kind").toString(), QStringLiteral("flatpak"));
    QCOMPARE(apps.at(1).toMap().value("detail").toString(), QStringLiteral("net.sourceforge.ExtremeTuxRacer"));
    QCOMPARE(apps.at(4).toMap().value("kind").toString(), QStringLiteral("appimage"));
    QCOMPARE(apps.at(4).toMap().value("detail").toString(),
             QStringLiteral("~/Applications/SuperTuxKart-1.4-x86_64.AppImage"));
}

void LibraryProgramsTest::flatpakPresetsAndScope()
{
    const QString user = m_installs.flatpakDirs.first();
    const QString system = m_dir->filePath(QStringLiteral("flatpak-system/app"));
    m_installs.flatpakDirs << system;
    const QString id = QStringLiteral("org.example.Racer");
    installFlatpak(system, id, "Name=Racer\n");
    writeFile(m_data + "/settings.toml", "[steam]\nenabled = false\ndefault_presets = [\"mangohud\", \"gamemode\", \"vars\"]\n"
                                         "[steam.presets.hud]\nname = \"Hud\"\nwrapper = [\"gamescope\", \"--\"]\n"
                                         "[steam.presets.vars]\nname = \"Vars\"\nenv = { A = \"1\" }\n");
    writeFile(gamePath("linux-racer"), "title = \"Racer\"\nplatform = \"linux\"\nflatpak = \"org.example.Racer\"\n");

    auto library = openLibrary();
    const auto ids = [](const QVariant &presets) {
        QStringList out;
        for (const QVariant &p : presets.toList())
            out << p.toMap().value("id").toString();
        out.sort();
        return out;
    };
    const QVariantMap pick = library->inspectFlatpak(id);
    QCOMPARE(ids(pick.value("steamPresets")), (QStringList{"gamemode", "vars"}));
    QCOMPARE(pick.value("launchOptions").toString(), QStringLiteral("A=1 gamemoderun %command%"));
    const QString game = QStringLiteral("linux-racer");
    QCOMPARE(ids(library->gameForEditing(game).value("steamPresets")), (QStringList{"gamemode", "vars"}));

    QCOMPARE(library->gameForEditing(game).value("flatpakScope").toString(), QStringLiteral("system"));
    installFlatpak(user, id, "Name=Racer\n");
    QCOMPARE(library->flatpakScope(id), QStringLiteral("user"));
    QVERIFY(library->uninstallChoices(game).value("systemToo").toBool());
    QVERIFY(QDir(system + u'/' + id).removeRecursively());
    QVERIFY(!library->uninstallChoices(game).value("systemToo").toBool());
    QVERIFY(QDir(user + u'/' + id).removeRecursively());
    QCOMPARE(library->flatpakScope(id), QString());
}

void LibraryProgramsTest::appImageTitles_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<QString>("title");
    QTest::newRow("version and arch") << "SuperTuxKart-1.4-x86_64.AppImage" << "SuperTuxKart";
    QTest::newRow("nightly") << "veloren-nightly.AppImage" << "Veloren";
    QTest::newRow("words") << "Prism_Launcher-Linux-x86_64.AppImage" << "Prism Launcher";
    QTest::newRow("plain") << "OpenRCT2.AppImage" << "OpenRCT2";
}

void LibraryProgramsTest::appImageTitles()
{
    QFETCH(QString, file);
    QFETCH(QString, title);
    QCOMPARE(InstalledApps::appImageTitle(file), title);
}

void LibraryProgramsTest::pickedFlatpakLauncher()
{
    const QString apps = m_installs.flatpakDirs.first();
    const QString id = QStringLiteral("net.sourceforge.ExtremeTuxRacer");
    installFlatpak(apps, id, "Name=Extreme Tux Racer\nCategories=Game;\n");
    const QString target = apps + u'/' + id + QStringLiteral("/current/active/export/bin/") + id;
    writeFile(target, "#!/bin/sh\n");
    const QString exported = apps + QStringLiteral("/../exports/bin/") + id;
    QVERIFY(QDir().mkpath(QFileInfo(exported).path()));
    QVERIFY(QFile::link(target, exported));

    auto library = openLibrary();
    for (const QString &file : {exported, target}) {
        const QVariantMap pick = library->inspectRom(file);
        QCOMPARE(pick.value("flatpak").toString(), id);
        QCOMPARE(pick.value("title").toString(), QStringLiteral("Extreme Tux Racer"));
        QCOMPARE(pick.value("platforms").toStringList(), QStringList{"linux"});
        QCOMPARE(pick.value("installDir").toString(), QString());
    }
}

void LibraryProgramsTest::oneGamePerFlatpak()
{
    const QString apps = m_installs.flatpakDirs.first();
    installFlatpak(apps, "org.example.Game", "Name=Game\nCategories=Game;\n");
    auto library = openLibrary();
    const QVariantMap values{{"flatpak", "org.example.Game"}, {"exe", "/bin/true"}};
    const QString id = library->addGame(QString(), "linux", "Game", values, {}).value("id").toString();
    QCOMPARE(id, QStringLiteral("linux-game"));
    QCOMPARE(library->game(id)->flatpak, QStringLiteral("org.example.Game"));
    QCOMPARE(library->game(id)->exe, QString());
    QCOMPARE(library->installedApps().first().toMap().value("existing").toString(), id);
    QCOMPARE(library->addGame(QString(), "linux", "Another", values, {}).value("id").toString(), id);
    QVERIFY(!QFile::exists(gamePath("linux-another")));

    // Added by its launcher script before Flatpak games: the same app.
    writeFile(gamePath("linux-old"), "title = \"Old\"\nplatform = \"linux\"\nexe = \""
                                         + QDir::cleanPath(apps + QStringLiteral("/../exports/bin/org.example.Old")).toUtf8() + "\"\n");
    library = openLibrary();
    QCOMPARE(library->store().gameWithFlatpak("org.example.Old"), QStringLiteral("linux-old"));
}

void LibraryProgramsTest::protonGamesNeedSteam()
{
    // Steam off: a problem, once for all of them.
    writeFile(m_data + QStringLiteral("/settings.toml"), "[steam]\nenabled = false\n");
    auto library = openLibrary();
    QCOMPARE(library->problems(),
             QStringList{"library/games/proton-diablo-iv.toml (and 1 more game(s)): Proton games need Steam, and "
                         "the Steam import is off in settings.toml"});
    library.reset();
    // Not found.
    writeFile(m_data + QStringLiteral("/settings.toml"), "");
    library = openLibrary();
    QCOMPARE(library->problems(),
             QStringList{"library/games/proton-diablo-iv.toml (and 1 more game(s)): Proton games need Steam, which "
                         "isn't found"});
}

void LibraryProgramsTest::addExistingShortcuts()
{
    const QString root = installFakeSteam();
    // The demo's Proton games aren't this Steam's shortcuts: they'd be added to it.
    QFile::remove(gamePath("proton-diablo-iv"));
    QFile::remove(gamePath("proton-final-fantasy-xiv-online"));
    auto library = openLibrary();
    QCOMPARE(library->steam().value("shortcuts").toInt(), 3);
    QCOMPARE(library->steam().value("shortcutsInLibrary").toInt(), 0);

    // Every shortcut, checked when Steam runs it with a compatibility tool.
    const QVariantList shortcuts = library->steamShortcuts();
    QCOMPARE(shortcuts.size(), 3);
    const QVariantMap cave = shortcuts.at(0).toMap();
    QCOMPARE(cave.value("appId").toLongLong(), 2900000001);
    QCOMPARE(cave.value("name").toString(), QStringLiteral("Cave Story"));
    QCOMPARE(cave.value("target").toString(), QStringLiteral("/home/user/Games/Cave Story/Doukutsu.exe"));
    QCOMPARE(cave.value("tool").toString(), QStringLiteral("GE-Proton10-4"));
    QVERIFY(cave.value("checked").toBool());
    QVERIFY(cave.value("art").toString().endsWith(QStringLiteral("/grid/2900000001_hero.png")));
    const QVariantMap smash = shortcuts.at(2).toMap();
    QVERIFY(!smash.value("checked").toBool());
    QVERIFY(smash.value("tool").toString().isEmpty());
    QCOMPARE(smash.value("target").toString(), QStringLiteral("/home/user/AppImages/ryujinx.appimage --fullscreen "
                                                              "\"/home/user/Games/switch/Smash.nsp\""));
    QVERIFY(!shortcuts.at(1).toMap().value("checked").toBool());

    // Added: a game file each, keeping the shortcut's app ID and values.
    QCOMPARE(library->addSteamShortcuts({qint64(2900000001), qint64(3300000003)}), QString());
    const QByteArray today = QDate::currentDate().toString(Qt::ISODate).toUtf8();
    QCOMPARE(readFile(gamePath("proton-cave-story")),
             "title = \"Cave Story\"\nplatform = \"proton\"\nadded = " + today
                 + "\nlaunch_options = \" mangohud %command%\"\nproton = \"GE-Proton10-4\"\n"
                   "exe = \"/home/user/Games/Cave Story/Doukutsu.exe\"\ninstall_dir = \"/home/user/Games/Cave Story\"\n"
                   "shortcut = 2900000001\n");
    // The arguments inside Steam's exe stay in Steam; the game file has the program.
    QCOMPARE(readFile(gamePath("proton-super-smash-bros-ultimate")),
             "title = \"Super Smash Bros. Ultimate\"\nplatform = \"proton\"\nadded = " + today
                 + "\nexe = \"/home/user/AppImages/ryujinx.appimage\"\ninstall_dir = \"/home/user/AppImages\"\n"
                   "shortcut = 3300000003\n");
    QVERIFY(readFile(m_data + QStringLiteral("/library/platforms.toml")).contains("id = \"proton\""));

    // Recorded as they are in Steam, so nothing waits for Steam.
    const QString record = SteamSync::recordPath(m_state, AppPaths::dataDirKey(m_data));
    QStringList warnings;
    const SteamSync::Record r = SteamSync::readRecord(record, libraryId(), QString(), &warnings);
    QVERIFY(warnings.isEmpty());
    QCOMPARE(r.shortcuts.value(2900000001),
             (SteamSync::ShortcutRecord{QStringLiteral("Cave Story"), QStringLiteral("/home/user/Games/Cave Story/Doukutsu.exe"),
                                        QStringLiteral("/home/user/Games/Cave Story/"),
                                        QStringLiteral(" mangohud %command%"), QStringLiteral("GE-Proton10-4")}));
    QVERIFY(r.shortcuts.contains(3300000003));
    QVERIFY(!r.shortcuts.contains(3100000002));
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QVERIFY(library->store().snapshot().steamQueued.isEmpty());
    QVERIFY(library->problems().isEmpty());

    // The next scan copied Cave Story's grid art; its play time is Steam's.
    QVERIFY(QFileInfo::exists(m_data + QStringLiteral("/art/proton-cave-story/hero.png")));
    QCOMPARE(library->game(QStringLiteral("proton-cave-story"))->playMinutes, 575);
    QCOMPARE(library->steam().value("shortcutsInLibrary").toInt(), 2);
    // Only the one left to add is offered; adding one twice does nothing.
    QCOMPARE(library->steamShortcuts().size(), 1);
    QCOMPARE(library->addSteamShortcuts({qint64(2900000001)}), QString());
    QVERIFY(!QFileInfo::exists(gamePath("proton-cave-story-2")));

    // Steam's own files are only read.
    QCOMPARE(readFile(root + QStringLiteral("/userdata/39734273/config/shortcuts.vdf")),
             readFile(QStringLiteral(STEAM_DATA_DIR "/userdata/39734273/config/shortcuts.vdf")));
    QCOMPARE(readFile(root + QStringLiteral("/config/config.vdf")),
             readFile(QStringLiteral(STEAM_DATA_DIR "/config/config.vdf")));
}

void LibraryProgramsTest::steamAndShortcutsReportNewGames()
{
    const QString root = installFakeSteam();
    QFile::remove(gamePath("proton-diablo-iv"));
    QFile::remove(gamePath("proton-final-fantasy-xiv-online"));
    const QString manifest = root + QStringLiteral("/steamapps/appmanifest_2231450.acf");
    const QByteArray pizzaTower = readFile(manifest);
    QVERIFY(QFile::remove(manifest));
    auto library = openLibrary();
    QSignalSpy added(&library->store(), &LibraryStore::gamesAdded);
    const auto scan = [&] {
        library->store().waitForIdle();
        QCoreApplication::processEvents();
    };

    // A game Steam installs.
    writeFile(manifest, pizzaTower);
    library->store().refresh();
    scan();
    QCOMPARE(added.size(), 1);
    QCOMPARE(added.takeFirst().first().toStringList(), QStringList{"steam-2231450"});

    // Shortcuts brought in: reported by the scan that follows, which copies their grid art.
    QCOMPARE(library->addSteamShortcuts({qint64(2900000001)}), QString());
    QCOMPARE(added.size(), 0);
    scan(); // outdated by the batch, so scanned again
    QTRY_COMPARE_WITH_TIMEOUT(added.size(), 1, 5000);
    QCOMPARE(added.takeFirst().first().toStringList(), QStringList{"proton-cave-story"});
    QVERIFY(library->game(QStringLiteral("proton-cave-story"))->heroUrl.isValid());

    // "+" with an .exe isn't: the editor has its lookup.
    const QString exe = m_installs.home + QStringLiteral("/Games/Hollow Knight/hollow_knight.exe");
    writeFile(exe, "MZ");
    const QVariantMap knight = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"), {}, {});
    QCOMPARE(knight.value("error").toString(), QString());
    scan();
    QTRY_VERIFY_WITH_TIMEOUT(!library->store().scanning(), 5000);
    QCOMPARE(added.size(), 0);
}

void LibraryProgramsTest::addShortcutsReadOnly()
{
    installFakeSteam();
    writeFile(m_data + QStringLiteral("/library/library.toml"), "version = 99\n");
    auto library = openLibrary();
    QVERIFY(library->readOnly());
    QCOMPARE(library->steamShortcuts().size(), 3);
    QVERIFY(!library->addSteamShortcuts({qint64(2900000001)}).isEmpty());
    QVERIFY(!QFileInfo::exists(gamePath("proton-cave-story")));
    QVERIFY(!QFileInfo::exists(SteamSync::recordPath(m_state, AppPaths::dataDirKey(m_data))));
    QVERIFY(!QFileInfo::exists(m_data + QStringLiteral("/art/proton-cave-story")));
}

void LibraryProgramsTest::shortcutRestore()
{
    // A data dir restored with a new state dir and Steam closed: the demo's Proton games
    // aren't this Steam's shortcuts, so the first scan adds them, keeping their app IDs.
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    const QByteArray before = readFile(vdf);
    auto library = openLibrary();
    QTRY_COMPARE_WITH_TIMEOUT(shortcutsIn(vdf).size(), 5, 5000);
    QTRY_VERIFY_WITH_TIMEOUT(!pending(*library, QStringLiteral("proton-diablo-iv")), 5000);
    QVERIFY(!pending(*library, QStringLiteral("proton-final-fantasy-xiv-online")));

    // The three that were there keep their bytes.
    const BinaryVdf::Document old = BinaryVdf::parse(before);
    const BinaryVdf::Document now = BinaryVdf::parse(readFile(vdf));
    for (qsizetype i = 0; i < 3; ++i)
        QCOMPARE(now.root.child("shortcuts")->children.at(i), old.root.child("shortcuts")->children.at(i));

    // The game files' values, paths absolute, StartDir as Steam writes it.
    const SteamShortcut ffxiv = shortcutIn(vdf, 2458135266u);
    QCOMPARE(ffxiv.name, QStringLiteral("Final Fantasy XIV Online"));
    QCOMPARE(ffxiv.exe, m_data + QStringLiteral("/pc-games/Final Fantasy XIV Online/boot/ffxivboot.exe"));
    QCOMPARE(ffxiv.startDir, m_data + QStringLiteral("/pc-games/Final Fantasy XIV Online/boot/"));
    const SteamShortcut diablo = shortcutIn(vdf, 3110441846u);
    QCOMPARE(diablo.exe, m_installs.home + QStringLiteral("/Games/Diablo IV/Diablo IV Launcher.exe"));
    QCOMPARE(diablo.launchOptions, QStringLiteral("mangohud %command%"));
    // Their Proton versions follow them into config.vdf.
    const Vdf::Document config = Vdf::parse(readFile(root + QStringLiteral("/config/config.vdf")));
    const QStringList mapping = {QStringLiteral("InstallConfigStore"), QStringLiteral("Software"), QStringLiteral("Valve"),
                                 QStringLiteral("Steam"), QStringLiteral("CompatToolMapping")};
    for (const QString &id : {QStringLiteral("2458135266"), QStringLiteral("3110441846")})
        QCOMPARE(config.root.find(mapping + QStringList{id, QStringLiteral("name")})->value, QStringLiteral("proton_experimental"));

    QStringList warnings;
    const SteamSync::Record record =
        SteamSync::readRecord(SteamSync::recordPath(m_state, AppPaths::dataDirKey(m_data)), libraryId(), QString(), &warnings);
    QCOMPARE(record.shortcuts.value(2458135266).proton, QStringLiteral("proton_experimental"));
    QCOMPARE(record.shortcuts.value(3110441846).launchOptions, QStringLiteral("mangohud %command%"));
    QCOMPARE(readFile(m_state + QStringLiteral("/steam-backup") + kShortcutsVdf), before);
}

void LibraryProgramsTest::shortcutFollowsBothSides()
{
    const QString root = installFakeSteam();
    QFile::remove(gamePath("proton-diablo-iv"));
    QFile::remove(gamePath("proton-final-fantasy-xiv-online"));
    const QString vdf = root + kShortcutsVdf;
    auto library = openLibrary();
    QCOMPARE(library->addSteamShortcuts({qint64(2900000001)}), QString());
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    const QString cave = QStringLiteral("proton-cave-story");
    QVERIFY(!pending(*library, cave));

    // Changed here with Steam closed: written into its shortcut and config.vdf right away.
    QCOMPARE(library->setGameValue(cave, QStringLiteral("title"), QStringLiteral("Doukutsu Monogatari")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, 2900000001u).name, QStringLiteral("Doukutsu Monogatari"), 5000);
    QCOMPARE(library->setGameValue(cave, QStringLiteral("proton"), QStringLiteral("proton_9")), QString());
    QTRY_VERIFY_WITH_TIMEOUT(readFile(root + QStringLiteral("/config/config.vdf"))
                                 .contains("\"2900000001\"\n\t\t\t\t\t{\n\t\t\t\t\t\t\"name\"\t\t\"proton_9\""),
                             5000);
    QTRY_VERIFY_WITH_TIMEOUT(!pending(*library, cave), 5000);
    // The other shortcuts are as they were.
    QCOMPARE(shortcutIn(vdf, 3100000002u).name, QStringLiteral("Monster Hunter 4 Ultimate"));

    // Changed in Steam: copied into the game file.
    editShortcuts(vdf, [](BinaryVdf::Node *root) {
        SteamShortcut s = SteamShortcuts::read(*root).at(0);
        s.launchOptions = QStringLiteral("gamemoderun %command%");
        QVERIFY(SteamShortcuts::update(root, s));
    });
    QTRY_VERIFY_WITH_TIMEOUT(readFile(gamePath(cave)).contains("launch_options = \"gamemoderun %command%\"\n"), 5000);
    QVERIFY(!pending(*library, cave));

    // Deleted in Steam: not installed, and not added back.
    editShortcuts(vdf, [](BinaryVdf::Node *root) { QVERIFY(SteamShortcuts::remove(root, 2900000001u)); });
    QTRY_VERIFY_WITH_TIMEOUT(readFile(gamePath(cave)).contains("installed = false\n"), 5000);
    QTest::qWait(300);
    QCOMPARE(shortcutsIn(vdf).size(), 2);
    QVERIFY(!pending(*library, cave));
    QVERIFY(!library->game(cave)->installed);

    // Located again: its shortcut comes back with the same app ID.
    QCOMPARE(library->locateProgram(cave, m_data + QStringLiteral("/pc-games/Final Fantasy XIV Online/boot/ffxivboot.exe")),
             QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutsIn(vdf).size(), 3, 5000);
    QCOMPARE(shortcutIn(vdf, 2900000001u).name, QStringLiteral("Doukutsu Monogatari"));
}

void LibraryProgramsTest::shortcutQueuedWhileSteamRuns()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    const QByteArray before = readFile(vdf);
    const auto steam = startFakeSteam(root);
    auto library = openLibrary();
    const QString ffxiv = QStringLiteral("proton-final-fantasy-xiv-online");

    // New to this Steam while it runs: queued to be added, shortcuts.vdf untouched.
    QTRY_VERIFY_WITH_TIMEOUT(pending(*library, ffxiv), 5000);
    QVERIFY(library->gameAt(library->rowOfGame(ffxiv)).value("shortcutQueued").toBool());
    QVariantMap entry;
    for (const QVariant &g : library->steam().value("queue").toList()) {
        if (g.toMap().value("id") == ffxiv)
            entry = g.toMap();
    }
    const QVariantMap change = entry.value("changes").toList().value(0).toMap();
    QCOMPARE(change.value("name").toString(), QStringLiteral("Shortcut"));
    QCOMPARE(change.value("to").toString(), QStringLiteral("Added"));
    QCOMPARE(readFile(vdf), before);

    // Steam closes: added.
    steam->kill();
    steam->waitForFinished();
    QTRY_VERIFY_WITH_TIMEOUT(!pending(*library, ffxiv), 5000);
    QCOMPARE(shortcutIn(vdf, 2458135266u).name, QStringLiteral("Final Fantasy XIV Online"));
    QVERIFY(!library->gameAt(library->rowOfGame(ffxiv)).value("shortcutQueued").toBool());
}

void LibraryProgramsTest::shortcutsReadOnly()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    const QByteArray before = readFile(vdf);
    const QString grid = root + QStringLiteral("/userdata/39734273/config/grid");
    const QStringList gridBefore = QDir(grid).entryList(QDir::Files | QDir::Hidden);
    // A demo Proton game with art Steam has none of.
    QImage hero(64, 32, QImage::Format_RGB32);
    hero.fill(Qt::red);
    QDir().mkpath(m_data + QStringLiteral("/art/proton-diablo-iv"));
    QVERIFY(hero.save(m_data + QStringLiteral("/art/proton-diablo-iv/hero.png")));
    writeFile(m_data + QStringLiteral("/library/library.toml"), "version = 99\n");
    auto library = openLibrary();
    QVERIFY(library->readOnly());
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QTest::qWait(300);
    QCOMPARE(readFile(vdf), before);
    // No grid files either.
    QCOMPARE(QDir(grid).entryList(QDir::Files | QDir::Hidden), gridBefore);
}

void LibraryProgramsTest::protonInstallDir()
{
    const QString home = QStringLiteral("/home/user");
    QCOMPARE(::protonInstallDir(QStringLiteral("/home/user/Games/Mortal Shell II/MortalShell2.exe"), home),
             QStringLiteral("/home/user/Games/Mortal Shell II"));
    QCOMPARE(::protonInstallDir(QStringLiteral("/home/user/Games/Hades/Binaries/Win64/Hades.exe"), home),
             QStringLiteral("/home/user/Games/Hades"));
    QCOMPARE(::protonInstallDir(QStringLiteral("/mnt/g/Celeste/game/bin/x64/start.exe"), home),
             QStringLiteral("/mnt/g/Celeste"));
    // Never up to the home folder or /.
    QCOMPARE(::protonInstallDir(QStringLiteral("/home/user/bin/tool.exe"), home), QStringLiteral("/home/user/bin"));
    QCOMPARE(::protonInstallDir(QStringLiteral("/bin/tool.exe"), home), QStringLiteral("/bin"));
}

void LibraryProgramsTest::addProgram()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    writeFile(m_data + QStringLiteral("/settings.toml"), "[steam]\ndefault_presets = [\"mangohud\"]\n");
    const QString exe = m_installs.home + QStringLiteral("/Games/Hollow Knight/Binaries/Win64/hollow_knight.exe");
    writeFile(exe, "MZ");
    auto library = openLibrary();
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000); // the demo's shortcuts added
    QVERIFY(library->romNameFilters().contains(QStringLiteral("Windows programs (*.exe *.EXE)")));
    QVERIFY(library->romNameFilters().first().contains(QStringLiteral("*.exe")));

    // A Proton game: titled after the folder above the generic ones, with the new games' defaults.
    const QVariantMap pick = library->inspectRom(QUrl::fromLocalFile(exe).toString());
    QVERIFY(pick.value("proton").toBool());
    QCOMPARE(pick.value("platforms").toStringList(), QStringList{"proton"});
    QCOMPARE(pick.value("title").toString(), QStringLiteral("Hollow Knight"));
    QCOMPARE(pick.value("installDir").toString(), m_installs.home + QStringLiteral("/Games/Hollow Knight"));
    QCOMPARE(pick.value("problem").toString(), QString());
    QCOMPARE(pick.value("existing").toString(), QString());
    QCOMPARE(pick.value("shortcut").toLongLong(), 0);
    QCOMPARE(pick.value("protonVersion").toString(), QStringLiteral("proton_experimental")); // Steam's for other titles
    QCOMPARE(pick.value("launchOptions").toString(), QStringLiteral("mangohud %command%"));
    QVERIFY(!pick.value("protonTools").toList().isEmpty());

    // Added: a game file with a new shortcut, which goes into Steam right away (it's closed).
    const QVariantMap added = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"),
                                               {{"launch_options", "mangohud %command%"}, {"proton", "GE-Proton10-4"}}, {});
    QCOMPARE(added.value("error").toString(), QString());
    const QString id = added.value("id").toString();
    QCOMPARE(id, QStringLiteral("proton-hollow-knight"));
    const GameFile file = library->store().snapshot().content.games.value(id);
    QVERIFY(file.shortcut > 0);
    QCOMPARE(quint32(file.shortcut), SteamShortcuts::newAppId(SteamShortcuts::exeField(exe), QStringLiteral("Hollow Knight"), {}));
    const QByteArray today = QDate::currentDate().toString(Qt::ISODate).toUtf8();
    QCOMPARE(readFile(gamePath(id)),
             "title = \"Hollow Knight\"\nplatform = \"proton\"\nadded = " + today
                 + "\nlaunch_options = \"mangohud %command%\"\nproton = \"GE-Proton10-4\"\n"
                   "exe = \"~/Games/Hollow Knight/Binaries/Win64/hollow_knight.exe\"\n"
                   "install_dir = \"~/Games/Hollow Knight\"\nshortcut = "
                 + QByteArray::number(file.shortcut) + "\n");
    QTRY_VERIFY_WITH_TIMEOUT(!pending(*library, id), 5000);
    const SteamShortcut s = shortcutIn(vdf, quint32(file.shortcut));
    QCOMPARE(s.name, QStringLiteral("Hollow Knight"));
    QCOMPARE(s.exe, exe);
    QCOMPARE(s.launchOptions, QStringLiteral("mangohud %command%"));
    QVERIFY(readFile(root + QStringLiteral("/config/config.vdf")).contains(QByteArray::number(file.shortcut)));
    QVERIFY(library->game(id)->installed);

    // Picked again: it's that game.
    QCOMPARE(library->inspectRom(exe).value("existing").toString(), id);
    const QVariantMap again = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"), {}, {});
    QVERIFY(again.value("existing").toBool());
    QCOMPARE(again.value("id").toString(), id);
    QVERIFY(!QFileInfo::exists(gamePath("proton-hollow-knight-2")));

    // An install folder chosen in the dialog, written like the app writes paths.
    const QString other = m_installs.home + QStringLiteral("/Games/Celeste/game/bin/x64/Celeste.exe");
    writeFile(other, "MZ");
    QCOMPARE(library->inspectRom(other).value("title").toString(), QStringLiteral("Celeste"));
    const QVariantMap celeste = library->addGame(other, QStringLiteral("proton"), QStringLiteral("Celeste"),
                                                 {{"install_dir", m_installs.home + QStringLiteral("/Games/Celeste/game")}}, {});
    QCOMPARE(celeste.value("error").toString(), QString());
    QVERIFY(readFile(gamePath("proton-celeste")).contains("install_dir = \"~/Games/Celeste/game\"\n"));
    // Nothing chosen for Proton: runs natively, no compatibility tool.
    QVERIFY(!readFile(gamePath("proton-celeste")).contains("proton = "));
}

void LibraryProgramsTest::addProgramRefused()
{
    installFakeSteam();
    auto library = openLibrary();
    // A shortcut Steam has that isn't in the library: the picker, not a second shortcut.
    const QString cave = QStringLiteral("/home/user/Games/Cave Story/Doukutsu.exe");
    QCOMPARE(library->inspectRom(cave).value("shortcut").toLongLong(), 2900000001);
    const QString copy = m_installs.home + QStringLiteral("/Games/Cave Story/Doukutsu.exe");
    writeFile(copy, "MZ");
    QCOMPARE(library->inspectRom(copy).value("shortcut").toLongLong(), 0);
    // A demo game's program: that game.
    const QString ffxiv = m_data + QStringLiteral("/pc-games/Final Fantasy XIV Online/boot/ffxivboot.exe");
    QCOMPARE(library->inspectRom(ffxiv).value("existing").toString(), QStringLiteral("proton-final-fantasy-xiv-online"));
    // No title, or not a file.
    QVERIFY(!library->addGame(copy, QStringLiteral("proton"), QStringLiteral(" "), {}, {}).value("error").toString().isEmpty());
    QVERIFY(!library->addGame(copy + "x", QStringLiteral("proton"), QStringLiteral("X"), {}, {}).value("error").toString().isEmpty());
    library.reset();

    // Without Steam: an .exe is still offered, for umu-launcher, but not added as a Steam shortcut.
    writeFile(m_data + QStringLiteral("/settings.toml"), "[steam]\nenabled = false\n");
    library = openLibrary();
    QVERIFY(library->inspectRom(copy).value("problem").toString().isEmpty());
    QVERIFY(library->romNameFilters().join(u' ').contains(QStringLiteral("exe")));
    const QVariantMap added = library->addGame(copy, QStringLiteral("proton"), QStringLiteral("Cave Story"), {}, {});
    QVERIFY(!added.value("error").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(gamePath("proton-cave-story")));
}

void LibraryProgramsTest::addProgramWhileSteamRuns()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    const QByteArray before = readFile(vdf);
    const auto steam = startFakeSteam(root);
    const QString exe = m_installs.home + QStringLiteral("/Games/Hollow Knight/hollow_knight.exe");
    writeFile(exe, "MZ");
    auto library = openLibrary();
    const QVariantMap added = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"), {}, {});
    const QString id = added.value("id").toString();
    QCOMPARE(added.value("error").toString(), QString());
    // Queued to be added; shortcuts.vdf untouched until Steam closes.
    QVERIFY(pending(*library, id));
    QVERIFY(library->gameAt(library->rowOfGame(id)).value("shortcutQueued").toBool());
    QTest::qWait(300);
    QCOMPARE(readFile(vdf), before);
    steam->kill();
    steam->waitForFinished();
    QTRY_VERIFY_WITH_TIMEOUT(!pending(*library, id), 5000);
    QCOMPARE(shortcutIn(vdf, quint32(library->store().snapshot().content.games.value(id).shortcut)).exe, exe);
}

void LibraryProgramsTest::addProgramReadOnly()
{
    installFakeSteam();
    writeFile(m_data + QStringLiteral("/library/library.toml"), "version = 99\n");
    const QString exe = m_installs.home + QStringLiteral("/Games/Hollow Knight/hollow_knight.exe");
    writeFile(exe, "MZ");
    auto library = openLibrary();
    QVERIFY(library->readOnly());
    const QVariantMap added = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"), {}, {});
    QVERIFY(!added.value("error").toString().isEmpty());
    QVERIFY(added.value("id").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(gamePath("proton-hollow-knight")));
}

void LibraryProgramsTest::linuxInstallDir()
{
    const QString home = QStringLiteral("/home/user");
    QCOMPARE(::linuxInstallDir(QStringLiteral("/home/user/Games/SuperTux/run.sh"), home),
             QStringLiteral("/home/user/Games/SuperTux"));
    QCOMPARE(::linuxInstallDir(QStringLiteral("/home/user/Games/Celeste/bin/x86_64/Celeste.x86_64"), home),
             QStringLiteral("/home/user/Games/Celeste"));
    QCOMPARE(::linuxInstallDir(QStringLiteral("/mnt/g/Factorio/bin/Linux64/factorio"), home), QStringLiteral("/mnt/g/Factorio"));
    QCOMPARE(::linuxInstallDir(QStringLiteral("/mnt/g/Portal/game/lib/linux/x86/start"), home), QStringLiteral("/mnt/g/Portal"));
    // Never up to the home folder or /.
    QCOMPARE(::linuxInstallDir(QStringLiteral("/home/user/bin/game.sh"), home), QStringLiteral("/home/user/bin"));
    QCOMPARE(::linuxInstallDir(QStringLiteral("/lib/game"), home), QStringLiteral("/lib"));
    // Proton's generic folders stay as they were.
    QCOMPARE(::protonInstallDir(QStringLiteral("/mnt/g/Game/linux/game.exe"), home), QStringLiteral("/mnt/g/Game/linux"));
}

void LibraryProgramsTest::linuxProgramKind()
{
    const QString dir = m_dir->filePath(QStringLiteral("programs/"));
    const auto kind = [&](const QString &name, const QByteArray &bytes) {
        writeFile(dir + name, bytes);
        return ::linuxProgramKind(dir + name);
    };
    constexpr quint16 exec = 2, dyn = 3, rel = 1, x86_64 = 62, i386 = 3, ppc64 = 21;
    constexpr quint32 interp = 3, load = 1;
    QCOMPARE(kind("static", elf(exec, x86_64)), LinuxProgramKind::Elf);
    QCOMPARE(kind("pie.x86_64", elf(dyn, x86_64, interp)), LinuxProgramKind::Elf);
    QCOMPARE(kind("game.x86", elf(dyn, i386, interp, false)), LinuxProgramKind::Elf);
    QCOMPARE(kind("libgame", elf(dyn, x86_64, load)), LinuxProgramKind::SharedLibrary);
    // Named like a library: one, even with an interpreter (libc.so.6 has one).
    QCOMPARE(kind("libc.so.6", elf(dyn, x86_64, interp)), LinuxProgramKind::SharedLibrary);
    QCOMPARE(kind("game.o", elf(rel, x86_64)), LinuxProgramKind::None);
    // Another processor's, like a PS3 game's EBOOT: a ROM, not a program.
    QCOMPARE(kind("EBOOT.ELF", elf(exec, ppc64, load, true, true)), LinuxProgramKind::None);
    // AppImage's runtime marks the header.
    QByteArray appImage = elf(exec, x86_64);
    appImage.replace(8, 3, QByteArray("AI\x02", 3));
    QCOMPARE(kind("Game.AppImage", appImage), LinuxProgramKind::AppImage);
    QCOMPARE(kind("run.sh", "#!/bin/sh\nexec ./game\n"), LinuxProgramKind::Script);
    QCOMPARE(kind("start", "#!/usr/bin/env bash\n"), LinuxProgramKind::Script);
    QCOMPARE(kind("nobang.sh", "./game\n"), LinuxProgramKind::None);
    QCOMPARE(kind("short", "\x7f" "ELF"), LinuxProgramKind::None);
    QCOMPARE(kind("empty", ""), LinuxProgramKind::None);
    QCOMPARE(::linuxProgramKind(dir + QStringLiteral("missing")), LinuxProgramKind::None);
    QCOMPARE(::linuxProgramKind(dir), LinuxProgramKind::None);
}

void LibraryProgramsTest::addLinuxProgram()
{
    writeFile(m_data + QStringLiteral("/settings.toml"),
              demoSettings() + "default_presets = [\"mangohud\", \"wayland\"]\n");
    const QString script = m_installs.home + QStringLiteral("/Games/SuperTux/bin/x86_64/run.sh");
    writeFile(script, "#!/bin/sh\nsleep 1\n");
    QFile::setPermissions(script, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup);
    auto library = openLibrary();
    QVERIFY(library->romNameFilters().contains(QStringLiteral("Linux programs (*.sh *.x86_64 *.x86 *.AppImage *.appimage *.bin)")));
    QCOMPARE(library->romNameFilters().last(), QStringLiteral("All files (*)"));

    // A Linux game: titled after the folder above the generic ones, with the default presets
    // but those only Proton reads.
    const QVariantMap pick = library->inspectRom(QUrl::fromLocalFile(script).toString());
    QVERIFY(pick.value("linux").toBool());
    QVERIFY(!pick.value("proton").toBool());
    QCOMPARE(pick.value("kind").toString(), QStringLiteral("script"));
    QCOMPARE(pick.value("platforms").toStringList(), QStringList{"linux"});
    QCOMPARE(pick.value("choices").toList().value(0).toMap().value("name").toString(), QStringLiteral("Linux"));
    QCOMPARE(pick.value("choices").toList().value(0).toMap().value("icon").toString(), QStringLiteral("linux"));
    QCOMPARE(pick.value("title").toString(), QStringLiteral("SuperTux"));
    QCOMPARE(pick.value("installDir").toString(), m_installs.home + QStringLiteral("/Games/SuperTux"));
    QCOMPARE(pick.value("problem").toString(), QString());
    QCOMPARE(pick.value("existing").toString(), QString());
    QVERIFY(!pick.value("executable").toBool());
    QCOMPARE(pick.value("launchOptions").toString(), QStringLiteral("mangohud %command%"));
    QStringList presets;
    for (const QVariant &p : pick.value("steamPresets").toList())
        presets.append(p.toMap().value("id").toString());
    QVERIFY(presets.contains(QStringLiteral("mangohud")));
    QVERIFY(presets.contains(QStringLiteral("gamemode")));
    QVERIFY(!presets.contains(QStringLiteral("wayland")));

    // Added, made executable: a game file, installed right away.
    const QVariantMap added = library->addGame(script, QStringLiteral("linux"), QStringLiteral("SuperTux"),
                                               {{"launch_options", "mangohud %command%"}, {"makeExecutable", true}}, {});
    QCOMPARE(added.value("error").toString(), QString());
    const QString id = added.value("id").toString();
    QCOMPARE(id, QStringLiteral("linux-supertux"));
    QVERIFY(QFileInfo(script).isExecutable());
    QVERIFY(QFileInfo(script).permissions() & QFileDevice::ExeGroup);
    QVERIFY(!(QFileInfo(script).permissions() & QFileDevice::ExeOther)); // others can't read it
    const QByteArray today = QDate::currentDate().toString(Qt::ISODate).toUtf8();
    QCOMPARE(readFile(gamePath(id)),
             "title = \"SuperTux\"\nplatform = \"linux\"\nadded = " + today
                 + "\nlaunch_options = \"mangohud %command%\"\n"
                   "exe = \"~/Games/SuperTux/bin/x86_64/run.sh\"\ninstall_dir = \"~/Games/SuperTux\"\n");
    QTRY_VERIFY_WITH_TIMEOUT(library->game(id) && library->game(id)->installed, 5000);

    // Picked again: it's that game.
    QCOMPARE(library->inspectRom(script).value("existing").toString(), id);
    const QVariantMap again = library->addGame(script, QStringLiteral("linux"), QStringLiteral("SuperTux"), {}, {});
    QVERIFY(again.value("existing").toBool());
    QCOMPARE(again.value("id").toString(), id);
    QVERIFY(!QFileInfo::exists(gamePath("linux-supertux-2")));

    // Without an extension ("All files"), found by its content; already executable. An install
    // folder and start folder chosen in the dialog, written like the app writes paths.
    QByteArray program = elf(3, 62, 3);
    const QString terraria = m_installs.home + QStringLiteral("/Games/Terraria/bin/x64/Terraria");
    writeFile(terraria, program);
    QFile::setPermissions(terraria, QFile::permissions(terraria) | QFileDevice::ExeOwner);
    const QVariantMap elfPick = library->inspectRom(terraria);
    QCOMPARE(elfPick.value("kind").toString(), QStringLiteral("elf"));
    QVERIFY(elfPick.value("executable").toBool());
    QCOMPARE(elfPick.value("title").toString(), QStringLiteral("Terraria"));
    const QVariantMap f = library->addGame(terraria, QStringLiteral("linux"), QStringLiteral("Terraria"),
                                           {{"install_dir", m_installs.home + QStringLiteral("/Games/Terraria/bin")},
                                            {"start_dir", m_installs.home + QStringLiteral("/Games/Terraria/")},
                                            {"launch_options", ""}},
                                           {});
    QCOMPARE(f.value("error").toString(), QString());
    const QByteArray written = readFile(gamePath("linux-terraria"));
    QVERIFY(written.contains("install_dir = \"~/Games/Terraria/bin\"\n"));
    QVERIFY(written.contains("start_dir = \"~/Games/Terraria\"\n"));
    QVERIFY(!written.contains("launch_options"));

    // An AppImage, not made executable when asked not to: added, but not installed until it is.
    QByteArray appImage = elf(2, 62);
    appImage.replace(8, 3, QByteArray("AI\x02", 3));
    const QString celeste = m_installs.home + QStringLiteral("/Apps/Celeste.AppImage");
    writeFile(celeste, appImage);
    QCOMPARE(library->inspectRom(celeste).value("kind").toString(), QStringLiteral("appimage"));
    const QVariantMap c = library->addGame(celeste, QStringLiteral("linux"), QStringLiteral("Celeste"),
                                           {{"makeExecutable", false}}, {});
    QCOMPARE(c.value("error").toString(), QString());
    QVERIFY(!QFileInfo(celeste).isExecutable());
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QVERIFY(!library->game(c.value("id").toString())->installed);
}

// A file that doesn't parse isn't in the snapshot, and one written a moment ago isn't scanned yet:
// the id of neither is free.
void LibraryProgramsTest::addKeepsAGameFileOnDisk()
{
    const QString script = m_installs.home + QStringLiteral("/Games/Foo/run.sh");
    writeFile(script, "#!/bin/sh\nsleep 1\n");
    const QByteArray broken = "title = \"My own Foo\nnote = \"half written\"\n";
    writeFile(gamePath("linux-foo"), broken);
    auto library = openLibrary();
    QVERIFY(!library->problems().isEmpty());

    const QVariantMap added = library->addGame(script, QStringLiteral("linux"), QStringLiteral("Foo"),
                                               {{"makeExecutable", true}}, {});
    QCOMPARE(added.value("error").toString(), QString());
    QCOMPARE(added.value("id").toString(), QStringLiteral("linux-foo-2"));
    QCOMPARE(readFile(gamePath("linux-foo")), broken);

    // Written just now, with the watcher not having looked yet.
    const QByteArray fresh = "title = \"My own Bar\"\nnotes = \"mine\"\n";
    const QString bar = m_installs.home + QStringLiteral("/Games/Bar/run.sh");
    writeFile(bar, "#!/bin/sh\nsleep 1\n");
    writeFile(gamePath("linux-bar"), fresh);
    const QVariantMap other = library->addGame(bar, QStringLiteral("linux"), QStringLiteral("Bar"),
                                               {{"makeExecutable", true}}, {});
    QCOMPARE(other.value("error").toString(), QString());
    QCOMPARE(other.value("id").toString(), QStringLiteral("linux-bar-2"));
    QCOMPARE(readFile(gamePath("linux-bar")), fresh);
}

void LibraryProgramsTest::addLinuxProgramRefused()
{
    auto library = openLibrary();
    const QString dir = m_installs.home + QStringLiteral("/Games/Odd/");
    const auto problem = [&](const QString &name, const QByteArray &bytes) {
        writeFile(dir + name, bytes);
        const QVariantMap pick = library->inspectRom(dir + name);
        return pick.value("linux").toBool() ? QString() : pick.value("problem").toString();
    };
    QVERIFY(problem("libgame.so", elf(3, 62, 1)).contains(QStringLiteral("shared library")));
    QVERIFY(problem("libsteam_api.so.1", elf(3, 62, 3)).contains(QStringLiteral("shared library")));
    QVERIFY(problem("start.sh", "./game\n").contains(QStringLiteral("#!")));
    QVERIFY(problem("game.x86_64", "not a program").contains(QStringLiteral("isn't a program")));
    QVERIFY(problem("Game.AppImage", "").contains(QStringLiteral("isn't a program")));
    // A .bin that isn't a program is a ROM, as before.
    writeFile(dir + QStringLiteral("Crash.bin"), "rom");
    const QVariantMap rom = library->inspectRom(dir + QStringLiteral("Crash.bin"));
    QVERIFY(!rom.value("linux").toBool());
    QCOMPARE(rom.value("problem").toString(), QString());
    // A demo game's program: that game.
    const QString tux = m_data + QStringLiteral("/linux-games/SuperTuxKart/run_game.sh");
    QCOMPARE(library->inspectRom(tux).value("existing").toString(), QStringLiteral("linux-supertuxkart"));
    QVERIFY(library->addGame(tux, QStringLiteral("linux"), QStringLiteral("Tux"), {}, {}).value("existing").toBool());
    // Not a program, no title, or not a file.
    const QString script = dir + QStringLiteral("run.sh");
    writeFile(script, "#!/bin/sh\n");
    QVERIFY(!library->addGame(dir + QStringLiteral("start.sh"), QStringLiteral("linux"), QStringLiteral("Odd"), {}, {})
                 .value("error").toString().isEmpty());
    QVERIFY(!library->addGame(dir + QStringLiteral("libgame.so"), QStringLiteral("linux"), QStringLiteral("Odd"), {}, {})
                 .value("error").toString().isEmpty());
    QVERIFY(!library->addGame(script, QStringLiteral("linux"), QStringLiteral(" "), {}, {}).value("error").toString().isEmpty());
    QVERIFY(!library->addGame(script + "x", QStringLiteral("linux"), QStringLiteral("Odd"), {}, {}).value("error").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(gamePath("linux-odd")));
}

void LibraryProgramsTest::addLinuxProgramReadOnly()
{
    writeFile(m_data + QStringLiteral("/library/library.toml"), "version = 99\n");
    const QString script = m_installs.home + QStringLiteral("/Games/SuperTux/run.sh");
    writeFile(script, "#!/bin/sh\n");
    auto library = openLibrary();
    QVERIFY(library->readOnly());
    const QVariantMap added = library->addGame(script, QStringLiteral("linux"), QStringLiteral("SuperTux"),
                                               {{"makeExecutable", true}}, {});
    QVERIFY(!added.value("error").toString().isEmpty());
    QVERIFY(added.value("id").toString().isEmpty());
    QVERIFY(!QFileInfo::exists(gamePath("linux-supertux")));
    QVERIFY(!QFileInfo(script).isExecutable());
}

void LibraryProgramsTest::protonArtToSteam()
{
    const QString root = installFakeSteam();
    const QString vdf = root + kShortcutsVdf;
    const QString grid = root + QStringLiteral("/userdata/39734273/config/grid/");
    const QString exe = m_installs.home + QStringLiteral("/Games/Hollow Knight/hollow_knight.exe");
    writeFile(exe, "MZ");
    auto library = openLibrary();
    QTRY_VERIFY_WITH_TIMEOUT(library->store().snapshot().steamQueued.isEmpty(), 5000);

    const quint32 appId =
        SteamShortcuts::newAppId(SteamShortcuts::exeField(exe), QStringLiteral("Hollow Knight"), {});
    const QString id = QString::number(appId);
    const auto image = [&](const QString &path, Qt::GlobalColor color) {
        QImage i(64, 32, QImage::Format_RGB32);
        i.fill(color);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QVERIFY(i.save(path));
    };
    // The cover the user gave it in Steam, and the art picked in the "+" dialog.
    image(grid + id + QStringLiteral("p.png"), Qt::black);
    const QByteArray usersCover = readFile(grid + id + QStringLiteral("p.png"));
    const QString pics = m_dir->filePath(QStringLiteral("pics"));
    image(pics + QStringLiteral("/hero.png"), Qt::red);
    image(pics + QStringLiteral("/cover.png"), Qt::green);
    image(pics + QStringLiteral("/icon.jpg"), Qt::blue);
    const QVariantMap added = library->addGame(exe, QStringLiteral("proton"), QStringLiteral("Hollow Knight"),
                                               {{"proton", "GE-Proton10-4"}},
                                               {{"hero", pics + QStringLiteral("/hero.png")},
                                                {"cover", pics + QStringLiteral("/cover.png")},
                                                {"icon", pics + QStringLiteral("/icon.jpg")}});
    QCOMPARE(added.value("error").toString(), QString());
    const QString game = added.value("id").toString();
    QCOMPARE(quint32(library->store().snapshot().content.games.value(game).shortcut), appId);

    // Into grid/ right away, but for the cover Steam already has; the shortcut takes the icon.
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(grid + id + QStringLiteral("_hero.png")), 5000);
    QTRY_VERIFY_WITH_TIMEOUT(QFileInfo::exists(grid + id + QStringLiteral("_icon.png")), 5000);
    QCOMPARE(readFile(grid + id + QStringLiteral("_hero.png")), readFile(pics + QStringLiteral("/hero.png")));
    QCOMPARE(readFile(grid + id + QStringLiteral("p.png")), usersCover);
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).icon, grid + id + QStringLiteral("_icon.png"), 5000);
    QVERIFY(!pending(*library, game));
    QVERIFY(library->store().wroteGridArt(appId, QStringLiteral("hero")));
    QVERIFY(!library->store().wroteGridArt(appId, QStringLiteral("cover")));

    // Removed here: the launcher's hero goes, and isn't copied back from Steam.
    QCOMPARE(library->removeArt(game, QStringLiteral("hero")), QString());
    QTRY_VERIFY_WITH_TIMEOUT(!QFileInfo::exists(grid + id + QStringLiteral("_hero.png")), 5000);
    library->store().waitForIdle();
    QVERIFY(library->store().snapshot().art.value(game).hero.isEmpty());
    // The user's cover stays in Steam, so the game skips it from now on.
    QCOMPARE(library->removeArt(game, QStringLiteral("cover")), QString());
    QCOMPARE(library->store().snapshot().content.games.value(game).skipSteamArt, QStringList{"cover"});
    // The icon removed: its file goes, and the shortcut stops pointing at it.
    QCOMPARE(library->removeArt(game, QStringLiteral("icon")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(shortcutIn(vdf, appId).icon, QString(), 5000);
    QVERIFY(!QFileInfo::exists(grid + id + QStringLiteral("_icon.png")));
    QCOMPARE(readFile(grid + id + QStringLiteral("p.png")), usersCover);

    // A new hero: written again.
    QCOMPARE(library->setArt(game, QStringLiteral("hero"), pics + QStringLiteral("/cover.png")), QString());
    QTRY_COMPARE_WITH_TIMEOUT(readFile(grid + id + QStringLiteral("_hero.png")), readFile(pics + QStringLiteral("/cover.png")),
                              5000);
}

QTEST_GUILESS_MAIN(LibraryProgramsTest)

#include "library_programs_test.moc"
