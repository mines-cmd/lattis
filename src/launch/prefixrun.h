#pragma once

#include "game.h"
#include "gamefile.h"
#include "gameprefix.h"
#include "launchoptions.h"
#include "umu.h"

#include <QList>
#include <QString>

// See docs/code/launch.md.
namespace PrefixRun {
// A program's session is keyed with this and a number.
inline const QString kKeyPrefix = QStringLiteral("prefix-run:");
// Joins whatever already runs in the prefix. umu's default verb would first wait for it all to end.
inline const QString kRunInPrefix = QStringLiteral("runinprefix");

enum class Problem {
    None,
    NotOffered,        // not a Windows game Lattis runs programs for
    NoProton,          // none set, so it has no prefix either
    UnknownPrefix,     // its launch options name the prefix in a way only a shell can follow
    UnavailablePrefix, // a chosen folder on a drive that isn't there
    MissingPrefix,     // the game has to run once first
    MissingProton,     // the build it runs with isn't installed
    BadOptions,
};

struct Target
{
    QString gameId{};       // what GAMEID is made from
    QString prefixFolder{}; // WINEPREFIX
    QString protonPath{};   // PROTONPATH
    GamePrefix::Layout layout = GamePrefix::Layout::Steam;
    LaunchOptions::Parts options{}; // target() fills only the variables
    Problem problem = Problem::None;
    QString problemText{};

    bool ok() const { return problem == Problem::None; }
};

// Whether the action is for this game at all, by its platform alone: cheap enough for a menu.
bool offered(const Game &game);
// Whether the game's menu has it: offered(), less the Steam games with no sign of Proton (native Linux builds look
// like that). Looks for the prefix, so not for before the first frame.
bool listed(const Game &game, const SteamState &steam);
// `file` is the game's file (empty for a Steam game without one), `versions` Umu::versions()'s answer.
Target target(const Game &game, const GameFile &file, const SteamState &steam, const QList<Umu::Version> &versions,
              const QString &home);
// An empty verb leaves umu's default, which is what creates and upgrades a prefix.
Umu::Command command(const Target &target, const QString &umuRun, const QString &program,
                     const QString &verb = kRunInPrefix);
}
