#pragma once

#include "gameprefix.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

#include <functional>

#include <unistd.h>

// See docs/code/library.md.
namespace PrefixCheck {
struct Context
{
    QString home;
    QString dataDir;
    QString steamRoot;
    QStringList steamLibraries; // their steamapps folders
    // The Proton version the game will run with, and what that Proton writes in a prefix's `version`
    // file (SteamScan::prefixVersion()); empty = not known, so nothing is said about versions.
    QString protonName;
    QString protonVersion;
    // Tests stand in for these.
    uint user = ::geteuid();
    std::function<QByteArray(const QString &)> fileSystem;
    bool noLinks = false; // as on FAT and exFAT
    bool noColons = false;
};

enum class Content {
    Missing, // not made yet: becomes a new prefix
    Empty,   // the same, in a folder that's there
    Prefix,  // used as it is
};

struct Result
{
    // The prefix folder, absolute: picking its pfx or drive_c gives the folder holding it.
    QString folder;
    QString problem; // why it's refused; empty = it can be used
    Content content = Content::Missing;
    GamePrefix::Layout layout = GamePrefix::Layout::Steam;
    QStringList warnings; // it can be used, but say so
    bool versionWarned = false; // one of them is about the Proton that used it last

    bool ok() const { return problem.isEmpty(); }
    // A plain Wine prefix: before it's saved the user chooses to use a copy or this one, and
    // linkForProton() is run on whichever it is.
    bool wine() const { return ok() && content == Content::Prefix && layout == GamePrefix::Layout::Wine; }
};

// A folder asked for as a game's prefix_dir. Reads, and makes and removes a few files to try the drive;
// nothing of the user's is changed and the folder itself isn't made.
Result check(const QString &written, const Context &context);
// The folder asked for as [steam] prefix_folder, which keeps prefixes and so may hold anything.
Result checkParent(const QString &written, const Context &context);

bool isPrefix(const QString &folder);
// The path with the links in the part of it that exists followed, so two names of a folder compare equal.
// Whether the path is the folder or inside it, links followed.
bool within(const QString &path, const QString &folder);
QString resolved(const QString &path);
// What running a prefix last used by `last` (as its `version` file has it) with context.protonVersion does.
QString versionWarning(const QString &last, const Context &context);
// Why a game's own prefix folder mustn't be deleted for what's in it: no pfx/drive_c, or something at its top
// that Proton didn't put there. Worded to follow "It stays: "; empty = nothing in it is in the way.
QString removalRefusal(const QString &folder);
// What to say about a folder on a drive a prefix may stop working on; empty for any other.
QString driveWarning(const QString &folder, const Context &context, bool keepsPrefixes);
// The user folder linkForProton() would link users/steamuser to; empty when it makes no such link.
QString userToLink(const QString &folder, const QString &systemUser);

// Makes the folder, parents included. `made` gets what wasn't there, the folder itself last.
QString create(const QString &folder, QStringList *made = nullptr);
// Takes back what create() made, if it's still empty.
void removeCreated(const QStringList &made);

// What a plain Wine prefix needs to run through Steam: pfx linking to the folder, so Proton uses it,
// and, with no users/steamuser, a link under that name to the user folder in use, so the saves are seen.
// Only on the user's choice.
QString linkForProton(const QString &folder, const QString &systemUser);

// A folder name for a game's title; empty when nothing of it is left.
QString folderName(const QString &title);
// <parent>/<name>, or <name>-2 and so on while it's there or in `used`.
QString freeFolder(const QString &parent, const QString &name, const QStringList &used);
}
