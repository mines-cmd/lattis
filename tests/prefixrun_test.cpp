#include "gameid.h"
#include "launchcommand.h"
#include "prefixrun.h"
#include "steamscan.h"
#include "testfiles.h"

#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using PrefixRun::Problem;

namespace {
// Stands in for umu-run: writes what it was given and where it ran.
const QByteArray kFakeUmu = R"(#!/bin/sh
dir=$(dirname "$0")
printf '%s\n' "$@" > "$dir/args.txt"
pwd > "$dir/cwd.txt"
printf '%s\n' "WINEPREFIX=$WINEPREFIX" "PROTONPATH=$PROTONPATH" "GAMEID=$GAMEID" "PROTON_VERB=$PROTON_VERB" "MY_VAR=$MY_VAR" > "$dir/env.txt"
)";

constexpr qint64 kApp = 620;
constexpr quint32 kShortcut = 3000000000u;
}

class PrefixRunTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void offeredByPlatform_data();
    void offeredByPlatform();
    void steamGame();
    void steamGameWithNoMapping();
    void steamRunProtonGame();
    void listed();
    void umuGame();
    void chosenPrefix();
    void prefixNamedByTheOptions();
    void missingPrefix();
    void unavailablePrefix();
    void missingProton();
    void missingUmu();
    void onlyTheOptionsVariables();
    void verb();
    void spacesStayWhole();

private:
    QString at(const QString &relative) const { return m_dir.path() + u'/' + relative; }
    QString compatdata(qint64 id, const QString &library = u"steam"_s) const
    {
        return at(library + u"/steamapps/compatdata/%1"_s.arg(id));
    }
    // A prefix Proton has set up, in Steam's layout.
    static void make(const QString &folder) { QVERIFY(QDir().mkpath(folder + u"/pfx/drive_c"_s)); }
    static Game game(const QString &platform, const QString &id = u"game-1"_s)
    {
        Game g;
        g.id = id;
        g.title = u"Game"_s;
        g.platform = platform;
        return g;
    }
    static Game steam() { return game(kSteamPlatform, GameId::forSteamApp(kApp)); }
    static GameFile protonFile()
    {
        GameFile f;
        f.platform = kProtonPlatform;
        f.proton = u"GE"_s;
        f.shortcut = kShortcut;
        return f;
    }
    PrefixRun::Target target(const Game &g, const GameFile &f) const
    {
        return PrefixRun::target(g, f, m_steam, m_versions, m_dir.path());
    }
    // Runs the command as GameRunner would: the cleaned environment plus the command's.
    void start(const Umu::Command &command);
    QByteArray ran(const QString &file) const { return readFile(at(u"bin/"_s + file)); }

    QTemporaryDir m_dir;
    SteamState m_steam;
    QList<Umu::Version> m_versions;
};

void PrefixRunTest::init()
{
    QDir(m_dir.path()).removeRecursively();
    QVERIFY(QDir().mkpath(m_dir.path()));
    writeFile(at(u"bin/umu-run"_s), kFakeUmu, true);
    writeFile(at(u"tools/trainer.exe"_s), "x");
    m_steam = {};
    m_steam.libraries = {at(u"steam/steamapps"_s), at(u"second/steamapps"_s)};
    m_steam.compatTools = {{kApp, u"GE"_s}, {0, u"Default"_s}};
    m_versions = {{u"GE"_s, u"GE"_s, u"/tools/GE"_s}, {u"Default"_s, u"Default"_s, u"/tools/Default"_s},
                  {Umu::kLatest, u"umu"_s, Umu::kLatest}};
}

void PrefixRunTest::start(const Umu::Command &command)
{
    QVERIFY2(command.ok(), qPrintable(command.problem));
    QProcess process;
    process.setProgram(command.command.program);
    process.setArguments(command.command.arguments);
    process.setWorkingDirectory(command.startDir);
    QProcessEnvironment env;
    for (const QString &var : programEnvironment({u"PATH=/usr/bin:/bin"_s, u"HOME="_s + m_dir.path()},
                                                 command.command.env))
        env.insert(var.left(var.indexOf(u'=')), var.mid(var.indexOf(u'=') + 1));
    process.setProcessEnvironment(env);
    process.start();
    QVERIFY(process.waitForFinished(10000));
    QCOMPARE(process.exitCode(), 0);
}

void PrefixRunTest::offeredByPlatform_data()
{
    QTest::addColumn<QString>("platform");
    QTest::addColumn<QString>("id");
    QTest::addColumn<bool>("offered");
    QTest::newRow("Steam") << kSteamPlatform << GameId::forSteamApp(kApp) << true;
    QTest::newRow("Proton") << kProtonPlatform << u"proton-1"_s << true;
    QTest::newRow("Epic") << kEpicPlatform << u"epic-1"_s << false;
    QTest::newRow("Linux") << kLinuxPlatform << u"linux-1"_s << false;
    QTest::newRow("emulated") << u"switch"_s << u"switch-1"_s << false;
    QTest::newRow("Steam without an app id") << kSteamPlatform << u"by-hand"_s << false;
}

void PrefixRunTest::offeredByPlatform()
{
    QFETCH(QString, platform);
    QFETCH(QString, id);
    QFETCH(bool, offered);
    const Game g = game(platform, id);
    QCOMPARE(PrefixRun::offered(g), offered);
    if (!offered)
        QCOMPARE(target(g, {}).problem, Problem::NotOffered);
}

void PrefixRunTest::steamGame()
{
    make(compatdata(kApp, u"second"_s));
    // The file's Proton may still be waiting for Steam to close.
    GameFile file;
    file.proton = u"Default"_s;
    const PrefixRun::Target t = target(steam(), file);
    QVERIFY2(t.ok(), qPrintable(t.problemText));
    QCOMPARE(t.prefixFolder, compatdata(kApp, u"second"_s));
    QCOMPARE(t.protonPath, u"/tools/GE"_s);
    QCOMPARE(t.layout, GamePrefix::Layout::Steam);
    QCOMPARE(t.gameId, steam().id);
}

void PrefixRunTest::steamGameWithNoMapping()
{
    make(compatdata(kApp));
    m_steam.compatTools.remove(kApp);
    QCOMPARE(target(steam(), {}).protonPath, u"/tools/Default"_s);

    m_steam.compatTools.clear();
    const PrefixRun::Target t = target(steam(), {});
    QCOMPARE(t.problem, Problem::NoProton);
    QVERIFY(t.problemText.contains(u"Game"_s));
}

void PrefixRunTest::steamRunProtonGame()
{
    make(compatdata(kShortcut));
    GameFile file = protonFile();
    PrefixRun::Target t = target(game(kProtonPlatform), file);
    QVERIFY2(t.ok(), qPrintable(t.problemText));
    QCOMPARE(t.prefixFolder, compatdata(kShortcut));
    QCOMPARE(t.protonPath, u"/tools/GE"_s);

    file.proton.clear();
    QCOMPARE(target(game(kProtonPlatform), file).protonPath, u"/tools/Default"_s);
    m_steam.compatTools.clear();
    QCOMPARE(target(game(kProtonPlatform), file).problem, Problem::NoProton);
}

void PrefixRunTest::listed()
{
    // A Steam game with a Proton of its own, or with a prefix: a native one has neither.
    QVERIFY(PrefixRun::listed(steam(), m_steam));
    m_steam.compatTools.remove(kApp);
    QVERIFY(!PrefixRun::listed(steam(), m_steam));
    make(compatdata(kApp, u"second"_s));
    QVERIFY(PrefixRun::listed(steam(), m_steam));

    QVERIFY(PrefixRun::listed(game(kProtonPlatform), {}));
    QVERIFY(!PrefixRun::listed(game(kLinuxPlatform), m_steam));
}

void PrefixRunTest::umuGame()
{
    // One switched from Steam keeps its compatdata folder, which is never written to prefix_dir.
    make(compatdata(kShortcut));
    GameFile file = protonFile();
    file.runWith = Umu::kRunWith;
    file.proton.clear();
    PrefixRun::Target t = target(game(kProtonPlatform), file);
    QVERIFY2(t.ok(), qPrintable(t.problemText));
    QCOMPARE(t.prefixFolder, compatdata(kShortcut));
    QCOMPARE(t.protonPath, Umu::kLatest);

    // Without Steam, in umu's own layout.
    m_steam = {};
    const QString folder = at(u"prefixes/Game"_s);
    QVERIFY(QDir().mkpath(folder + u"/drive_c"_s));
    QVERIFY(QFile::link(u"."_s, folder + u"/pfx"_s));
    file.prefixDir = u"~/prefixes/Game"_s;
    t = target(game(kProtonPlatform), file);
    QVERIFY2(t.ok(), qPrintable(t.problemText));
    QCOMPARE(t.prefixFolder, folder);
    QCOMPARE(t.layout, GamePrefix::Layout::Umu);
    QVERIFY(PrefixRun::command(t, at(u"bin/umu-run"_s), at(u"tools/trainer.exe"_s)).ok());
}

void PrefixRunTest::chosenPrefix()
{
    make(compatdata(kShortcut));
    make(at(u"mine"_s));
    GameFile file = protonFile();
    file.prefixDir = at(u"mine"_s);
    QCOMPARE(target(game(kProtonPlatform), file).prefixFolder, at(u"mine"_s));
}

void PrefixRunTest::prefixNamedByTheOptions()
{
    make(at(u"named"_s));
    GameFile file = protonFile();
    file.launchOptions = u"STEAM_COMPAT_DATA_PATH="_s + at(u"named"_s) + u" %command%"_s;
    QCOMPARE(target(game(kProtonPlatform), file).prefixFolder, at(u"named"_s));

    file.launchOptions = u"STEAM_COMPAT_DATA_PATH=$ELSEWHERE %command%"_s;
    QCOMPARE(target(game(kProtonPlatform), file).problem, Problem::UnknownPrefix);
}

void PrefixRunTest::missingPrefix()
{
    PrefixRun::Target t = target(steam(), {});
    QCOMPARE(t.problem, Problem::MissingPrefix);
    QVERIFY(t.problemText.contains(u"Run Game once first"_s));

    // A chosen folder is there before the game ever runs.
    QVERIFY(QDir().mkpath(at(u"mine"_s)));
    GameFile file = protonFile();
    file.prefixDir = at(u"mine"_s);
    t = target(game(kProtonPlatform), file);
    QCOMPARE(t.problem, Problem::MissingPrefix);
    const Umu::Command c = PrefixRun::command(t, at(u"bin/umu-run"_s), at(u"tools/trainer.exe"_s));
    QCOMPARE(c.problem, t.problemText);
    QVERIFY(c.command.program.isEmpty());
    QVERIFY(QDir(at(u"mine"_s)).isEmpty());
}

void PrefixRunTest::unavailablePrefix()
{
    GameFile file = protonFile();
    file.prefixDir = at(u"no drive/here"_s);
    const PrefixRun::Target t = target(game(kProtonPlatform), file);
    QCOMPARE(t.problem, Problem::UnavailablePrefix);
    QVERIFY(t.problemText.contains(u"~/no drive/here"_s));
}

void PrefixRunTest::missingProton()
{
    make(compatdata(kApp));
    m_steam.compatTools.insert(kApp, u"GE-Proton10-4"_s);
    const PrefixRun::Target t = target(steam(), {});
    QCOMPARE(t.problem, Problem::MissingProton);
    QVERIFY(t.problemText.contains(u"GE-Proton10-4"_s));
    QVERIFY(!PrefixRun::command(t, at(u"bin/umu-run"_s), at(u"tools/trainer.exe"_s)).ok());
}

void PrefixRunTest::missingUmu()
{
    make(compatdata(kApp));
    const Umu::Command c = PrefixRun::command(target(steam(), {}), QString(), at(u"tools/trainer.exe"_s));
    QCOMPARE(c.problem, Umu::missingText());
}

void PrefixRunTest::onlyTheOptionsVariables()
{
    make(compatdata(kApp));
    GameFile file;
    file.launchOptions = u"MY_VAR=1 PROTON_VERB=waitforexitandrun WINEPREFIX=/elsewhere mangohud %command% -windowed"_s;
    const Umu::Command c =
        PrefixRun::command(target(steam(), file), at(u"bin/umu-run"_s), at(u"tools/trainer.exe"_s));
    QCOMPARE(c.command.program, at(u"bin/umu-run"_s));
    QCOMPARE(c.command.arguments, QStringList{at(u"tools/trainer.exe"_s)});
    QCOMPARE(c.startDir, at(u"tools"_s));
    start(c);
    const QByteArray env = ran(u"env.txt"_s);
    QVERIFY(env.contains("MY_VAR=1\n"));
    QVERIFY(env.contains("PROTON_VERB=runinprefix\n"));
    QVERIFY(env.contains("GAMEID=" + Umu::gameIdFor(steam().id).toUtf8() + "\n"));
    QVERIFY(env.contains(("WINEPREFIX=" + compatdata(kApp) + u'\n').toUtf8()));

    file.launchOptions = u"MY_VAR=\"open %command%"_s;
    QCOMPARE(target(steam(), file).problem, Problem::BadOptions);
}

void PrefixRunTest::verb()
{
    // A mod manager's own prefix, which the default verb has to create.
    PrefixRun::Target t;
    t.gameId = u"manager"_s;
    t.prefixFolder = at(u"own"_s);
    t.protonPath = u"/tools/GE"_s;
    start(PrefixRun::command(t, at(u"bin/umu-run"_s), at(u"tools/trainer.exe"_s), QString()));
    QVERIFY(ran(u"env.txt"_s).contains("PROTON_VERB=\n"));
}

void PrefixRunTest::spacesStayWhole()
{
    m_steam.libraries = {at(u"My Library/steamapps"_s)};
    make(compatdata(kApp, u"My Library"_s));
    const QString program = at(u"My Tools/$HOME's trainer.exe"_s);
    writeFile(program, "x");
    start(PrefixRun::command(target(steam(), {}), at(u"bin/umu-run"_s), program));
    QCOMPARE(ran(u"args.txt"_s), (program + u'\n').toUtf8());
    QVERIFY(ran(u"env.txt"_s).contains(("WINEPREFIX=" + compatdata(kApp, u"My Library"_s) + u'\n').toUtf8()));
    QCOMPARE(QFileInfo(QString::fromUtf8(ran(u"cwd.txt"_s).trimmed())).canonicalFilePath(),
             QFileInfo(at(u"My Tools"_s)).canonicalFilePath());
}

QTEST_GUILESS_MAIN(PrefixRunTest)
#include "prefixrun_test.moc"
