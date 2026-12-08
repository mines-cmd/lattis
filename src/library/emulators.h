#pragma once

#include "parsed.h"

#include <QHash>
#include <QMap>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

#include <optional>
#include <span>

// See docs/code/library.md.

namespace EmulatorFields {
enum class Type { String, StringList, PathTable, PlatformList };

struct Field
{
    const char *key;
    Type type;
    const char *description;
};

std::span<const Field> all();
const Field *find(const QString &key);
QStringList keys();
QString typeName(Type type);

QStringList installTypes();
}

struct EmulatorEntry
{
    QString id;
    QVariantMap values;
    QString at;

    bool operator==(const EmulatorEntry &) const = default;
};

struct EmulatorDef
{
    QString id;
    QString name;
    QStringList platforms;
    QString flatpak;
    QStringList executables;
    QString appimage;
    QString release;
    QString releaseAsset;
    QString releaseUnofficial;
    bool releasePrereleases = false;
    QString releaseInside;
    QString path;
    QStringList command;
    QStringList args;
    QStringList extensions;
    QHash<QString, QStringList> platformExtensions;
    QStringList files;
    QString portable;
    QMap<QString, QStringList> saves;
    QMap<QString, QStringList> keys;
    QStringList savesBesideRom;
    QMap<QString, QStringList> screenshots;
    QStringList screenshotFolders;
    bool screenshotFoldersSet = false;

    bool preset = false;
    QStringList userKeys;

    bool operator==(const EmulatorDef &) const = default;

    QStringList extensionsFor(const QString &platformId) const
    {
        const auto it = platformExtensions.constFind(platformId);
        return it == platformExtensions.cend() ? extensions : it.value();
    }
};

namespace Emulators {
Parsed<QList<EmulatorEntry>> parseFile(const QByteArray &bytes, const QString &displayPath);

Parsed<EmulatorEntry> parsePreset(const QByteArray &bytes, const QString &displayPath);

const QList<EmulatorEntry> &presets();

QList<EmulatorDef> merge(const QList<EmulatorEntry> &presets, const QList<EmulatorEntry> &user,
                         QStringList *warnings);

const EmulatorDef *find(const QList<EmulatorDef> &emulators, const QString &id);

// `files` entries are lower case; one with folders (`code/*.rpx`) matches the end of the path.
bool matchesFile(const QStringList &patterns, const QString &path);

// The folder that is the game, relative like `path`: the one above a pattern's folders, else the first.
QString gameFolder(const QStringList &patterns, const QString &path);

QString referenceText(const QList<EmulatorDef> &emulators);

// Callers skip this while the library is read-only.
bool writeReference(const QString &dataDir, const QList<EmulatorDef> &emulators);
}

struct EmulatorInstall
{
    enum class Kind { None, Path, Flatpak, Executable, AppImage };

    Kind kind = Kind::None;
    QString program;
    bool pathMissing = false;
    bool portable = false;
    QStringList filesystems;

    bool found() const { return kind != Kind::None; }
    QString describe(const QString &home) const;
    QString installType() const;

    bool operator==(const EmulatorInstall &) const = default;
};

struct InstallLocations
{
    QString home;
    QStringList pathDirs;
    QStringList flatpakDirs;
    QHash<QString, QString> xdgDirs;
    QStringList applicationsDirs;
    // Where menu entries (.desktop files) and their icons are, the user's first.
    QStringList menuDirs;
    QStringList iconDirs;
    // The PATH to look for umu-run on, for Windows mod managers. Unset (system() leaves it so until they can be
    // launched with umu), they go through Steam alone.
    std::optional<QString> managerUmuPath{};

    static InstallLocations system();
};

namespace Emulators {
QSet<QString> installedFlatpaks(const QStringList &flatpakDirs);

EmulatorInstall detect(const EmulatorDef &emulator, const InstallLocations &where,
                       const QSet<QString> &flatpaks);

// `writableOnly`: a read-only grant doesn't count, and takes back an earlier one.
QStringList flatpakFilesystems(const QString &appId, const QStringList &flatpakDirs, bool writableOnly = false);

bool flatpakCanRead(const QStringList &filesystems, const QString &folder, const InstallLocations &where);

QHash<QString, EmulatorInstall> detectAll(const QList<EmulatorDef> &emulators, const InstallLocations &where);

QStringList installPaths(const QMap<QString, QStringList> &table, const EmulatorInstall &install,
                         const QString &home);

QString choose(const QString &pinned, const QStringList &preferred, const QHash<QString, EmulatorInstall> &installs);
}
