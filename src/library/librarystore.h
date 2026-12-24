#pragma once

#include "artimage.h"
#include "librarycache.h"
#include "libraryversion.h"
#include "heroicmerge.h"
#include "heroicprefix.h"
#include "devicesync.h"
#include "playhistory.h"
#include "prefixcheck.h"
#include "steamsync.h"
#include "tomlpatch.h"
#include "umu.h"

#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QLoggingCategory>
#include <QObject>
#include <QSize>
#include <QTimer>

#include <atomic>
#include <functional>

Q_DECLARE_LOGGING_CATEGORY(lcLibrary)

// See docs/code/library.md.
struct ScanOptions
{
    bool roms = false;
    QList<EmulatorEntry> presets;
    InstallLocations installs;
    SteamLocations steam = SteamLocations::system();
    HeroicLocations heroic = HeroicLocations::system();
    bool copyArt = false;
    QString steamSyncRecord;
    QString libraryId;
    bool setup = false;
    bool redetect = false; // the emulators even during the setup, when roms is off
    bool steamHistory = false;
    bool steamStartup = false; // no scan has diffed it in this run: changes may span several sessions
    QString cacheDir;
    // The Web API cache (steamwebapi.h); empty: the whole library is not merged.
    QString steamWebCache;
    // Set by quit and by hold(): the scan stops at its next check and its result is thrown away.
    const std::atomic_bool *cancel = nullptr;
};

struct ScanResult
{
    LibrarySnapshot snapshot;
    bool changed = false;
    bool cancelled = false; // stopped early: nothing in it may be written
    int parsed = 0;
    qint64 elapsedMs = 0;

    bool installsDetected = false;
    bool romsScanned = false;
    double romsMs = 0;
    QStringList romLog;
    QList<EmulatorDef> emulators;
    QMap<QString, QList<RomEntry>> romWrites;
    QStringList romAdded;

    QList<IndexEntry> steamWrites;
    bool steamWebWrite = false;
    QStringList steamWebAdded;
    QStringList heroicAdded;
    QStringList heroicArtCopied;
    QList<HeroicMerge::Played> heroicPlayed;
    bool heroicWrite = false;
    bool steamChanged = false;
    QStringList steamArtCopied;

    QHash<QString, QList<std::pair<QString, QVariant>>> steamGameWrites;
    std::optional<SteamSync::Record> steamRecord;
    SteamSync::Record steamRecordBefore;
    QStringList steamSyncLog;
    QStringList steamGridLog;

    bool steamDiffed = false;
    QList<PlayHistory::NewSession> historySessions;
    bool historySeenChanged = false;
    PlayHistory::SeenTotals historySeen;
    PlayHistory::SeenTimes historySeenTimes;
    QStringList historyProblems;
};

struct ArtShrinkJob
{
    QString id;
    QString kind;
    QString path;
    QString temporary;
    qint64 modified = 0;
    ArtImage::Header before;
    ArtImage::Header after;
    QString error;
    bool changed = true;
};

// No model access, so it runs on a worker thread.
ScanResult scanLibrary(const QString &dataDir, const LibrarySnapshot &previous, const ScanOptions &options);

enum class NewLibrary { Plain, WithSetup };

struct CacheRead
{
    std::optional<LibrarySnapshot> snapshot;
    qint64 nsecs = 0;
};

CacheRead readCache(const QString &dataDir, const QString &cacheDir);

class LibraryStore : public QObject
{
    Q_OBJECT

public:
    LibraryStore(const QString &dataDir, const QString &cacheDir, NewLibrary newLibrary = NewLibrary::Plain,
                 std::optional<CacheRead> read = std::nullopt, QObject *parent = nullptr);
    ~LibraryStore() override;

    QString dataDir() const { return m_dataDir; }
    QString stateDir() const { return m_stateDir; }
    const LibrarySnapshot &snapshot() const { return m_snapshot; }

    const LibraryVersion::Status &versionStatus() const { return m_versionStatus; }
    bool readOnly() const { return m_versionStatus.readOnly; }

    bool loading() const { return m_loading; }

    void refresh();
    void scanRoms();

    void hold(bool on);
    void forgetCache();
    // A library Import replaced the game files: see SteamSync::Record::afterImport.
    void markImported();

    bool setupPending() const { return m_setupPending; }
    QString finishSetup();

    // The locations and the state dir are set before refresh().
    void setInstallLocations(const InstallLocations &where) { m_installLocations = where; }
    const InstallLocations &installLocations() const { return m_installLocations; }
    void setSteamLocations(const SteamLocations &where) { m_steamLocations = where; }
    const SteamLocations &steamLocations() const { return m_steamLocations; }
    void setHeroicLocations(const HeroicLocations &where) { m_heroicLocations = where; }
    void setStateDir(const QString &stateDir);
    // Publishes these Steam games' histories to the sync folder (nothing while sync is off).
    void syncHistory(const QStringList &ids);
    void setSteamWebCache(const QString &path) { m_steamWebCache = path; }

    qint64 steamPid() const;
    QString applySteamQueue();
    bool wroteGridArt(qint64 appId, const QString &kind) const
    {
        return m_steamRecord && m_steamRecord->grid.value(appId).contains(kind);
    }
    QString removedShortcutTitle(quint32 appId) const
    {
        if (!m_steamRecord)
            return {};
        const QString title = m_steamRecord->removed.value(appId);
        return title.isEmpty() ? m_steamRecord->unprefix.value(appId).title : title;
    }
    // The deleted prefix a kept shortcut is still to stop pointing at.
    QString unprefixFolder(quint32 appId) const
    {
        return m_steamRecord ? m_steamRecord->unprefix.value(appId).folder : QString();
    }

    QString setGameValues(const QString &id, const QList<std::pair<QString, QVariant>> &values);
    using Edits = QList<std::pair<QString, QList<std::pair<QString, QVariant>>>>; // values by id
    // Every edit and then `last`, or none of them: on an error the files get their old contents back.
    QString setValuesTogether(const Edits &games, const Edits &managers, const std::function<QString()> &last);
    // What PrefixCheck needs to know here; with a Proton version, to warn when a prefix had another's.
    PrefixCheck::Context prefixContext(const QString &proton = {}) const;
    // The folder a Proton game added now would get under [steam] prefix_folder, absolute; empty with none set.
    // Also not one of `reserved`, which nothing on disk or in a game file shows yet.
    QString newPrefixFolder(const QString &title, const QStringList &reserved = {}) const;
    // [steam] prefix_folder as settings.toml has it now, absolute; empty while unset.
    QString defaultPrefixFolder() const;
    // [steam] install_folder as settings.toml has it now (~/Games while unset), absolute.
    QString installFolder() const;
    // Before a Proton game runs: makes its prefix folder when only that is missing. An error when it isn't
    // available (a drive not mounted).
    QString preparePrefix(const QString &gameId);
    // Why a game whose prefix folder isn't available can't launch; empty while it is, or with none chosen.
    QString prefixUnavailable(const QString &gameId) const;
    // A move put the prefix where the game file now says; while that waits for Steam, undoing it is refused.
    // By the Steam sync's key: a game, or a mod manager, whose paths a prefix move changed.
    void notePrefixMoved(const QString &key) { m_movedPrefixes.insert(key); }
    void beginBatch() { ++m_batching; }
    void endBatch();

    struct AddedGame
    {
        QString id;
        QString error;
        bool existing = false;
    };
    AddedGame addGame(const QString &romPath, const QString &platform, const QString &title,
                      const QList<std::pair<QString, QVariant>> &values = {});
    struct AddedShortcuts
    {
        QStringList ids;
        QString error;
    };
    AddedShortcuts addShortcuts(const QList<quint32> &appIds);
    AddedGame addProtonGame(const QString &exePath, const QString &title,
                            const QList<std::pair<QString, QVariant>> &values = {});
    // A Proton game made from its installer: no program yet (`installer`, `install_state`, an app ID of its own).
    AddedGame addProtonInstaller(const QString &installerPath, const QString &title,
                                 const QList<std::pair<QString, QVariant>> &values = {});
    // Runs an installer into a game that is already in the library: the game goes back to installing, keeping its
    // prefix, title and everything else. Only `proton` and `install_dir` are taken from `values`. Returns an error.
    QString reinstallProton(const QString &id, const QString &installerPath,
                            const QList<std::pair<QString, QVariant>> &values);
    AddedGame addLinuxGame(const QString &exePath, const QString &title,
                           const QList<std::pair<QString, QVariant>> &values = {}, bool makeExecutable = false);
    static QString makeExecutable(const QString &path);
    AddedGame addFlatpakGame(const QString &appId, const QString &title,
                             const QList<std::pair<QString, QVariant>> &values = {});
    // The game that already runs the app: by its `flatpak` key, or by its exported launcher as the program.
    QString gameWithFlatpak(const QString &appId) const;
    // Looks again for the games' programs and Flatpak apps, without waiting for the folder watcher.
    void recheckPrograms();
    QString gameWithProgram(const QString &exePath) const;
    quint32 shortcutWithProgram(const QString &exePath) const;
    QString writtenPath(const QString &path) const;
    bool inIndex(const QString &id) const;
    // The platform whose ROM index has the game; empty for a game the scan didn't make.
    QString indexPlatformOf(const QString &id) const;
    QString gameWithRom(const QString &romPath) const;
    QString relocateRom(const QString &id, const QString &romPath);
    QString setRomEntries(const QString &platform, const QList<RomEntry> &entries);
    // Takes a scanned ROM game out of its platform's index and lists its file as ignored, so the scan skips it.
    // The game's own file and art are the caller's.
    QString ignoreRom(const QString &id);
    // Takes `path` off the platform's ignored list; the next scan finds the file as a new game.
    QString restoreRom(const QString &platform, const QString &path);
    // Both sets hold "<platform>/<path>" of the snapshot's romUnsure: those asked about, and those that are DLC.
    QString answerUnsureRoms(const QSet<QString> &asked, const QSet<QString> &dlc);
    void reloadFiles(const QStringList &relatives);
    QString removeGameFile(const QString &id, bool withArt);
    // Takes a Steam or Epic game out of its index and lists its store id as removed, so no sync adds it back.
    // The game's own file and art are the caller's.
    QString removeStoreGame(const QString &id);
    // Takes a store id off the removed list; the game comes back with the next sync (an Epic game at once if it is
    // still in heroic.toml, which only Remove deletes from).
    QString restoreStoreGame(const QString &platform, const QString &storeId);
    // Whether the game is a Steam or Epic one that Remove can take off the list.
    bool isStoreGame(const QString &id) const;
    struct AddedModManager
    {
        QString id;
        QString error;
    };
    AddedModManager addModManager(const ModManager &manager);
    // A shortcut already in Steam becomes a manager with its own prefix, keeping its app ID.
    AddedModManager addShortcutAsModManager(quint32 appId, const QStringList &games = {});
    QString setModManagerValues(const QString &id, const QList<std::pair<QString, QVariant>> &values);
    // fromSteam: its shortcut goes from Steam too; otherwise it stays there as it is.
    QString removeModManager(const QString &id, bool fromSteam);
    struct ManagerPrefix
    {
        QString path;
        QString gameId;
        bool chosen = false; // the game's prefix_dir, which Lattis may have made before the game ever ran
        // An Epic game's prefix: Lattis runs the manager itself, with the game's Wine build and environment.
        std::optional<HeroicPrefix> epic;
        // A umu game's, with a Proton Steam doesn't have, while there's no umu: Steam would run it with another one.
        bool needsUmu = false;
    };
    // The game prefix a Proton manager runs in; none when it has its own.
    std::optional<ManagerPrefix> modManagerPrefix(const QString &id) const;
    // The folder umu runs a manager with its own prefix in; `remember` means it's to be written to prefix_dir.
    Umu::Prefix modManagerOwnPrefix(const QString &id) const;
    // The Proton umu runs it with in that prefix, as a name; empty is umu's own.
    QString modManagerOwnProton(const QString &id) const;
    // The umu-run managers start with, looked for now; empty when there is none or they don't use umu.
    QString managerUmuRun() const;
    // The managers whose shortcut is still in Steam though umu runs them now. Their removal is the user's to
    // agree to, so nothing is queued until removeModManagerShortcuts().
    QStringList modManagerShortcutsToRemove() const;
    QString removeModManagerShortcuts();
    // The answer "leave them in Steam", remembered for each of those.
    QString keepModManagerShortcuts();
    bool modManagerShortcutKept(quint32 appId) const;
    // `deletedPrefix`: the game's own folder, deleted with it; a shortcut kept in Steam stops pointing there.
    QString removeProtonGame(const QString &id, bool fromSteam = true, const QString &deletedPrefix = {});
    QString undoSteamQueue(const QString &key);

    QString setArt(const QString &id, const QString &kind, const QString &source);
    QString removeArt(const QString &id, const QString &kind);

    QString addTag(const QString &name, int color);
    QString setTagColor(const QString &name, int color);
    QString renameTag(const QString &from, const QString &to);
    QString removeTag(const QString &name);
    QHash<QString, int> tagUse() const;
    static const QList<TagDef> &defaultTags();
    static QStringList igdbOf(const TagDef &tag);
    QList<TagDef> missingDefaultTags() const;
    QString addDefaultTags();

    const QList<Collection> &collections() const { return m_snapshot.content.collections; }
    QString setCollection(const Collection &collection);
    QString removeCollection(const QString &id);
    // Writes pin_rail = 1, 2, ... to these collections, in this order.
    QString setRailPinOrder(const QStringList &ids);

    QString setEmulatorValue(const QString &id, const QString &key, const QVariant &value);
    QString addEmulator(const QString &id, const QString &name, const QString &startFrom);
    QString removeEmulator(const QString &id);

    QString setPlatformValue(const QString &id, const QString &key, const QVariant &value);
    QString addPlatform(const QString &id, const QString &name);
    QString removePlatform(const QString &id);
    QString movePlatform(const QString &id, int step);
    QString movePlatformBefore(const QString &id, const QString &beforeId);

    QString emulatorsFile();
    QString platformsFile();

    bool scanning() const { return m_scan.isRunning() || m_scanAgain; }

    int filesParsed() const { return m_filesParsed; }

    QStringList artToShrink(const QString &id) const;
    bool shrinkArt(const QString &id, const QString &kind);
    bool shrinking() const { return m_shrink.isRunning(); }

    void waitForIdle();

signals:
    void artShrunk();
    void changed();
    void loadingChanged();
    void scanningChanged();
    void setupPendingChanged();
    void gamesAdded(const QStringList &ids);
    void historyChanged(const QStringList &ids);

private:
    AddedGame addProton(const QString &exePath, const QString &title, const QList<std::pair<QString, QVariant>> &values,
                        bool installer);
    void applySteamHistory(const ScanResult &result);
    // The index to write: the scan's, less what couldn't be saved.
    QList<HeroicEntry> applyHeroicPlay(const ScanResult &result);
    void onScanFinished();
    // Whether a file the result would write was edited since the scan read it.
    bool writesAreStale(const ScanResult &result) const;
    void onShrinkFinished();
    void updateWatches();
    void scheduleCacheSave();
    void saveCache();
    void writeRomIndexes(const QMap<QString, QList<RomEntry>> &indexes);
    void writeSteamIndex(const QList<IndexEntry> &added);
    void writeHeroicIndex(const QList<HeroicEntry> &entries);
    void writeSteamWeb(const QList<IndexEntry> &entries);
    bool addBuiltInPlatforms();
    bool addOfferedDefaults();
    void applySteamSync(const ScanResult &result);
    // Steam's values for a manager's shortcut, written into its file.
    void applyManagerCopies(const QString &id, const QList<std::pair<QString, QVariant>> &copies,
                            const SteamSync::Record &before);
    // A Proton manager without a shortcut app ID gets one, so the next sync adds the shortcut.
    void assignManagerShortcuts();
    void updateSteamQueue();
    // No changedHere().
    QSet<QString> takenIdsForNewGame() const;
    QString writeNewGameFile(const QString &id, const QList<std::pair<QString, QVariant>> &values);
    void stampAdded(const QStringList &ids);
    // Checks a folder about to be a game's prefix_dir and makes it when it isn't there. `value` gets what
    // the file keeps, `made` the folders created.
    QString takePrefixFolder(const QString &written, QString *value, QStringList *made) const;
    // A Proton game changing what runs it: switching to umu queues its shortcut's removal from Steam (the game
    // file keeps the shortcut number), switching back cancels it, or gives a game with none a new shortcut
    // (appended to `values`). The record is written first, so a failed save leaves nothing half done.
    QString switchRunWith(const GameFile &game, bool toUmu, QList<std::pair<QString, QVariant>> *values);
    QSet<quint32> takenShortcutIds() const;
    // The prefix folders games and mod managers name, which a new one mustn't take.
    QStringList chosenPrefixFolders() const;
    QString writeRomIndex(const QString &platform, const QList<RomEntry> &entries);
    void changedHere();
    // No changedHere(): callers may write several files.
    QString patchAndLoad(const QString &relative, const QString &header,
                         const std::function<TomlPatch::Result(const QString &)> &patch);
    QStringList retagGames(const QString &name, const std::function<QStringList(QStringList)> &change);
    QString editFile(const QString &relative, const QString &header,
                     const std::function<TomlPatch::Result(const QString &)> &patch);
    QString fileToOpen(const QString &relative, const QString &header);

    QString m_dataDir;
    InstallLocations m_installLocations = InstallLocations::system();
    SteamLocations m_steamLocations = SteamLocations::system();
    HeroicLocations m_heroicLocations = HeroicLocations::system();
    QString m_steamSyncRecord;
    QString m_steamWebCache;
    QString m_steamBackupDir;
    std::optional<SteamSync::Record> m_steamRecord;
    QTimer m_steamApplyTimer;
    SteamExitWatch m_steamExit;
    bool m_scanRoms = false;
    QStringList m_protonAdded;
    bool m_steamHistoryStarted = false;
    QString m_stateDir;
    QString m_cachePath;
    QString m_cacheDir;
    LibraryVersion::Status m_versionStatus;
    LibrarySnapshot m_snapshot;
    bool m_loading = false;
    int m_filesParsed = 0;

    QFutureWatcher<ScanResult> m_scan;
    bool m_scanAgain = false;
    // Bumped by every change made on this thread; a scan started before one is outdated.
    quint64 m_generation = 0;
    quint64 m_scanGeneration = 0;
    int m_batching = 0;
    QSet<QString> m_movedPrefixes;
    bool m_batchChanged = false;

    QFileSystemWatcher m_watcher;
    QTimer m_watchTimer;
    // Steam's files and settings.toml: Steam writes several files at once, so a longer wait.
    QFileSystemWatcher m_steamWatcher;
    QTimer m_steamTimer;

    QFutureWatcher<ArtShrinkJob> m_shrink;
    QHash<QString, qint64> m_shrinkFailed;
    bool m_shrinkFailureLogged = false;

    QFutureWatcher<bool> m_save;
    QTimer m_saveTimer;
    bool m_saveAgain = false;
    bool m_held = false;
    std::atomic_bool m_cancelScan{false};
    bool m_runningRoms = false; // the running scan was asked for the ROM folders
    bool m_refreshOnResume = false;
    bool m_setupPending = false;
};
