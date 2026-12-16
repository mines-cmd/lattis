#pragma once

#include <QByteArray>
#include <QImage>
#include <QString>
#include <QStringList>

// See docs/code/library.md.
namespace ManagerIcon {
// The largest icon of the first icon group in a Windows program's resources; null when there is none
// or the file isn't a PE.
QImage fromExe(const QString &exe);

struct Entry
{
    QStringList exec;
    QString icon;
    QString name;
    QStringList categories;
    bool noDisplay = false;
};

Entry parseDesktop(const QByteArray &text);
// The file an entry's Icon names, looked up in `iconDirs`; empty when there is none.
QString resolveIcon(const QString &name, const QStringList &iconDirs);
// An icon file as an image, an SVG rendered at the largest size the app uses.
QImage loadIcon(const QString &path);
// Whether the entry starts `program`: a path, a bare command, or a Flatpak app id.
bool launches(const Entry &entry, const QString &program);

// Whether any .desktop entry in `appDirs` (the system's and the user's when empty) launches `program`.
bool hasDesktop(const QString &program, const QStringList &appDirs = {});

// The icon of the .desktop entry that launches `program`, looked up in `appDirs` (applications folders)
// and `iconDirs` (icon theme roots); the system's and the user's when empty.
QImage fromDesktop(const QString &program, const QStringList &appDirs = {}, const QStringList &iconDirs = {});

// The PNG of a manager's icon under `cacheDir`, made on the first call; empty when the program has none.
QString cached(const QString &cacheDir, const QString &id, const QString &program, bool proton);
void forget(const QString &cacheDir, const QString &id);
}
