#pragma once

#include "game.h"

#include <QDir>
#include <QString>
#include <QStringList>

#include <functional>

// See docs/code/library.md.
namespace GamePrefix {
// Whose prefix is asked for: a game's, or a mod manager's (no id).
struct Owner
{
    QString id;
    QString platform; // empty = Steam, whose game files may leave it out
    quint32 shortcut = 0;
    QString chosen{}; // a Proton game's own folder (customFolder()), instead of Steam's
    // The launch options set the prefix: Steam's folder isn't it, and `chosen` is empty when theirs isn't plain.
    bool ownVariable = false;
};

Owner owner(const Game &game, const QString &home = QDir::homePath());
// For a Proton game with no folder of its own chosen: the one its launch options name.
void followOwnVariable(Owner &owner, const QString &launchOptions, const QString &home);

// A prefix_dir as written, absolute: ~ filled in. Empty for none, or a relative path.
QString customFolder(const QString &written, const QString &home);

QStringList folders(const Owner &owner, const QStringList &steamLibraries);
QString folder(const Owner &owner, const QStringList &steamLibraries);

// Whether a prefix folder can be used now: it's there, or only it is missing (a first run). False with
// its parent missing too, as when a drive isn't mounted, or with something else in its place.
bool available(const QString &folder);
// The /etc/fstab mount point holding the folder that isn't mounted now; empty when there's none.
// LATTIS_FSTAB and LATTIS_MOUNTINFO stand in for the two files.
QString unmountedPoint(const QString &folder);

using Lookup = std::function<QString(const Game &)>;
Lookup lookup(const QStringList &steamLibraries, const QString &home = QDir::homePath());

enum class Layout {
    Steam, // <folder>/pfx/drive_c
    Umu,   // <folder>/drive_c, pfx a link to the folder
    Wine,  // <folder>/drive_c, no pfx
};

Layout layout(const QString &folder);
QString winePrefix(const QString &folder);
QString driveC(const QString &folder);

// The user folders in drive_c/users: not Public, and a link to a sibling counts as that sibling. steamuser first.
QStringList users(const QString &driveC);
// The user folder the game uses: where steamuser is or leads, else `systemUser`'s, else the first.
QString user(const QString &driveC, const QString &systemUser);
// Where a restore puts what a backup had in users/<name>: there if the prefix has it, else in user().
QString userFor(const QString &driveC, const QString &name, const QString &systemUser);
// `path` in the prefix at `winePrefix` without its aliases (umu's pfx link, a user folder that is a link
// to its sibling), so the same files have one name.
QString realPath(const QString &winePrefix, const QString &path);
}
