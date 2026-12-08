#pragma once

#include <QList>
#include <QString>
#include <QStringList>

#include <functional>
#include <utility>

// See docs/code/core.md.
namespace Uninstall {
struct Places
{
    QString home;
    QString dataDir;
    QString steamRoot;
    QStringList steamLibraries;
    QStringList userDirs;
    // Flatpak's user and system folders (the ones holding app/ and exports/).
    QStringList flatpakDirs;
    QList<std::pair<QString, QString>> otherGames;
    // The one folder that may be outside the home and Steam's libraries: a game's own prefix_dir, once the
    // caller has found nothing but a prefix in it.
    QString ownPrefix;
};

QString refusal(const QString &folder, const Places &places);
// The title of one of `places.otherGames` that is the folder or inside it; empty for none.
QString holder(const QString &folder, const Places &places);

using Trash = std::function<bool(const QString &path, QString *error)>;
bool systemTrash(const QString &path, QString *error);

// Whether the trash would take a folder, asked without moving it.
using CanTrash = std::function<bool(const QString &path)>;
bool systemCanTrash(const QString &path);

struct Removal
{
    QString error;
    bool needsPermanent = false; // there's no trash for it; only deleting it for good would do
};

Removal remove(const QString &folder, bool permanent, const Trash &trash);
}
