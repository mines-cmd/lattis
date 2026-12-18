#pragma once

#include "steamlocate.h"
#include "steampresets.h"
#include "steamshortcuts.h"
#include "gameupdate.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

// See docs/code/steam.md.
struct SteamStamp
{
    qint64 mtimeMs = 0;
    qint64 size = -1;

    bool operator==(const SteamStamp &) const = default;
};

struct SteamApp
{
    qint64 appId = 0;
    QString name;
    QString installDir;
    bool installed = false;
    qint64 sizeBytes = 0;
    GameUpdate update = GameUpdate::None;
    qint64 updateBytes = 0;
    int updatePercent = -1;     // as Steam shows it; -1 while update is None, or when Steam wrote no sizes

    bool operator==(const SteamApp &) const = default;
};

struct SteamAppConfig
{
    int playMinutes = -1;  // Playtime; -1 when Steam has none (never played on this account)
    qint64 lastPlayed = 0;
    QString launchOptions;

    bool operator==(const SteamAppConfig &) const = default;
};

struct CompatTool
{
    QString name;
    QString displayName;

    bool operator==(const CompatTool &) const = default;
};

// What the Web API's cache knows of an app besides who has it.
struct SteamWebApp
{
    qint64 sizeBytes = 0;
    int playMinutes = -1;
    qint64 lastPlayed = 0;
    qint64 acquired = 0;

    bool operator==(const SteamWebApp &) const = default;
};

struct SteamManifest
{
    SteamStamp stamp;
    SteamApp app;
    bool ok = false;

    bool operator==(const SteamManifest &) const = default;
};

struct SteamState
{
    bool enabled = false;
    SteamInstall install;

    SteamStamp libraryFoldersStamp;
    QStringList libraries;
    QHash<QString, SteamManifest> manifests;

    QString localConfigPath;
    SteamStamp localConfigStamp;
    QHash<qint64, SteamAppConfig> apps;
    bool localConfigOk = false;

    QString shortcutsPath;
    SteamStamp shortcutsStamp;
    QList<SteamShortcut> shortcuts;
    // shortcuts.vdf was read, or doesn't exist (no shortcuts yet): `shortcuts` is what Steam has
    bool shortcutsOk = false;
    // ...and it doesn't exist. A record that lists shortcuts then can't say whether they were deleted.
    bool shortcutsMissing = false;

    SteamStamp configStamp;
    bool configOk = false;
    // CompatToolMapping: app id → the tool's internal name. App id 0 is the default for
    // every game ("Enable Steam Play for all other titles").
    QHash<qint64, QString> compatTools;

    QStringList toolDirs;
    QHash<QString, SteamStamp> toolFiles;
    QList<CompatTool> customTools;

    QStringList warnings;
    // Those of warnings about a whole file that couldn't be read or parsed.
    QStringList unreadable;

    // The whole-library cache was merged (set by the library scan, not by SteamScan::scan).
    bool webActive = false;
    QHash<qint64, SteamWebApp> web;
    QHash<QString, QString> webNames;

    QList<SteamApp> games() const;
    QList<CompatTool> tools() const;
    SteamAppConfig shortcutConfig(quint32 appId) const;
    QStringList watchPaths() const;

    bool operator==(const SteamState &) const = default;
};

namespace SteamScan {
SteamState scan(const SteamSettings &settings, const SteamLocations &where, const SteamState &previous);

bool isBlocked(qint64 appId, const QString &name);

QString valveToolName(qint64 appId, const QString &name);

// The folders the installed tool lives in: a Valve Proton's install folder, or a compatibilitytool.vdf's install_path.
QStringList toolFolders(const SteamState &state, const QString &tool);

struct ToolFolder
{
    CompatTool tool;
    QString folder;
};
// The tools whose <dir>/<name>/compatibilitytool.vdf there is, with their folders; for a computer with no Steam.
QList<ToolFolder> toolsIn(const QStringList &dirs);

// What the installed compatibility tool writes in a prefix's `version` file (its proton script's
// CURRENT_PREFIX_VERSION); empty when the tool or its script isn't there. Reads the tool's files.
QString prefixVersion(const SteamState &state, const QString &tool);
}
