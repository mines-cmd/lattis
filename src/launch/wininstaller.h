#pragma once

#include "launchoptions.h"
#include "umu.h"

#include <QString>
#include <QStringList>

// See docs/code/launch.md.
namespace WinInstaller {
// A running installer's session key is this plus the game's id.
inline const QString kKeyPrefix = QStringLiteral("installer:");

enum class Kind {
    Other, // any installer without a command line Lattis knows
    Inno,  // Inno Setup
    Nsis,  // Nullsoft's
};

// A file name that looks like an installer's: setup*, install*, *_setup*, *installer*.
bool nameLooksLikeInstaller(const QString &fileName);
// Which installer made the file, by the signatures in its first megabytes (never by its name).
Kind kindOf(const QString &path);
// The name pattern or a signature.
bool looksLikeInstaller(const QString &path);

// "setup_beneath_a_steel_sky_1.0_(20270).exe" -> "Beneath a Steel Sky". Empty when nothing is left ("setup.exe").
QString titleFromName(const QString &fileName);

// The folder as Wine sees it: Z: is the Linux root.
QString winePath(const QString &hostPath);

struct Arguments
{
    QStringList list;
    // The folder the installer will use. NSIS has the folder's repeated spaces collapsed to one, so the game
    // is in this one, not the one asked for.
    QString folder;
};
// Empty `folder` or Kind::Other: no folder argument. `showWindows` off adds the silent switches, for Inno and NSIS only.
Arguments arguments(Kind kind, const QString &folder, bool showWindows);

struct Run
{
    QString umuRun;
    QString installer;
    Kind kind = Kind::Other;
    QString folder;      // where the game should go, a Linux path
    bool showWindows = true;
    QString prefixFolder; // WINEPREFIX
    QString protonPath;   // Umu::protonPath()'s answer
    QString gameId;       // the library's id
};

// `umu-run <installer> <arguments>` as Umu::build() makes it, with no menu entries made by the installer
// (WINEDLLOVERRIDES=winemenubuilder.exe=d) and umu's default verb, which makes or upgrades the prefix.
Umu::Command build(const Run &run, QString *folder = nullptr);
}
