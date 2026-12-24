#pragma once

#include "steamart.h"
#include "steamscan.h"

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <functional>
#include <optional>
#include <utility>

// See docs/code/steam.md.
namespace SteamSync {
struct ShortcutRecord
{
    QString title;
    QString exe;
    QString startDir;
    QString launchOptions;
    QString proton;
    // ShortcutGame::prefixDir the last time the launch options matched. It tells a folder changed here from
    // the variable changed in Steam, and names the variable to strip once the folder is unset.
    QString prefixDir{};

    bool operator==(const ShortcutRecord &) const = default;
};

// A shortcut kept in Steam whose game left the library with its prefix deleted: the variable naming
// that folder is still to come out of it.
struct Unprefix
{
    QString title;
    QString folder;

    bool operator==(const Unprefix &) const = default;
};

struct Record
{
    QString library;
    // The Steam account (its account id, the userdata folder's name) the record describes.
    QString steamUser;
    QHash<qint64, QString> launchOptions;
    QHash<qint64, QString> proton;
    QHash<qint64, ShortcutRecord> shortcuts;
    SteamArt::GridFiles grid;
    QHash<qint64, QString> removed;
    QHash<qint64, Unprefix> unprefix{};
    // Mod managers' shortcuts the user chose to leave in Steam, so they aren't asked about again.
    QHash<qint64, QString> kept{};
    // A library Import replaced the game files since: the recorded launch options and Proton versions
    // describe the files before it, so the next sync compares without them.
    bool afterImport = false;

    bool operator==(const Record &) const = default;
};

ShortcutRecord recordOf(const SteamShortcut &shortcut, const QString &proton);

QString recordPath(const QString &stateDir, const QString &dataDirKey);

// A record of another library, or of another Steam account than `steamUser`, reads as empty. One
// with no account (from before it was recorded) is taken to be this account's.
Record readRecord(const QString &path, const QString &library, const QString &steamUser, QStringList *warnings);
bool writeRecord(const QString &path, const Record &record, const QString &dataDir, QString *error);
// Sets afterImport in the record at `path`, whichever library and account it is of. No record: nothing to do.
bool markImported(const QString &path, const QString &dataDir, QString *error);

enum class Side { InSync, Queued, FromSteam };

Side compare(const QString &gameFile, const QString &steam, const std::optional<QString> &record);

struct Game
{
    QString id;
    qint64 appId = 0;
    QString launchOptions;
    QString proton;
};

struct ShortcutGame
{
    QString id;
    quint32 appId = 0;
    QString title;
    QString exe;
    QString startDir;
    QString launchOptions;
    QString proton;
    bool installed = true;
    QString icon;
    // The prefix folder chosen for it, empty for Steam's own. While there is one, STEAM_COMPAT_DATA_PATH in
    // Steam's launch options is Lattis's and `launchOptions` is without it. writesPrefix is false for a game
    // with no Proton version, which gets no variable.
    QString prefixDir{};
    bool writesPrefix = true;

    QString startFolder() const;
    // What Steam's shortcut should have.
    QString steamLaunchOptions() const;
};

inline const QString kAddShortcut = QStringLiteral("add_shortcut");
inline const QString kRemoveShortcut = QStringLiteral("remove_shortcut");
// Its icon field: pointed at the launcher's icon in grid/ while Steam has none, and cleared
// once that file is gone. Not a reason to restart Steam to launch.
inline const QString kShortcutIcon = QStringLiteral("icon");
// The prefix variable differs in Steam. It's written as part of the launch options.
inline const QString kShortcutPrefix = QStringLiteral("prefix_dir");

QString removedKey(quint32 appId);
quint32 removedAppId(const QString &key);
QString unprefixKey(quint32 appId);
quint32 unprefixAppId(const QString &key);

struct Result
{
    QHash<QString, QStringList> queued;
    QHash<QString, QList<std::pair<QString, QVariant>>> copies;
    Record record;
    QStringList log;
};

Result sync(const QList<Game> &games, const SteamState &steam, const Record &record,
            const QList<ShortcutGame> &shortcutGames = {});

// `presets` is the ticked list for the kind of game (settings.defaultPresets, defaultProtonPresets or
// defaultLinuxPresets); settings supplies the preset definitions.
QString withDefaults(const QString &launchOptions, const SteamSettings &settings, const QStringList &presets,
                     bool forLinux = false, bool forFlatpak = false);

struct Edit
{
    qint64 appId = 0;
    QString key;
    QString value;
    QString steam;

    bool operator==(const Edit &) const = default;
};

struct ShortcutEdit
{
    enum class Kind { Add, Update, Remove };
    Kind kind = Kind::Update;
    SteamShortcut shortcut;
    std::optional<SteamShortcut> steam;

    bool operator==(const ShortcutEdit &) const = default;
};

bool sameShortcut(const SteamShortcut &a, const SteamShortcut &b);

struct ApplyResult
{
    QList<Edit> applied;
    QList<Edit> stale;
    QList<ShortcutEdit> shortcutsApplied;
    QList<ShortcutEdit> shortcutsStale;
    QString error;
    QStringList log;
};

ApplyResult apply(const SteamState &steam, const QList<Edit> &edits, const QString &backupDir,
                  const std::function<bool()> &steamRunning, const QList<ShortcutEdit> &shortcuts = {});
}
