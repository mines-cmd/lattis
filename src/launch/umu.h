#pragma once

#include "launchcommand.h"
#include "launchoptions.h"
#include "steamscan.h"

#include <QList>
#include <QString>
#include <QStringList>

// See docs/code/launch.md.
namespace Umu {
inline const QString kRunWith = QStringLiteral("umu");
inline const QString kLatest = QStringLiteral("UMU-Latest");

// A GAMEID per game: Proton names its windows `steam_app_<what follows "umu-">`, so a shared one groups all games in
// the dock. Not a bare number, which could be a real Steam app's and get its protonfixes.
QString gameIdFor(const QString &id);
// `umu-run` in the folders of a PATH value; empty when it isn't there.
QString find(const QString &path);
// What to say when it isn't.
QString missingText();

struct Version
{
    QString name;        // what a game file's `proton` holds; kLatest for umu's own
    QString displayName;
    QString path;        // PROTONPATH; kLatest for umu's own

    bool operator==(const Version &) const = default;
};

// The Protons a game run with umu can use: Valve's from Steam's folders (only while ~/.steam/sdk64/steamclient.so
// is there, or Proton Experimental hangs), those in compatibilitytools.d with Steam or without it, and umu's own.
QList<Version> versions(const SteamState &steam, const QString &home,
                        const QStringList &systemToolDirs = SteamLocations().systemToolDirs);
// PROTONPATH for a game's `proton` (a name from versions(), an absolute folder, or empty for umu's own).
// Empty with `problem` set when the name isn't one of them.
QString protonPath(const QString &name, const QList<Version> &versions, QString *problem);

struct Prefix
{
    QString folder;
    // The folder came from the default folder or umu's own place, so it is written to prefix_dir.
    bool remember = false;
};
// `chosen` is the game's prefix_dir resolved; `compatdata` the folder Steam would use for its shortcut.
Prefix prefixFolder(const QString &chosen, const QString &compatdata, const QString &defaultParent,
                    const QString &title, const QString &home, const QStringList &used = {});
// Why a folder can't be given to umu: it replaces a `pfx` link with one to the folder itself, so a `pfx`
// that is a link elsewhere (or a file) mustn't be there. Empty when it can be run.
QString prefixProblem(const QString &folder);

struct Run
{
    QString umuRun;       // find()'s answer
    QString exe;
    QString startDir;     // empty = the program's folder
    QString prefixFolder; // WINEPREFIX, in every layout
    QString protonPath;   // protonPath()'s answer
    LaunchOptions::Parts options;
    QString gameId;       // the library's id
    QString verb{};       // PROTON_VERB; empty = the options' or umu's default
};

struct Command
{
    LaunchCommand command;
    QString startDir;
    QString problem; // set = nothing to run

    bool ok() const { return problem.isEmpty(); }
};

// `<our variables, the options'> <wrapper> umu-run <exe> <args>`; our WINEPREFIX, PROTONPATH, GAMEID and verb win
// over the same names in the launch options. Run it with programEnvironment() in startDir.
Command build(const Run &run);
}
