#include "gamefile.h"
#include "launchcommand.h"
#include "launchoptions.h"
#include "steamscan.h"
#include "testfiles.h"
#include "umu.h"

#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {
// Stands in for umu-run: writes what it was given and where it ran.
const QByteArray kFakeUmu = R"(#!/bin/sh
dir=$(dirname "$0")
printf '%s\n' "$@" > "$dir/args.txt"
pwd > "$dir/cwd.txt"
printf '%s\n' "WINEPREFIX=$WINEPREFIX" "PROTONPATH=$PROTONPATH" "GAMEID=$GAMEID" "STEAM_COMPAT_DATA_PATH=$STEAM_COMPAT_DATA_PATH" "MY_VAR=$MY_VAR" > "$dir/env.txt"
)";

const QByteArray kFakeWrapper = R"(#!/bin/sh
dir=$(dirname "$0")
echo wrapped > "$dir/wrapper.txt"
printf '%s\n' "$@" > "$dir/wrapper-args.txt"
[ "$1" = -x ] && shift
exec "$@"
)";

QByteArray toolFile(const QString &name, const QString &display)
{
    return u"\"compatibilitytools\"\n{\n\t\"compat_tools\"\n\t{\n\t\t\"%1\"\n\t\t{\n\t\t\t\"install_path\" \".\"\n"
           u"\t\t\t\"display_name\" \"%2\"\n\t\t}\n\t}\n}\n"_s.arg(name, display)
        .toUtf8();
}
}

class UmuTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void findsUmuRun();
    void commandHasTheArguments();
    void spacesStayWhole();
    void wrapperGoesInFront();
    void launchOptionsVariables();
    void startFolderIsTheProgramsByDefault();
    void missingUmu();
    void missingProton();
    void noPfxToReplace_data();
    void noPfxToReplace();
    void versionsWithoutSteam();
    void versionsWithSteam();
    void protonPaths();
    void prefixChoice();
    void gameFileKey();

private:
    QString at(const QString &relative) const { return m_dir.path() + u'/' + relative; }
    Umu::Run run() const;
    // Runs the command as a game would be: the cleaned environment plus the command's.
    void start(const Umu::Command &command, const QString &path);

    QTemporaryDir m_dir;
};

void UmuTest::init()
{
    // A new folder each test.
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
    writeFile(at(u"bin/umu-run"_s), kFakeUmu, true);
    writeFile(at(u"bin/wrap"_s), kFakeWrapper, true);
    // The command starts in the program's folder.
    QVERIFY(QDir().mkpath(at(u"games"_s)));
}

Umu::Run UmuTest::run() const
{
    Umu::Run r;
    r.umuRun = at(u"bin/umu-run"_s);
    r.exe = at(u"games/game.exe"_s);
    r.prefixFolder = at(u"prefix"_s);
    r.protonPath = u"/proton"_s;
    return r;
}

void UmuTest::start(const Umu::Command &command, const QString &path)
{
    QVERIFY2(command.ok(), qPrintable(command.problem));
    QProcess process;
    process.setProgram(command.command.program);
    process.setArguments(command.command.arguments);
    process.setWorkingDirectory(command.startDir);
    QProcessEnvironment env;
    // The fake scripts need dirname, so the system's folders follow the test's own.
    for (const QString &var : programEnvironment({u"PATH="_s + path + u":/usr/bin:/bin"_s, u"HOME="_s + m_dir.path()},
                                                 command.command.env))
        env.insert(var.left(var.indexOf(u'=')), var.mid(var.indexOf(u'=') + 1));
    process.setProcessEnvironment(env);
    process.start();
    QVERIFY(process.waitForFinished(10000));
    QCOMPARE(process.exitCode(), 0);
}

void UmuTest::findsUmuRun()
{
    QCOMPARE(Umu::find(at(u"bin"_s)), at(u"bin/umu-run"_s));
    QCOMPARE(Umu::find(u"/nowhere:"_s + at(u"bin"_s)), at(u"bin/umu-run"_s));
    QVERIFY(Umu::find(at(u"games"_s)).isEmpty());
}

void UmuTest::commandHasTheArguments()
{
    Umu::Run r = run();
    r.options = LaunchOptions::parse(u"-windowed -w 1280"_s);
    const Umu::Command c = Umu::build(r);
    QVERIFY(c.ok());
    QCOMPARE(c.command.program, at(u"bin/umu-run"_s));
    QCOMPARE(c.command.arguments, (QStringList{at(u"games/game.exe"_s), u"-windowed"_s, u"-w"_s, u"1280"_s}));
    QCOMPARE(c.command.env.value(0), (std::pair<QString, QString>{u"WINEPREFIX"_s, at(u"prefix"_s)}));
    QCOMPARE(c.command.env.value(1), (std::pair<QString, QString>{u"PROTONPATH"_s, u"/proton"_s}));
    QCOMPARE(c.command.env.value(2), (std::pair<QString, QString>{u"GAMEID"_s, Umu::gameIdFor(r.gameId)}));
    QVERIFY(Umu::gameIdFor(u"one"_s) != Umu::gameIdFor(u"two"_s));

    start(c, at(u"bin"_s));
    QCOMPARE(readFile(at(u"bin/args.txt"_s)),
             (at(u"games/game.exe"_s) + u"\n-windowed\n-w\n1280\n"_s).toUtf8());
    const QByteArray env = readFile(at(u"bin/env.txt"_s));
    QVERIFY(env.contains(("WINEPREFIX=" + at(u"prefix"_s).toUtf8() + "\n")));
    QVERIFY(env.contains("PROTONPATH=/proton\n"));
    QVERIFY(env.contains("GAMEID=umu-lattis"));
    // umu ignores it and Steam isn't there to read it.
    QVERIFY(env.contains("STEAM_COMPAT_DATA_PATH=\n"));
}

void UmuTest::spacesStayWhole()
{
    Umu::Run r = run();
    r.umuRun = at(u"bin/umu-run"_s);
    r.exe = at(u"My Games/$HOME's game/the game.exe"_s);
    r.prefixFolder = at(u"My Prefixes/a $b"_s);
    r.startDir = at(u"My Games/$HOME's game"_s);
    QVERIFY(QDir().mkpath(r.startDir));
    r.options = LaunchOptions::parse(u"MY_VAR=\"two words\" %command% \"-name=A B\" '$x'"_s);
    const Umu::Command c = Umu::build(r);
    start(c, at(u"bin"_s));
    QCOMPARE(readFile(at(u"bin/args.txt"_s)), (r.exe + u"\n-name=A B\n$x\n"_s).toUtf8());
    QVERIFY(readFile(at(u"bin/env.txt"_s)).contains(("WINEPREFIX=" + r.prefixFolder + "\n").toUtf8()));
    QVERIFY(readFile(at(u"bin/env.txt"_s)).contains("MY_VAR=two words\n"));
    QCOMPARE(QFileInfo(QString::fromUtf8(readFile(at(u"bin/cwd.txt"_s)).trimmed())).canonicalFilePath(),
             QFileInfo(r.startDir).canonicalFilePath());
    // As shown, it can be pasted into a shell.
    QVERIFY(c.command.toString().contains(u"WINEPREFIX='"_s));
}

void UmuTest::wrapperGoesInFront()
{
    Umu::Run r = run();
    r.options = LaunchOptions::parse(at(u"bin/wrap"_s) + u" -x %command% -y"_s);
    const Umu::Command c = Umu::build(r);
    QVERIFY(c.ok());
    QCOMPARE(c.command.program, at(u"bin/wrap"_s));
    QCOMPARE(c.command.arguments,
             (QStringList{u"-x"_s, at(u"bin/umu-run"_s), at(u"games/game.exe"_s), u"-y"_s}));
    start(c, at(u"bin"_s));
    QCOMPARE(readFile(at(u"bin/wrapper.txt"_s)), QByteArray("wrapped\n"));
    QCOMPARE(readFile(at(u"bin/args.txt"_s)), (at(u"games/game.exe"_s) + u"\n-y\n"_s).toUtf8());
}

void UmuTest::launchOptionsVariables()
{
    Umu::Run r = run();
    r.options = LaunchOptions::parse(u"MY_VAR=1 GAMEID=other WINEPREFIX=/elsewhere PROTONPATH=/else %command%"_s);
    const Umu::Command c = Umu::build(r);
    QVERIFY(c.ok());
    // Ours stay, once each.
    QCOMPARE(c.command.env.size(), 4);
    start(c, at(u"bin"_s));
    const QByteArray env = readFile(at(u"bin/env.txt"_s));
    QVERIFY(env.contains("GAMEID=umu-lattis"));
    QVERIFY(env.contains("MY_VAR=1\n"));
    QVERIFY(env.contains(("WINEPREFIX=" + at(u"prefix"_s).toUtf8() + "\n")));
    QVERIFY(env.contains("PROTONPATH=/proton\n"));
}

void UmuTest::startFolderIsTheProgramsByDefault()
{
    QVERIFY(QDir().mkpath(at(u"games"_s)));
    const Umu::Command c = Umu::build(run());
    QCOMPARE(c.startDir, at(u"games"_s));
    start(c, at(u"bin"_s));
    QCOMPARE(QFileInfo(QString::fromUtf8(readFile(at(u"bin/cwd.txt"_s)).trimmed())).canonicalFilePath(),
             QFileInfo(at(u"games"_s)).canonicalFilePath());
}

void UmuTest::missingUmu()
{
    Umu::Run r = run();
    r.umuRun.clear();
    const Umu::Command c = Umu::build(r);
    QVERIFY(!c.ok());
    QCOMPARE(c.problem, Umu::missingText());
    QVERIFY(c.problem.contains(u"umu-launcher"_s));
    QVERIFY(c.command.program.isEmpty());
}

void UmuTest::missingProton()
{
    Umu::Run r = run();
    r.protonPath.clear();
    QVERIFY(!Umu::build(r).ok());

    QString problem;
    QVERIFY(Umu::protonPath(u"GE-Proton10-4"_s, Umu::versions({}, m_dir.path(), {}), &problem).isEmpty());
    QVERIFY(problem.contains(u"GE-Proton10-4"_s));
}

void UmuTest::noPfxToReplace_data()
{
    QTest::addColumn<QString>("kind");
    QTest::addColumn<bool>("refused");
    QTest::newRow("none") << u"none"_s << false;
    QTest::newRow("a folder") << u"folder"_s << false;
    QTest::newRow("a link to the prefix itself") << u"self"_s << false;
    QTest::newRow("a link elsewhere") << u"elsewhere"_s << true;
    QTest::newRow("a broken link") << u"broken"_s << true;
    QTest::newRow("a file") << u"file"_s << true;
}

void UmuTest::noPfxToReplace()
{
    QFETCH(QString, kind);
    QFETCH(bool, refused);
    const QString folder = at(u"prefix"_s);
    QVERIFY(QDir().mkpath(folder));
    if (kind == u"folder")
        QVERIFY(QDir().mkpath(folder + u"/pfx"_s));
    else if (kind == u"self")
        QVERIFY(QFile::link(u"."_s, folder + u"/pfx"_s));
    else if (kind == u"elsewhere")
        QVERIFY(QFile::link(at(u"bin"_s), folder + u"/pfx"_s));
    else if (kind == u"broken")
        QVERIFY(QFile::link(u"gone"_s, folder + u"/pfx"_s));
    else if (kind == u"file")
        writeFile(folder + u"/pfx"_s, "x");
    QCOMPARE(!Umu::prefixProblem(folder).isEmpty(), refused);
    QCOMPARE(!Umu::build(run()).ok(), refused);
}

void UmuTest::versionsWithoutSteam()
{
    const QString tools = at(u".local/share/Steam/compatibilitytools.d"_s);
    writeFile(tools + u"/GE-Proton10-4/compatibilitytool.vdf"_s, toolFile(u"GE-Proton10-4"_s, u"GE-Proton10-4"_s));
    writeFile(tools + u"/GE-Proton10-10/compatibilitytool.vdf"_s, toolFile(u"GE-Proton10-10"_s, u"GE-Proton10-10"_s));
    // Valve's Proton can't be told of here, and a steamclient.so alone adds nothing.
    writeFile(at(u".steam/sdk64/steamclient.so"_s), "x");

    const QList<Umu::Version> v = Umu::versions({}, m_dir.path(), {});
    QCOMPARE(v.size(), 3);
    QCOMPARE(v.at(0), (Umu::Version{u"GE-Proton10-10"_s, u"GE-Proton10-10"_s, tools + u"/GE-Proton10-10"_s}));
    QCOMPARE(v.at(1).name, u"GE-Proton10-4"_s);
    QCOMPARE(v.at(2), (Umu::Version{Umu::kLatest, u"umu's Proton (latest)"_s, Umu::kLatest}));

    // With nothing installed, umu's own is the only choice.
    QCOMPARE(Umu::versions({}, at(u"empty"_s), {}).size(), 1);
}

void UmuTest::versionsWithSteam()
{
    const QString steamRoot = at(u"steam"_s);
    SteamState state;
    state.install.kind = SteamInstall::Kind::Native;
    state.install.root = steamRoot;
    SteamManifest experimental;
    experimental.ok = true;
    experimental.app.appId = 1493710;
    experimental.app.name = u"Proton Experimental"_s;
    experimental.app.installed = true;
    experimental.app.installDir = steamRoot + u"/steamapps/common/Proton - Experimental"_s;
    state.manifests.insert(u"1493710"_s, experimental);
    QVERIFY(QDir().mkpath(experimental.app.installDir));
    const QString custom = steamRoot + u"/compatibilitytools.d"_s;
    writeFile(custom + u"/GE-Proton10-4/compatibilitytool.vdf"_s, toolFile(u"GE-Proton10-4"_s, u"GE-Proton10-4"_s));
    state.toolFiles.insert(custom + u"/GE-Proton10-4/compatibilitytool.vdf"_s, {});
    state.customTools = {{u"GE-Proton10-4"_s, u"GE-Proton10-4"_s}};

    // Proton Experimental hangs without Steam's client library.
    QList<Umu::Version> v = Umu::versions(state, m_dir.path(), {});
    QStringList names;
    for (const Umu::Version &version : std::as_const(v))
        names.append(version.name);
    QCOMPARE(names, (QStringList{u"GE-Proton10-4"_s, Umu::kLatest}));

    writeFile(at(u".steam/sdk64/steamclient.so"_s), "x");
    v = Umu::versions(state, m_dir.path(), {});
    names.clear();
    for (const Umu::Version &version : std::as_const(v))
        names.append(version.name);
    QCOMPARE(names, (QStringList{u"proton_experimental"_s, u"GE-Proton10-4"_s, Umu::kLatest}));
    // The names Steam uses become folders for PROTONPATH.
    QString problem;
    QCOMPARE(Umu::protonPath(u"proton_experimental"_s, v, &problem), experimental.app.installDir);
    QVERIFY(problem.isEmpty());
}

void UmuTest::protonPaths()
{
    const QList<Umu::Version> v{{u"GE"_s, u"GE"_s, u"/tools/GE"_s}, {Umu::kLatest, u"umu"_s, Umu::kLatest}};
    QString problem;
    QCOMPARE(Umu::protonPath(u"GE"_s, v, &problem), u"/tools/GE"_s);
    QCOMPARE(Umu::protonPath({}, v, &problem), Umu::kLatest);
    QCOMPARE(Umu::protonPath(Umu::kLatest, v, &problem), Umu::kLatest);
    QVERIFY(problem.isEmpty());
    // A folder given as it is.
    QCOMPARE(Umu::protonPath(at(u"bin"_s), v, &problem), at(u"bin"_s));
    QVERIFY(Umu::protonPath(u"proton_9"_s, v, &problem).isEmpty());
    QVERIFY(!problem.isEmpty());
}

void UmuTest::prefixChoice()
{
    const QString home = m_dir.path();
    const QString compatdata = at(u"steam/steamapps/compatdata/3000000000"_s);
    // Its own folder first, and nothing to write.
    Umu::Prefix p = Umu::prefixFolder(at(u"mine"_s), compatdata, at(u"default"_s), u"Game"_s, home);
    QCOMPARE(p.folder, at(u"mine"_s));
    QVERIFY(!p.remember);
    // Else the one Steam kept the saves in.
    QVERIFY(QDir().mkpath(compatdata));
    p = Umu::prefixFolder({}, compatdata, at(u"default"_s), u"Game"_s, home);
    QCOMPARE(p.folder, compatdata);
    QVERIFY(p.remember);
    // Else the default folder, with the title's name and a number when it's taken.
    p = Umu::prefixFolder({}, {}, at(u"default"_s), u"Game: One"_s, home);
    QCOMPARE(p.folder, at(u"default/Game One"_s));
    QVERIFY(p.remember);
    p = Umu::prefixFolder({}, {}, at(u"default"_s), u"Game: One"_s, home, {at(u"default/Game One"_s)});
    QCOMPARE(p.folder, at(u"default/Game One-2"_s));
    // Else umu's own place.
    p = Umu::prefixFolder({}, at(u"steam/steamapps/compatdata/1"_s), {}, u"Game"_s, home);
    QCOMPARE(p.folder, home + u"/Games/umu/Game"_s);
    QVERIFY(p.remember);
    QCOMPARE(Umu::prefixFolder({}, {}, {}, u"???"_s, home).folder, home + u"/Games/umu/game"_s);
}

void UmuTest::gameFileKey()
{
    // Absent, "steam" and "umu" are the choices; anything else is refused.
    QString error;
    QCOMPARE(GameFields::validate(u"run_with"_s, u"umu"_s, &error), QVariant(u"umu"_s));
    QCOMPARE(GameFields::validate(u"run_with"_s, u"steam"_s, &error), QVariant(u"steam"_s));
    QVERIFY(error.isEmpty());
    QVERIFY(!GameFields::validate(u"run_with"_s, u"wine"_s, &error).isValid());
    QVERIFY(!error.isEmpty());

    const ParsedGameFile parsed = parseGameFile("title = \"X\"\nplatform = \"proton\"\nrun_with = \"umu\"\n", u"x.toml"_s);
    QVERIFY(parsed.ok);
    QCOMPARE(parsed.game.runWith, u"umu"_s);
    QVERIFY(parseGameFile("title = \"X\"\nplatform = \"proton\"\n", u"x.toml"_s).game.runWith.isEmpty());
}

QTEST_GUILESS_MAIN(UmuTest)
#include "umu_test.moc"
