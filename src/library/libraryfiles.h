#pragma once

#include "collection.h"
#include "emulators.h"
#include "game.h"
#include "gamefile.h"
#include "heroicscan.h"
#include "modmanagers.h"
#include "parsed.h"
#include "steamscan.h"

#include <QCollator>
#include <QHash>
#include <QList>
#include <QMap>
#include <QStringList>

// See docs/code/library.md.

struct Platform
{
    QString id;
    QString name;
    QString icon;
    QStringList emulators;
    QStringList romFolders;
    int line = 0;
    QList<int> igdbPlatforms;
    bool inRail = true;
    bool autoBackup = false;
    // The platform's color in the overview's bars; a built-in id gets its own when the file sets none.
    QString color;

    bool operator==(const Platform &) const = default;
};

struct RomEntry
{
    QString path;
    QString id;
    QString title;
    QString titleId;
    // 0 = unknown. Kept while the file is gone, so a renamed file can be recognized by it.
    qint64 size = 0;
    // Where the title came from: "file" (the ROM says so), "filename"; empty in an index from before this existed.
    QString titleSource;

    bool operator==(const RomEntry &) const = default;
};

struct RomFile
{
    QString path;
    qint64 size = 0;

    bool operator==(const RomFile &) const = default;
};

struct TagDef
{
    QString name;
    int color = 0;
    QStringList igdb;
    bool igdbGiven = false;

    bool operator==(const TagDef &) const = default;
};

struct IndexEntry
{
    qint64 appId = 0;
    QString title;
    // What the Steam Web API said (see docs/code/library.md): owned by the user, or shared by these accounts.
    bool owned = false;
    QStringList sharedBy;
    // The manifests never had the game: it came from the API alone.
    bool fromApi = false;
    // The store's type of the app; -1 when never asked.
    int storeType = -1;

    bool hasDetails() const { return owned || !sharedBy.isEmpty() || fromApi || storeType >= 0; }
    bool operator==(const IndexEntry &) const = default;
};

// An entry's value in steam.toml: just the title, or an inline table when it has more to say.
QString formatSteamEntry(const IndexEntry &entry);
// The whole file: `prefix` (the comment lines above [games]) then every entry by app ID.
QString formatSteamIndex(const QString &prefix, QList<IndexEntry> entries);
// The text of a steam.toml before its [games] section.
QString steamIndexPrefix(const QString &text);

struct HeroicEntry
{
    QString id;
    QString title;
    QString store; // also the game's platform
    QString appName;
    // Heroic's total when it was last counted; -1 when never.
    int heroicMinutes = -1;

    bool operator==(const HeroicEntry &) const = default;
};

// The whole file: `prefix` (the comment lines above [games]) then every entry by id.
QString formatHeroicIndex(const QString &prefix, QList<HeroicEntry> entries);

struct LibraryInfo
{
    int version = 1;
    QString id;
    bool setupPending = false;

    bool operator==(const LibraryInfo &) const = default;
};

Parsed<LibraryInfo> parseLibraryInfo(const QByteArray &bytes, const QString &displayPath);
Parsed<QList<Platform>> parsePlatforms(const QByteArray &bytes, const QString &displayPath);
QString defaultPlatformColor(const QString &id);
QList<int> igdbPlatformIds(const Platform &platform);

Parsed<QList<TagDef>> parseTags(const QByteArray &bytes, const QString &displayPath);
Parsed<QList<IndexEntry>> parseSteamIndex(const QByteArray &bytes, const QString &displayPath);
Parsed<QList<HeroicEntry>> parseHeroicIndex(const QByteArray &bytes, const QString &displayPath);
// removed.toml: a [steam] and an [epic] section of store id = title, the games a sync must not bring back.
Parsed<QMap<QString, QMap<QString, QString>>> parseRemovedStore(const QByteArray &bytes, const QString &displayPath);
QString formatRemovedStore(const QString &prefix, const QMap<QString, QMap<QString, QString>> &removed);
// The text of a removed.toml before its first section.
QString removedStorePrefix(const QString &text);
// `dlc` holds the paths the user said are DLC, and `ignored` the ones of games the user removed from the
// library; the scan leaves both out.
Parsed<QList<RomEntry>> parseRomIndex(const QByteArray &bytes, const QString &displayPath, QStringList *dlc = nullptr,
                                      QStringList *ignored = nullptr);
QString formatRomIndex(const QString &platformName, QList<RomEntry> entries, const QStringList &dlc = {},
                       const QStringList &ignored = {});

QString resolveRomFolder(const QString &folder, const QString &dataDir, const QString &home);

QHash<QString, RomFile> findRomGameFiles(const QMap<QString, GameFile> &games, const QString &dataDir,
                                         const QString &home);

struct UpdateSource
{
    QString source;
    QString asset;
    bool prereleases = false;
    bool fromAppImage = false;

    bool isSet() const { return !source.isEmpty(); }
    bool operator==(const UpdateSource &) const = default;
};

struct ProgramFiles
{
    QString exe;
    bool exeFound = false;
    QString installDir;
    qint64 sizeBytes = 0;
    bool singleFile = false;
    bool appImage = false;
    // The AppImage's own update info, cached by the file's size and modified time.
    UpdateSource embedded;
    qint64 exeSize = 0;
    qint64 exeModified = 0;
    UpdateSource updateSource;
    // A Proton game's prefix_dir and prefix_made, resolved; empty when not set.
    QString prefixDir{};
    QString prefixMade{};
    // A Proton game's installer, resolved; empty when not set.
    QString installer{};
    bool flatpakFound = false;

    QString files() const { return singleFile ? exe : installDir; }

    bool operator==(const ProgramFiles &) const = default;
};

QString protonInstallDir(const QString &exe, const QString &home);
QString linuxInstallDir(const QString &exe, const QString &home);

enum class LinuxProgramKind { None, Elf, AppImage, Script, SharedLibrary };
LinuxProgramKind linuxProgramKind(const QString &path);

// `addUpSizes` walks install folders: not on the main thread. `flatpakDirs` as in InstallLocations.
QHash<QString, ProgramFiles> findProgramFiles(const QMap<QString, GameFile> &games, const QString &dataDir,
                                              const QString &home, const QStringList &flatpakDirs,
                                              const QHash<QString, ProgramFiles> &previous = {},
                                              bool addUpSizes = true);

struct ArtSet
{
    QString hero;
    QString logo;
    QString icon;
    QString cover;
    // ms since the epoch. It goes into the URLs, so an image replaced under the same name
    // loads again.
    qint64 modified = 0;

    bool operator==(const ArtSet &) const = default;
};

// Which of an art set's files were over ArtImage::maxSide(), or carried over ArtImage::kMaxPngText of
// PNG text, when the scan read their headers.
// Valid only while `art` equals the game's current ArtSet.
struct ArtCheck
{
    ArtSet art;
    QStringList oversized;
    // Finding a logo's margins means decoding it, which the scan doesn't do, so the queue does.
    bool trimLogo = false;

    bool operator==(const ArtCheck &) const = default;
};

struct LibraryContent
{
    QList<Platform> platforms;
    QList<TagDef> tags;
    QList<Collection> collections;
    QList<IndexEntry> steam;
    QList<HeroicEntry> heroic;
    QMap<QString, QList<RomEntry>> roms;
    QMap<QString, QStringList> romDlc;
    QMap<QString, QStringList> romIgnored;
    // Store games the user removed, by platform (steam, epic) then the store's id (app ID, Epic app name) = title.
    QMap<QString, QMap<QString, QString>> removedStore;
    QList<EmulatorEntry> emulators;
    QMap<QString, GameFile> games;
    QMap<QString, ModManager> modManagers;
};

using RomFiles = QHash<QString, QHash<QString, QString>>;

struct BuiltLibrary
{
    QList<Game> games;
    QList<Game> hidden;
    QList<Platform> platforms;
    QList<EmulatorDef> emulators;
    QStringList warnings;
};

// When a kind has several files, the first extension listed wins.
inline const QStringList kArtKinds = {QStringLiteral("hero"), QStringLiteral("logo"), QStringLiteral("icon"),
                                      QStringLiteral("cover")};
inline const QStringList kArtExtensions = {QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                           QStringLiteral("webp")};

inline bool runsProgram(const QString &platform)
{
    return platform == kProtonPlatform || platform == kLinuxPlatform;
}

QCollator titleCollator();
bool titleBefore(const QCollator &collator, const Game &a, const Game &b);

BuiltLibrary buildLibrary(const LibraryContent &content, const QHash<QString, ArtSet> &art,
                          const RomFiles &romFiles = {}, const QList<EmulatorEntry> &presets = {},
                          const QHash<QString, RomFile> &romGameFiles = {}, const SteamState &steam = {},
                          const QHash<QString, QStringList> &steamQueued = {},
                          const QHash<QString, ProgramFiles> &programFiles = {},
                          const HeroicListing &heroic = {});
