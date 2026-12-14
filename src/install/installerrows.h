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
    // The updates the user skipped, shaped like `updates`.
    QVariantList skipped;
};

// The text the UI shows for an update's version: the release tag, or the asset date when it has no tag.
QString versionOf(const InstallJobs::Update &update);

Rows build(const InstallJobs &jobs, const QList<InstallGameTarget> &games, bool flatpakAvailable);
}
