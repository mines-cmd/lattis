#include "wininstaller.h"
#include "launchoptions.h"
#include "testfiles.h"
#include "umu.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

Q_DECLARE_METATYPE(WinInstaller::Kind)

namespace {
QString fixture(const QString &name)
{
    return QStringLiteral(INSTALLER_DATA_DIR "/") + name;
}
}

class WinInstallerTest : public QObject
{
    Q_OBJECT

private slots:
    void namePatterns_data();
    void namePatterns();
    void signatures_data();
    void signatures();
    void signatureOnlyInTheStart();
    void unreadableFile();
    void titles_data();
    void titles();
    void winePaths();
    void innoGetsOneArgument();
    void nsisGetsOneArgumentPerWord();
    void nsisCollapsesSpaces();
    void silentOnlyWhenWindowsAreOff();
    void otherInstallersGetNoFolder();
    void commandHasTheEnvironment();
    void commandNeedsUmu();
};

void WinInstallerTest::namePatterns_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("installer");
    QTest::newRow("setup") << u"setup.exe"_s << true;
    QTest::newRow("GOG") << u"setup_beneath_a_steel_sky_1.0_(20270).exe"_s << true;
    QTest::newRow("capitals") << u"SETUP_Game.EXE"_s << true;
    QTest::newRow("install") << u"install_game.exe"_s << true;
    QTest::newRow("installer inside") << u"Game-Installer-64.exe"_s << true;
    QTest::newRow("_setup") << u"game_setup.exe"_s << true;
    QTest::newRow("a path") << u"/home/me/Downloads/Setup.exe"_s << true;
    QTest::newRow("a game") << u"game.exe"_s << false;
    QTest::newRow("setup in a folder only") << u"/home/me/setup/game.exe"_s << false;
    QTest::newRow("OpenTTD's") << u"openttd-15.3-windows-win64.exe"_s << false;
    QTest::newRow("-setup isn't one") << u"game-setup.exe"_s << false;
}

void WinInstallerTest::namePatterns()
{
    QFETCH(QString, name);
    QFETCH(bool, installer);
    QCOMPARE(WinInstaller::nameLooksLikeInstaller(name), installer);
}

void WinInstallerTest::signatures_data()
{
    QTest::addColumn<QString>("file");
    QTest::addColumn<WinInstaller::Kind>("kind");
    QTest::newRow("Inno") << u"inno.exe"_s << WinInstaller::Kind::Inno;
    QTest::newRow("NSIS") << u"nsis.exe"_s << WinInstaller::Kind::Nsis;
    QTest::newRow("a program") << u"plain.exe"_s << WinInstaller::Kind::Other;
    QTest::newRow("a marker without a program around it") << u"not-a-program.exe"_s << WinInstaller::Kind::Other;
    QTest::newRow("a shortcut") << u"game.lnk"_s << WinInstaller::Kind::Other;
}

void WinInstallerTest::signatures()
{
    QFETCH(QString, file);
    QFETCH(WinInstaller::Kind, kind);
    QCOMPARE(WinInstaller::kindOf(fixture(file)), kind);
    // The signature counts without the name.
    QCOMPARE(WinInstaller::looksLikeInstaller(fixture(file)), kind != WinInstaller::Kind::Other);
}

void WinInstallerTest::signatureOnlyInTheStart()
{
    QTemporaryDir dir;
    QByteArray bytes = "MZ" + QByteArray(5 * 1024 * 1024, ' ') + "Inno Setup Setup Data";
    writeFile(dir.filePath(u"big.exe"_s), bytes);
    QCOMPARE(WinInstaller::kindOf(dir.filePath(u"big.exe"_s)), WinInstaller::Kind::Other);
    // The magic NSIS puts before its header counts too.
    writeFile(dir.filePath(u"magic.exe"_s), QByteArray("MZ......\xEF\xBE\xAD\xDE" "NullsoftInst"));
    QCOMPARE(WinInstaller::kindOf(dir.filePath(u"magic.exe"_s)), WinInstaller::Kind::Nsis);
}

void WinInstallerTest::unreadableFile()
{
    QCOMPARE(WinInstaller::kindOf(u"/nowhere/setup.exe"_s), WinInstaller::Kind::Other);
    QVERIFY(WinInstaller::looksLikeInstaller(u"/nowhere/setup.exe"_s));
    QVERIFY(!WinInstaller::looksLikeInstaller(u"/nowhere/game.exe"_s));
}

void WinInstallerTest::titles_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("title");
    QTest::newRow("GOG") << u"setup_beneath_a_steel_sky_1.0_(20270).exe"_s << u"Beneath a Steel Sky"_s;
    QTest::newRow("GOG with a longer version") << u"setup_hades_1.38.0.2_(64bit)_(81234).exe"_s << u"Hades"_s;
    QTest::newRow("GOG's new names") << u"gog_stardew_valley_2.0.0.1.exe"_s << u"Stardew Valley"_s;
    QTest::newRow("a number in the title") << u"setup_cyberpunk_2077_2.1_(55555).exe"_s << u"Cyberpunk 2077"_s;
    QTest::newRow("capitals kept") << u"Setup_OpenTTD_15.3.exe"_s << u"OpenTTD"_s;
    QTest::newRow("dashes, no underscores") << u"openttd-15.3-windows-win64.exe"_s << u"Openttd"_s;
    QTest::newRow("a suffix") << u"Some_Game_Setup.exe"_s << u"Some Game"_s;
    QTest::newRow("spaces") << u"Some Game Installer v1.2.exe"_s << u"Some Game"_s;
    QTest::newRow("small words") << u"setup_gears_of_war_the_game.exe"_s << u"Gears of War the Game"_s;
    QTest::newRow("a path") << u"/home/me/Downloads/setup_hades_1.0.exe"_s << u"Hades"_s;
    QTest::newRow("nothing left") << u"setup.exe"_s << QString();
    QTest::newRow("only a version") << u"setup_1.0.exe"_s << QString();
}

void WinInstallerTest::titles()
{
    QFETCH(QString, name);
    QFETCH(QString, title);
    QCOMPARE(WinInstaller::titleFromName(name), title);
}

void WinInstallerTest::winePaths()
{
    QCOMPARE(WinInstaller::winePath(u"/home/me/Games/Some Game"_s), u"Z:\\home\\me\\Games\\Some Game"_s);
    QCOMPARE(WinInstaller::winePath(u"/home/me/Games/"_s), u"Z:\\home\\me\\Games"_s);
    QCOMPARE(WinInstaller::winePath(u"/"_s), u"Z:\\"_s);
}

void WinInstallerTest::innoGetsOneArgument()
{
    const WinInstaller::Arguments a = WinInstaller::arguments(WinInstaller::Kind::Inno, u"/home/me/Games/My Game"_s, true);
    QCOMPARE(a.list, (QStringList{u"/DIR=Z:\\home\\me\\Games\\My Game"_s}));
    QCOMPARE(a.folder, u"/home/me/Games/My Game"_s);
}

void WinInstallerTest::nsisGetsOneArgumentPerWord()
{
    const WinInstaller::Arguments a = WinInstaller::arguments(WinInstaller::Kind::Nsis, u"/home/me/Games/My Test Game"_s, true);
    QCOMPARE(a.list, (QStringList{u"/D=Z:\\home\\me\\Games\\My"_s, u"Test"_s, u"Game"_s}));
    // Without a space it is one argument.
    QCOMPARE(WinInstaller::arguments(WinInstaller::Kind::Nsis, u"/home/me/Games/Game"_s, true).list,
             (QStringList{u"/D=Z:\\home\\me\\Games\\Game"_s}));
}

void WinInstallerTest::nsisCollapsesSpaces()
{
    const WinInstaller::Arguments a = WinInstaller::arguments(WinInstaller::Kind::Nsis, u"/home/me/Games/My   Game"_s, true);
    QCOMPARE(a.list, (QStringList{u"/D=Z:\\home\\me\\Games\\My"_s, u"Game"_s}));
    QCOMPARE(a.folder, u"/home/me/Games/My Game"_s);
}

void WinInstallerTest::silentOnlyWhenWindowsAreOff()
{
    const QString folder = u"/g/Game"_s;
    QCOMPARE(WinInstaller::arguments(WinInstaller::Kind::Inno, folder, false).list,
             (QStringList{u"/VERYSILENT"_s, u"/SUPPRESSMSGBOXES"_s, u"/NORESTART"_s, u"/SP-"_s, u"/DIR=Z:\\g\\Game"_s}));
    QCOMPARE(WinInstaller::arguments(WinInstaller::Kind::Nsis, folder, false).list,
             (QStringList{u"/S"_s, u"/D=Z:\\g\\Game"_s}));
    // The folder stays last.
    QCOMPARE(WinInstaller::arguments(WinInstaller::Kind::Nsis, folder, true).list, (QStringList{u"/D=Z:\\g\\Game"_s}));
    // Silent without a folder.
    QCOMPARE(WinInstaller::arguments(WinInstaller::Kind::Nsis, {}, false).list, (QStringList{u"/S"_s}));
}

void WinInstallerTest::otherInstallersGetNoFolder()
{
    for (const bool windows : {true, false}) {
        const WinInstaller::Arguments a = WinInstaller::arguments(WinInstaller::Kind::Other, u"/g/Game"_s, windows);
        QVERIFY(a.list.isEmpty());
    }
}

void WinInstallerTest::commandHasTheEnvironment()
{
    QTemporaryDir dir;
    WinInstaller::Run run;
    run.umuRun = u"/usr/bin/umu-run"_s;
    run.installer = dir.filePath(u"setup_game.exe"_s);
    run.kind = WinInstaller::Kind::Inno;
    run.folder = u"/home/me/Games/My Game"_s;
    run.prefixFolder = dir.filePath(u"prefix"_s);
    run.protonPath = u"/proton"_s;
    run.gameId = u"my-game"_s;
    QString folder;
    const Umu::Command c = WinInstaller::build(run, &folder);
    QVERIFY2(c.ok(), qPrintable(c.problem));
    QCOMPARE(folder, run.folder);
    QCOMPARE(c.command.program, u"/usr/bin/umu-run"_s);
    QCOMPARE(c.command.arguments, (QStringList{run.installer, u"/DIR=Z:\\home\\me\\Games\\My Game"_s}));
    QCOMPARE(c.command.env.value(0), (std::pair<QString, QString>{u"WINEPREFIX"_s, run.prefixFolder}));
    QCOMPARE(c.command.env.value(1), (std::pair<QString, QString>{u"PROTONPATH"_s, u"/proton"_s}));
    QCOMPARE(c.command.env.value(2), (std::pair<QString, QString>{u"GAMEID"_s, Umu::gameIdFor(u"my-game"_s)}));
    QVERIFY(c.command.env.contains({u"WINEDLLOVERRIDES"_s, u"winemenubuilder.exe=d"_s}));
    // umu's default verb makes the prefix.
    for (const auto &variable : c.command.env)
        QVERIFY(variable.first != u"PROTON_VERB"_s);
    // It starts in the installer's folder.
    QCOMPARE(c.startDir, dir.path());

    run.kind = WinInstaller::Kind::Nsis;
    run.folder = u"/home/me/Games/My  Game"_s;
    run.showWindows = false;
    const Umu::Command nsis = WinInstaller::build(run, &folder);
    QCOMPARE(nsis.command.arguments,
             (QStringList{run.installer, u"/S"_s, u"/D=Z:\\home\\me\\Games\\My"_s, u"Game"_s}));
    QCOMPARE(folder, u"/home/me/Games/My Game"_s);
}

void WinInstallerTest::commandNeedsUmu()
{
    WinInstaller::Run run;
    run.installer = u"/d/setup.exe"_s;
    run.prefixFolder = u"/p"_s;
    run.protonPath = u"/proton"_s;
    const Umu::Command c = WinInstaller::build(run);
    QVERIFY(!c.ok());
    QCOMPARE(c.problem, Umu::missingText());
}

QTEST_GUILESS_MAIN(WinInstallerTest)
#include "wininstaller_test.moc"
