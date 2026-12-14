#include "installerfind.h"
#include "testfiles.h"
#include "winlnk.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {
QString fixture(const QString &name)
{
    return QStringLiteral(INSTALLER_DATA_DIR "/") + name;
}
QByteArray fixtureBytes(const QString &name)
{
    return readFile(fixture(name));
}
}

class InstallerFindTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void readsAWineLink();
    void readsUnicodeLinkInfo();
    void badLinks_data();
    void badLinks();
    void truncatedStrings();
    void hostPaths();
    void hostPathOfAnotherDrive();
    void listsTheProgramsWithoutTheSystemsOwn();
    void listsTheInstallFolderOutsideThePrefix();
    void excludedNames_data();
    void excludedNames();
    void installDirs_data();
    void installDirs();
    void shortcutsComeFirst();
    void documentsAndUninstallersDontOutrank();
    void shortcutsNeedExistingExes();
    void shortcutInTheInstallFolder();
    void newProgramsByNameThenSize();
    void whatWasThereBeforeIsLeftOut();
    void redistributablesAreLeftOut();
    void nothingNew();

private:
    QString at(const QString &relative) const { return m_dir.path() + u'/' + relative; }
    QString driveC() const { return at(u"prefix/drive_c"_s); }
    void shortcut(const QString &folder, const QString &name, const QString &fixtureName = u"game.lnk"_s);

    QTemporaryDir m_dir;
};

void InstallerFindTest::init()
{
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(driveC()));
}

void InstallerFindTest::shortcut(const QString &folder, const QString &name, const QString &fixtureName)
{
    writeFile(folder + u'/' + name, fixtureBytes(fixtureName));
}

void InstallerFindTest::readsAWineLink()
{
    const WinLnk::Link link = WinLnk::read(fixture(u"game.lnk"_s));
    QVERIFY(link.valid());
    QCOMPARE(link.target, u"C:\\Program Files\\Some Game\\Game.exe"_s);
    QCOMPARE(link.workingDir, u"c:\\program files\\some game"_s);
    QCOMPARE(link.arguments, u"-windowed"_s);
}

void InstallerFindTest::readsUnicodeLinkInfo()
{
    const WinLnk::Link link = WinLnk::read(fixture(u"unicode-linkinfo.lnk"_s));
    QCOMPARE(link.target, u"Z:\\home\\me\\Games\\Söme Game\\Game.exe"_s);
    QVERIFY(link.workingDir.isEmpty());
    QVERIFY(link.arguments.isEmpty());
}

void InstallerFindTest::badLinks_data()
{
    QTest::addColumn<QString>("file");
    QTest::newRow("not a link") << u"not-a-link.lnk"_s;
    QTest::newRow("cut inside LinkInfo") << u"cut-in-linkinfo.lnk"_s;
    QTest::newRow("a program") << u"plain.exe"_s;
    QTest::newRow("missing") << u"nowhere.lnk"_s;
}

void InstallerFindTest::badLinks()
{
    QFETCH(QString, file);
    QVERIFY(!WinLnk::read(fixture(file)).valid());
}

void InstallerFindTest::truncatedStrings()
{
    // The target is before the strings, so it survives; the strings that are cut off don't.
    const WinLnk::Link link = WinLnk::read(fixture(u"cut-in-strings.lnk"_s));
    QCOMPARE(link.target, u"C:\\Program Files\\Some Game\\Game.exe"_s);
    QVERIFY(link.arguments.isEmpty());
    QVERIFY(WinLnk::parse({}).target.isEmpty());
}

void InstallerFindTest::hostPaths()
{
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s);
    const QString exe = driveC() + u"/Program Files/Some Game/Game.exe"_s;
    QCOMPARE(InstallerFind::hostPath(driveC(), u"C:\\Program Files\\Some Game\\Game.exe"_s), exe);
    // Wine doesn't mind the case, and the files may have another.
    QCOMPARE(InstallerFind::hostPath(driveC(), u"c:\\PROGRAM FILES\\some game\\game.EXE"_s), exe);
    QCOMPARE(InstallerFind::hostPath(driveC(), u"C:\\Program Files\\Some Game\\..\\Some Game\\Game.exe"_s), exe);
    QVERIFY(InstallerFind::hostPath(driveC(), u"C:\\Program Files\\Other\\Game.exe"_s).isEmpty());
    QVERIFY(InstallerFind::hostPath(driveC(), u"Program Files\\Some Game"_s).isEmpty());
    // Z: is the root.
    QCOMPARE(InstallerFind::hostPath(driveC(), u"Z:"_s + QString(exe).replace(u'/', u'\\')), exe);
}

void InstallerFindTest::hostPathOfAnotherDrive()
{
    writeFile(at(u"games/Game/game.exe"_s));
    QVERIFY(QDir().mkpath(at(u"prefix/dosdevices"_s)));
    QVERIFY(QFile::link(at(u"games"_s), at(u"prefix/dosdevices/d:"_s)));
    QCOMPARE(InstallerFind::hostPath(driveC(), u"D:\\game\\GAME.exe"_s), at(u"games/Game/game.exe"_s));
    QVERIFY(InstallerFind::hostPath(driveC(), u"E:\\game\\game.exe"_s).isEmpty());
}

void InstallerFindTest::listsTheProgramsWithoutTheSystemsOwn()
{
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s);
    writeFile(driveC() + u"/Program Files (x86)/Other/other.EXE"_s);
    writeFile(driveC() + u"/Program Files/Some Game/readme.txt"_s);
    writeFile(driveC() + u"/windows/system32/notepad.exe"_s);
    writeFile(driveC() + u"/Program Files/Common Files/x.exe"_s);
    writeFile(driveC() + u"/Program Files (x86)/Internet Explorer/iexplore.exe"_s);
    writeFile(driveC() + u"/Program Files/Windows Media Player/wmplayer.exe"_s);
    writeFile(driveC() + u"/users/steamuser/AppData/Local/Temp/is-1.tmp/setup.exe"_s);
    writeFile(driveC() + u"/ProgramData/Package Cache/{1}/vc_redist.exe"_s);
    const QSet<QString> expected{driveC() + u"/Program Files/Some Game/Game.exe"_s,
                                 driveC() + u"/Program Files (x86)/Other/other.EXE"_s};
    QCOMPARE(InstallerFind::listPrograms(at(u"prefix"_s), {}), expected);
    // A missing prefix is an empty list.
    QVERIFY(InstallerFind::listPrograms(at(u"nowhere"_s), {}).isEmpty());
}

void InstallerFindTest::listsTheInstallFolderOutsideThePrefix()
{
    writeFile(at(u"games/My Game/game.exe"_s));
    writeFile(at(u"games/My Game/bin/helper.exe"_s));
    QCOMPARE(InstallerFind::listPrograms(at(u"prefix"_s), at(u"games/My Game"_s)),
             (QSet<QString>{at(u"games/My Game/game.exe"_s), at(u"games/My Game/bin/helper.exe"_s)}));
    // Inside the prefix it is listed once, by the prefix's walk.
    writeFile(driveC() + u"/Games/Mine/mine.exe"_s);
    QCOMPARE(InstallerFind::listPrograms(at(u"prefix"_s), driveC() + u"/Games/Mine"_s),
             (QSet<QString>{driveC() + u"/Games/Mine/mine.exe"_s}));
}

void InstallerFindTest::excludedNames_data()
{
    QTest::addColumn<QString>("name");
    QTest::addColumn<bool>("excluded");
    QTest::newRow("uninstaller") << u"unins000.exe"_s << true;
    QTest::newRow("uninstall") << u"Uninstall.exe"_s << true;
    QTest::newRow("setup") << u"setup.exe"_s << true;
    QTest::newRow("installer") << u"GameInstaller.exe"_s << true;
    QTest::newRow("redist") << u"vcredist_x86.exe"_s << true;
    QTest::newRow("redistributable") << u"VC_redist.x64.exe"_s << true;
    QTest::newRow("DirectX") << u"DXSETUP.exe"_s << true;
    QTest::newRow("web DirectX") << u"dxwebsetup.exe"_s << true;
    QTest::newRow("crash reporter") << u"CrashReporter.exe"_s << true;
    QTest::newRow("Unity's") << u"UnityCrashHandler64.exe"_s << true;
    QTest::newRow("a game") << u"Game.exe"_s << false;
    QTest::newRow("a launcher") << u"Launch Game.exe"_s << false;
    QTest::newRow("a path is by its name") << u"/games/setup/Game.exe"_s << false;
}

void InstallerFindTest::excludedNames()
{
    QFETCH(QString, name);
    QFETCH(bool, excluded);
    QCOMPARE(InstallerFind::excludedName(name), excluded);
}

void InstallerFindTest::installDirs_data()
{
    QTest::addColumn<QString>("exe");
    QTest::addColumn<QString>("gameFolder");
    QTest::addColumn<QString>("expected");
    const QString c = driveC();
    QTest::newRow("inside the install folder") << at(u"games/My Game/bin/game.exe"_s) << at(u"games/My Game"_s)
                                                << at(u"games/My Game"_s);
    QTest::newRow("a sibling of the install folder") << at(u"games/My Game 2/game.exe"_s) << at(u"games/My Game"_s)
                                                      << at(u"games/My Game 2"_s);
    QTest::newRow("Program Files") << c + u"/Program Files/Some Game/bin/game.exe"_s << QString()
                                    << c + u"/Program Files/Some Game"_s;
    QTest::newRow("Program Files (x86)") << c + u"/Program Files (x86)/Some Game/game.exe"_s << QString()
                                          << c + u"/Program Files (x86)/Some Game"_s;
    QTest::newRow("GOG Games") << c + u"/GOG Games/Some Game/game.exe"_s << QString() << c + u"/GOG Games/Some Game"_s;
    QTest::newRow("a container only") << c + u"/Games/game.exe"_s << QString() << c + u"/Games"_s;
    QTest::newRow("any other folder") << c + u"/Some Game/bin/game.exe"_s << QString() << c + u"/Some Game"_s;
    QTest::newRow("straight in drive_c") << c + u"/game.exe"_s << QString() << c;
    QTest::newRow("outside both") << at(u"elsewhere/Game/game.exe"_s) << QString() << at(u"elsewhere/Game"_s);
}

void InstallerFindTest::installDirs()
{
    QFETCH(QString, exe);
    QFETCH(QString, gameFolder);
    QFETCH(QString, expected);
    QCOMPARE(InstallerFind::installDirFor(exe, gameFolder, at(u"prefix"_s)), expected);
}

void InstallerFindTest::shortcutsComeFirst()
{
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/Big.exe"_s, 5000);
    const QString menu = driveC() + u"/ProgramData/Microsoft/Windows/Start Menu/Programs/Some Game [GOG.com]"_s;
    shortcut(menu, u"Some Game.lnk"_s);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    QCOMPARE(list.size(), 2);
    QCOMPARE(list[0].exe, driveC() + u"/Program Files/Some Game/Game.exe"_s);
    QVERIFY(list[0].shortcut);
    QCOMPARE(list[0].startDir, driveC() + u"/Program Files/Some Game"_s);
    QCOMPARE(list[0].arguments, u"-windowed"_s);
    QVERIFY(!list[1].shortcut);
    QCOMPARE(list[1].exe, driveC() + u"/Program Files/Some Game/Big.exe"_s);
}

void InstallerFindTest::documentsAndUninstallersDontOutrank()
{
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/Manual.pdf"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/unins000.exe"_s, 10);
    const QString menu = driveC() + u"/ProgramData/Microsoft/Windows/Start Menu/Programs/Some Game [GOG.com]"_s;
    shortcut(menu + u"/Documents"_s, u"Manual.lnk"_s, u"manual.lnk"_s);
    shortcut(menu, u"Uninstall Some Game.lnk"_s, u"uninstall.lnk"_s);
    shortcut(menu, u"Some Game.lnk"_s);
    // A document's shortcut that does point at the game's program doesn't make it rank lower.
    shortcut(menu + u"/Documents"_s, u"Walkthrough.lnk"_s);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    // The manual isn't a program and the uninstaller is excluded by name.
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].exe, driveC() + u"/Program Files/Some Game/Game.exe"_s);
    QVERIFY(list[0].score >= 0.9);

    writeFile(driveC() + u"/Program Files/Some Game/Tool.exe"_s, 10);
    QDir(menu).removeRecursively();
    shortcut(menu + u"/Documents"_s, u"Walkthrough.lnk"_s);
    const auto onlyDocument = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    // The same program through a document's shortcut alone still comes before the program nobody linked.
    QCOMPARE(onlyDocument.size(), 2);
    QVERIFY(onlyDocument[0].shortcut);
    QVERIFY(onlyDocument[0].score < 0.2);
}

void InstallerFindTest::shortcutsNeedExistingExes()
{
    const QString menu = driveC() + u"/users/Public/Desktop"_s;
    shortcut(menu, u"Some Game.lnk"_s);
    QVERIFY(InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {}).isEmpty());
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    QCOMPARE(list.size(), 1);
    QVERIFY(list[0].shortcut);
}

void InstallerFindTest::shortcutInTheInstallFolder()
{
    const QString install = at(u"games/Some Game"_s);
    writeFile(install + u"/Game.exe"_s, 10);
    writeFile(install + u"/unins000.exe"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s, 10);
    shortcut(install, u"Launch Some Game.lnk"_s);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), install, u"Some Game"_s, {});
    QVERIFY(!list.isEmpty());
    QVERIFY(list[0].shortcut);
    QCOMPARE(list[0].exe, driveC() + u"/Program Files/Some Game/Game.exe"_s);
    // The new program in the install folder follows, the uninstaller isn't there.
    QCOMPARE(list.size(), 2);
    QCOMPARE(list[1].exe, install + u"/Game.exe"_s);
}

void InstallerFindTest::newProgramsByNameThenSize()
{
    writeFile(driveC() + u"/Program Files/Some Game/Launcher.exe"_s, 100);
    writeFile(driveC() + u"/Program Files/Some Game/SomeGame.exe"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/Editor.exe"_s, 900);
    writeFile(driveC() + u"/Program Files/Other/tool.exe"_s, 50);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    QStringList names;
    for (const auto &c : list)
        names << QFileInfo(c.exe).fileName();
    // The game's name first (its own, or its folder's), then the larger ones.
    QCOMPARE(names, (QStringList{u"SomeGame.exe"_s, u"Editor.exe"_s, u"Launcher.exe"_s, u"tool.exe"_s}));
    QVERIFY(list[0].score > list[3].score);
    // With no title, the size decides.
    const auto bySize = InstallerFind::candidates(at(u"prefix"_s), {}, {}, {});
    QCOMPARE(QFileInfo(bySize.first().exe).fileName(), u"Editor.exe"_s);
}

void InstallerFindTest::whatWasThereBeforeIsLeftOut()
{
    writeFile(driveC() + u"/Program Files/Old/old.exe"_s, 10);
    const QSet<QString> before = InstallerFind::listPrograms(at(u"prefix"_s), {});
    QCOMPARE(before.size(), 1);
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s, 10);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, before);
    QCOMPARE(list.size(), 1);
    QCOMPARE(list[0].exe, driveC() + u"/Program Files/Some Game/Game.exe"_s);
}

void InstallerFindTest::redistributablesAreLeftOut()
{
    writeFile(driveC() + u"/Program Files/Some Game/Game.exe"_s, 10);
    writeFile(driveC() + u"/Program Files/Some Game/_Redist/QuickSFV.exe"_s, 99);
    writeFile(driveC() + u"/Program Files/Some Game/DirectX/dxsetup2.exe"_s, 99);
    writeFile(driveC() + u"/Program Files/Some Game/CrashHandler.exe"_s, 99);
    const auto list = InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, {});
    QCOMPARE(list.size(), 1);
    QCOMPARE(QFileInfo(list[0].exe).fileName(), u"Game.exe"_s);
}

void InstallerFindTest::nothingNew()
{
    writeFile(driveC() + u"/Program Files/Old/old.exe"_s, 10);
    const QSet<QString> before = InstallerFind::listPrograms(at(u"prefix"_s), {});
    QVERIFY(InstallerFind::candidates(at(u"prefix"_s), {}, u"Some Game"_s, before).isEmpty());
    QVERIFY(InstallerFind::candidates(at(u"nowhere"_s), {}, u"Some Game"_s, {}).isEmpty());
}

QTEST_GUILESS_MAIN(InstallerFindTest)
#include "installerfind_test.moc"
