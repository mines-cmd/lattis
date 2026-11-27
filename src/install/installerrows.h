#pragma once

#include "installjobs.h"

#include <QVariantMap>

// See docs/code/install.md.

// The Installer's state as the maps QML reads (Installer's emulators, updates and games).
namespace InstallerRows {
struct Rows
{
    QVariantMap emulators;
    QVariantList updates;
    QVariantMap games;
};

Rows build(const InstallJobs &jobs, const QList<InstallGameTarget> &games, bool flatpakAvailable);
}
