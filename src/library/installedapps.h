#pragma once

#include "emulators.h"

#include <QList>
#include <QString>
#include <QStringList>

// See docs/code/library.md.
namespace InstalledApps {
struct App
{
    enum class Kind { Flatpak, AppImage };

    Kind kind = Kind::Flatpak;
    // The app id, or the AppImage's file.
    QString id;
    QString title;
    // The icon's file; empty when the app has none.
    QString icon;
    // Listed under Games.
    bool game = false;
};

// Reads files only: no program is run, an AppImage least of all. `ownAppImage` is the running Lattis.
QList<App> list(const InstallLocations &where, const QList<EmulatorDef> &emulators,
                const QString &ownAppImage = {});

// One installed Flatpak; an empty id when it isn't one or has no menu entry.
App flatpak(const QString &appId, const InstallLocations &where);

// The app id when `path` is a Flatpak's exported launcher, empty otherwise.
QString exportedLauncherId(const QString &path, const QStringList &flatpakDirs);

// A title from an AppImage's file name, without its version and architecture.
QString appImageTitle(const QString &fileName);
}
