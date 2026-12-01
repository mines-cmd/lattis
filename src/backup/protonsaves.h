#pragma once

#include "backuparchive.h"
#include "game.h"
#include "gameprefix.h"

#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>

// See docs/code/backup.md.
namespace ProtonSaves {
struct Prefix
{
    QString path;
    QString root;            // where drive_c and the registry are: "pfx/", or "" in umu and Wine prefixes
    QSet<QString> protonFiles;
    QStringList gameFolders; // the games' own, relative to `path`

    // `installDirs`: where games are installed; those inside the prefix are left out.
    static std::optional<Prefix> read(const QString &path, const QStringList &installDirs = {});
};

// Where the Proton games' own files are.
QStringList installDirs(const QList<Game> &games);

enum class Entry {
    Save,   // backed up
    Proton, // Proton's: left out, and carried over from the current prefix on a restore
    Drop,   // neither (locks, old registry copies, temporary files)
};

Entry classify(const Prefix &prefix, const QString &relative, bool isFolder, const QString &linkTarget);

Archive::Skip skip(const Prefix &prefix);

QStringList carryOver(const Prefix &prefix);

// Rearranges what a whole-prefix backup extracted into `staging` to the layout and user folder of the
// prefix it is about to replace. An error, or nothing.
QString adapt(const QString &staging, const Prefix &current, const QString &systemUser);

// Something of the prefix that may be the user's and isn't backed up.
struct LeftOut
{
    enum class Why {
        Game,      // a game's own files
        LinkedOut, // a folder that is a link leading outside the prefix
        OldDriveC, // a drive_c beside the pfx the game uses
    };
    Why why = Why::Game;
    QString path; // relative to the prefix folder

    bool operator==(const LeftOut &) const = default;
};

QList<LeftOut> leftOut(const Prefix &prefix);
// Sentences for the user, one a line; empty when nothing is.
QString leftOutText(const QList<LeftOut> &left);

struct SaveFile
{
    QString path;
    qint64 size = 0;

    bool operator==(const SaveFile &) const = default;
};

enum class Skipped {
    No,
    NeverLaunched,
    Uninstalled,
    Unlisted,      // its Proton doesn't write tracked_files
    NotRun,        // a Wine prefix Proton hasn't run, so nothing says which files are Proton's
    Unfilled,      // a folder made for a prefix, with nothing in it until the first launch
    OwnVariable,   // the launch options set the prefix in a way only a shell could follow
};

// Why such a game's prefix isn't backed up (all but NeverLaunched and Uninstalled), for the user; else nothing.
QString notCoveredText(Skipped skipped);

struct GameSaves
{
    QString gameId;
    quint32 shortcut = 0;
    QString prefix;
    Skipped skipped = Skipped::No;
    QStringList installDirs;
    QList<SaveFile> files;
    QList<LeftOut> leftOut;
    qint64 bytes = 0;
};

GameSaves locate(const Game &game, const QString &folder, const QStringList &installDirs = {});

void addFiles(GameSaves &saves);

QList<GameSaves> find(const QList<Game> &games, const GamePrefix::Lookup &prefixOf);
}
