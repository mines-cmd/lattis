#pragma once

#include "game.h"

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
};

Owner owner(const Game &game);

QStringList folders(const Owner &owner, const QStringList &steamLibraries);
QString folder(const Owner &owner, const QStringList &steamLibraries);

using Lookup = std::function<QString(const Game &)>;
Lookup lookup(const QStringList &steamLibraries);

enum class Layout {
    Steam, // <folder>/pfx/drive_c
    Umu,   // <folder>/drive_c, pfx a link to the folder
    Wine,  // <folder>/drive_c, no pfx
};

Layout layout(const QString &folder);
QString winePrefix(const QString &folder);
QString driveC(const QString &folder);
}
