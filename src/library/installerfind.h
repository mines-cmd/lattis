#pragma once

#include <QList>
#include <QSet>
#include <QString>

// See docs/code/library.md.
namespace InstallerFind {
// A program an installer may have made for the game.
struct Candidate
{
    QString exe;       // a Linux path
    QString startDir;  // the shortcut's working folder; empty when it gave none or it isn't there
    QString arguments; // the shortcut's
    bool shortcut = false; // a shortcut the installer made points at it
    double score = 0;      // how close its name (or its folder's) is to the title, 0 to 1
    qint64 size = 0;
};

// Not a program to run the game with: an uninstaller, installer, redistributable or crash reporter, by file name.
bool excludedName(const QString &fileName);

// A Windows path ("C:\Games\Game.exe", "z:\home\me") as a Linux one, matching names without regard to case the way
// Wine does. `driveC` is the prefix's drive_c folder; other letters follow its dosdevices links. Empty when nothing
// is there.
QString hostPath(const QString &driveC, const QString &windowsPath);

// Every .exe in the prefix's drive_c (not Windows' own, Wine's or the system's folders) and in `installFolder` when it
// is somewhere else. Taken before the installer runs and after it.
QSet<QString> listPrograms(const QString &prefixFolder, const QString &installFolder);

// The programs to offer, best first: the targets of the shortcuts the installer made (Start Menu, the desktops, the
// install folder), then the programs that weren't in `before`. Both leave out what excludedName() and a
// redistributable's folder rule, and the shortcuts only keep targets that exist. A shortcut named like a manual or
// an uninstaller comes after the others.
QList<Candidate> candidates(const QString &prefixFolder, const QString &installFolder, const QString &title,
                            const QSet<QString> &before);

// The folder the installed game lives in, for install_dir: `gameFolder` (the install folder's own) when the program is
// inside it; else the first folder under Program Files, "GOG Games" or "Games" in the prefix's drive_c (the first
// folder under drive_c for any other); else the program's own folder.
QString installDirFor(const QString &exe, const QString &gameFolder, const QString &prefixFolder);
}
