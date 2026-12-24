#pragma once

#include "collection.h"
#include "game.h"
#include "gameid.h"
#include "herocache.h"
#include "heroicgameconfig.h"
#include "heroiclocate.h"
#include "heroicsettings.h"
#include "librarystore.h"
#include "libraryundo.h"
#include "listsettings.h"
#include "lookupgame.h"
#include "prefixbatch.h"
#include "prefixmovejob.h"
#include "steamdownloads.h"
#include "uninstall.h"

#include <QAbstractListModel>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QList>
#include <QSet>
#include <QSharedPointer>
#include <QStringList>
#include <QTemporaryDir>
#include <QTimer>
#include <QtQml/qqmlregistration.h>

#include <array>
#include <functional>
#include <optional>

struct MediaFavoriteState;
struct MovedFolder;
// Renames the media favorites under a moved folder and writes the file, or changes nothing and says why.
QString favoritesMoved(MediaFavoriteState &state, const MovedFolder &folder, QStringList *gone, QStringList *added);
class VideoThumbnailMaker;
class QJSEngine;
class QQmlEngine;

// A prefix folder that moved: where a path from before the move is now.
struct MovedFolder
{
    QString from;
    QString to;
    QString canonical; // `from` with its links followed
    // Paths that reached into the folder through a link, noted while it was there, to what follows `to`.
    QHash<QString, QString> linked;

    std::optional<QString> moved(const QString &path) const;
};

struct LibraryPreload
{
    CacheRead cache;
    BuiltLibrary built;
    QHash<QString, QString> heroFiles;
};

// See docs/code/library.md.
class Library : public QAbstractListModel
{
    Q_OBJECT
    friend class LibraryListTest; // sets rows a grouping of one game in several places will make
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantList platforms READ platforms NOTIFY platformsChanged)
    Q_PROPERTY(int gameCount READ gameCount NOTIFY gamesChanged)
    Q_PROPERTY(QVariantList gameCounts READ gameCounts NOTIFY gamesChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)
    Q_PROPERTY(QStringList problems READ problems NOTIFY problemsChanged)
    Q_PROPERTY(bool readOnly READ readOnly CONSTANT)
    Q_PROPERTY(QString readOnlyNotice READ readOnlyNotice CONSTANT)
    Q_PROPERTY(QString readOnlyShort READ readOnlyShort CONSTANT)
    Q_PROPERTY(bool setupPending READ setupPending NOTIFY setupPendingChanged)
    Q_PROPERTY(QStringList platformFilter READ platformFilter WRITE setPlatformFilter NOTIFY platformFilterChanged)
    // The picked platform when there is exactly one; "" for All and for several.
    Q_PROPERTY(QString onlyPlatform READ onlyPlatform NOTIFY platformFilterChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY searchChanged)
    Q_PROPERTY(QString groupBy READ groupBy WRITE setGroupBy NOTIFY groupByChanged)
    Q_PROPERTY(bool gridView READ gridView WRITE setGridView NOTIFY gridViewChanged)
    Q_PROPERTY(QString sort READ sort WRITE setSort NOTIFY sortChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending WRITE setSortDescending NOTIFY sortChanged)
    Q_PROPERTY(bool showSortValue READ showSortValue WRITE setShowSortValue NOTIFY showSortValueChanged)
    Q_PROPERTY(bool installedOnly READ installedOnly WRITE setInstalledOnly NOTIFY filtersChanged)
    Q_PROPERTY(bool favoritesOnly READ favoritesOnly WRITE setFavoritesOnly NOTIFY filtersChanged)
    Q_PROPERTY(int mediaFavoriteRevision READ mediaFavoriteRevision NOTIFY mediaFavoriteChanged)
    Q_PROPERTY(QStringList tagFilter READ tagFilter WRITE setTagFilter NOTIFY filtersChanged)
    Q_PROPERTY(bool matchAny READ matchAny WRITE setMatchAny NOTIFY filtersChanged)
    Q_PROPERTY(bool tagMatchAll READ tagMatchAll WRITE setTagMatchAll NOTIFY filtersChanged)
    Q_PROPERTY(QStringList statusFilter READ statusFilter WRITE setStatusFilter NOTIFY filtersChanged)
    // "owned" and/or "family": only Steam games the account owns or borrows. Not saved: it lasts until the app quits.
    Q_PROPERTY(QStringList steamFilter READ steamFilter WRITE setSteamFilter NOTIFY filtersChanged)
    Q_PROPERTY(QVariantList statuses READ statuses NOTIFY gamesChanged)
    Q_PROPERTY(int yearFrom READ yearFrom WRITE setYearFrom NOTIFY filtersChanged)
    Q_PROPERTY(int yearTo READ yearTo WRITE setYearTo NOTIFY filtersChanged)
    Q_PROPERTY(double minRating READ minRating WRITE setMinRating NOTIFY filtersChanged)
    Q_PROPERTY(QStringList playTimeFilter READ playTimeFilter WRITE setPlayTimeFilter NOTIFY filtersChanged)
    Q_PROPERTY(QString lastPlayedFilter READ lastPlayedFilter WRITE setLastPlayedFilter NOTIFY filtersChanged)
    Q_PROPERTY(QStringList achievementFilter READ achievementFilter WRITE setAchievementFilter NOTIFY filtersChanged)
    // Changed through setFilterState, which keeps a value out of both lists.
    Q_PROPERTY(QStringList excludedStatuses READ excludedStatuses NOTIFY filtersChanged)
    Q_PROPERTY(QStringList excludedSteam READ excludedSteam NOTIFY filtersChanged)
    Q_PROPERTY(QStringList excludedTags READ excludedTags NOTIFY filtersChanged)
    Q_PROPERTY(QStringList excludedPlayTimes READ excludedPlayTimes NOTIFY filtersChanged)
    Q_PROPERTY(QStringList excludedAchievements READ excludedAchievements NOTIFY filtersChanged)
    Q_PROPERTY(bool moreOpen READ moreOpen WRITE setMoreOpen NOTIFY moreOpenChanged)
    Q_PROPERTY(QVariantList playTimeChoices READ playTimeChoices NOTIFY gamesChanged)
    Q_PROPERTY(QVariantList achievementChoices READ achievementChoices NOTIFY achievementStatesChanged)
    Q_PROPERTY(QVariantList yearHistogram READ yearHistogram NOTIFY gamesChanged)
    Q_PROPERTY(QVariantList ratingHistogram READ ratingHistogram NOTIFY gamesChanged)
    Q_PROPERTY(int gamesWithoutYear READ gamesWithoutYear NOTIFY gamesChanged)
    Q_PROPERTY(int gamesWithoutRating READ gamesWithoutRating NOTIFY gamesChanged)
    Q_PROPERTY(bool showHidden READ showHidden WRITE setShowHidden NOTIFY filtersChanged)
    Q_PROPERTY(bool filtersActive READ filtersActive NOTIFY filtersChanged)
    Q_PROPERTY(int notInstalledHidden READ notInstalledHidden NOTIFY notInstalledHiddenChanged)
    Q_PROPERTY(QVariantList emulators READ emulatorList NOTIFY emulatorsChanged)
    Q_PROPERTY(QVariantList modManagers READ modManagers NOTIFY modManagersChanged)
    Q_PROPERTY(QVariantList platformSettings READ platformSettings NOTIFY platformSettingsChanged)
    Q_PROPERTY(bool scanning READ scanning NOTIFY scanningChanged)
    Q_PROPERTY(bool updatingNames READ updatingNames NOTIFY updatingNamesChanged)
    Q_PROPERTY(QVariantList unsureRoms READ unsureRoms NOTIFY unsureRomsChanged)
    Q_PROPERTY(QVariantList tags READ tags NOTIFY tagsChanged)
    Q_PROPERTY(QVariantList collections READ collections NOTIFY collectionsChanged)
    Q_PROPERTY(QString collectionId READ collectionId NOTIFY collectionChanged)
    Q_PROPERTY(QString temporaryView READ temporaryView NOTIFY temporaryViewChanged)
    // Set while ending the temporary view also switches the view: the window has to grab the old
    // view before the games change, so endTemporaryView() only asks and finishTemporaryView() ends it.
    Q_PROPERTY(bool deferTemporaryEnd MEMBER m_deferTemporaryEnd)
    Q_PROPERTY(QVariantList railPins READ railPins NOTIFY collectionsChanged)
    Q_PROPERTY(QVariantMap collection READ collection NOTIFY collectionChanged)
    Q_PROPERTY(bool tagsOpen READ tagsOpen WRITE setTagsOpen NOTIFY tagsOpenChanged)
    Q_PROPERTY(bool savesUnfolded READ savesUnfolded WRITE setSavesUnfolded NOTIFY savesUnfoldedChanged)
    Q_PROPERTY(QStringList missingDefaultTags READ missingDefaultTags NOTIFY tagsChanged)
    Q_PROPERTY(QVariantList hiddenGames READ hiddenGames NOTIFY hiddenGamesChanged)
    Q_PROPERTY(QVariantList ignoredRoms READ ignoredRoms NOTIFY ignoredRomsChanged)
    Q_PROPERTY(QVariantList removedGames READ removedGames NOTIFY removedGamesChanged)
    Q_PROPERTY(QVariantMap steam READ steam NOTIFY steamChanged)
    Q_PROPERTY(PrefixMoveJob *prefixMove READ prefixMove CONSTANT)
    Q_PROPERTY(PrefixBatch *prefixBatch READ prefixBatch CONSTANT)
    Q_PROPERTY(QVariantMap heroic READ heroic NOTIFY heroicChanged)
    Q_PROPERTY(QVariantList steamWaiting READ steamWaiting NOTIFY steamWaitingChanged)
    Q_PROPERTY(QVariantList heroicWaiting READ heroicWaiting NOTIFY heroicWaitingChanged)
    Q_PROPERTY(QVariantMap download READ download NOTIFY downloadChanged)
    Q_PROPERTY(QVariantMap groupChange READ groupChange NOTIFY groupChangeChanged)

public:
    enum Role {
        IsHeaderRole = Qt::UserRole + 1,
        GameIdRole,
        TitleRole,
        PlatformRole,
        GroupRole,
        CountRole,
        CollapsedRole,
        InstalledRole,
        HueRole,
        IconUrlRole,
        HiddenRole,
        UpdatingRole,
        SortValueRole,
        CoverUrlRole,
        FavoriteRole,
        PlatformIconRole,
        IsNewRole,
    };

    Library(const QString &dataDir, const QString &cacheDir, NewLibrary newLibrary = NewLibrary::Plain,
            std::optional<LibraryPreload> preload = std::nullopt, QObject *parent = nullptr);

    static LibraryPreload preload(const QString &dataDir, const QString &cacheDir);
    static Library *create(QQmlEngine *, QJSEngine *);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void startRefresh();
    LibraryStore &store() { return m_store; }
    const LibraryStore &store() const { return m_store; }

    QVariantList platforms() const;
    QVariantList gameCounts() const;
    int gameCount() const { return m_visibleCount; }
    bool loading() const { return m_store.loading(); }
    QStringList problems() const { return m_problems; }
    bool readOnly() const { return m_store.readOnly(); }
    QString readOnlyNotice() const { return m_store.versionStatus().notice; }
    QString readOnlyShort() const { return m_store.versionStatus().shortNotice; }
    bool setupPending() const { return m_store.setupPending(); }
    Q_INVOKABLE QString finishSetup() { return m_store.finishSetup(); }

    QStringList platformFilter() const { return m_platformFilter; }
    void setPlatformFilter(const QStringList &platforms);
    QString onlyPlatform() const { return m_platformFilter.size() == 1 ? m_platformFilter.constFirst() : QString(); }
    // The rail picks one platform at a time, so showing it again with several picked goes back to All.
    void setRailHidden(bool hidden);
    // `[library] new_days`: a game added within that many days and never played has the New role; 0 = none has.
    int newDays() const { return m_newDays; }
    void setNewDays(int days);

    QString search() const { return m_search; }
    void setSearch(const QString &search);

    QString groupBy() const { return activeGroupBy(); }
    void setGroupBy(const QString &groupBy);

    bool gridView() const { return m_gridView; }
    void setGridView(bool gridView);

    QString sort() const { return m_sort; }
    void setSort(const QString &sort);
    bool sortDescending() const { return m_sortDescending; }
    void setSortDescending(bool descending);
    static const QStringList &sortOrders();

    bool installedOnly() const { return m_installedOnly; }
    void setInstalledOnly(bool on);
    bool favoritesOnly() const { return m_favoritesOnly; }
    void setFavoritesOnly(bool on);
    QStringList tagFilter() const { return m_tagFilter; }
    void setTagFilter(const QStringList &tags);
    bool matchAny() const { return m_matchAny; }
    bool tagMatchAll() const { return m_tagMatchAll; }
    void setMatchAny(bool any);
    void setTagMatchAll(bool all);
    QStringList statusFilter() const { return m_statusFilter; }
    void setStatusFilter(const QStringList &statuses);
    QStringList steamFilter() const { return m_steamFilter; }
    void setSteamFilter(const QStringList &kinds);
    QVariantList statuses() const;
    int yearFrom() const { return m_yearFrom; }
    void setYearFrom(int year);
    int yearTo() const { return m_yearTo; }
    void setYearTo(int year);
    double minRating() const { return m_minRating; }
    void setMinRating(double rating);
    QStringList playTimeFilter() const { return m_playTimeFilter; }
    void setPlayTimeFilter(const QStringList &times);
    QString lastPlayedFilter() const { return m_lastPlayedFilter; }
    void setLastPlayedFilter(const QString &period);
    QStringList achievementFilter() const { return m_achievementFilter; }
    void setAchievementFilter(const QStringList &states);
    QStringList excludedStatuses() const { return m_excludedStatuses; }
    QStringList excludedSteam() const { return m_excludedSteam; }
    QStringList excludedTags() const { return m_excludedTags; }
    QStringList excludedPlayTimes() const { return m_excludedPlayTimes; }
    QStringList excludedAchievements() const { return m_excludedAchievements; }
    enum FilterState { FilterOff, FilterIncluded, FilterExcluded };
    Q_ENUM(FilterState)
    // kind: "status", "steam", "tag", "playTime" or "achievement".
    Q_INVOKABLE void setFilterState(const QString &kind, const QString &value, int state);
    bool moreOpen() const { return m_moreOpen; }
    void setMoreOpen(bool open);
    QVariantList playTimeChoices() const;
    QVariantList achievementChoices() const;
    QVariantList yearHistogram() const;
    QVariantList ratingHistogram() const;
    int gamesWithoutYear() const;
    int gamesWithoutRating() const;
    bool showHidden() const { return m_showHidden; }
    void setShowHidden(bool show);
    bool showSortValue() const { return m_showSortValue; }
    void setShowSortValue(bool show);
    bool filtersActive() const;
    bool narrowingFiltersActive() const;
    int notInstalledHidden() const { return m_notInstalledHidden; }
    Q_INVOKABLE void clearFilters();
    QVariantList collections() const { return m_collections; }
    QString collectionId() const { return m_collectionId; }
    QVariantList railPins() const;
    // A platform picked as a place ("" = All games): it leaves a collection that is open from the rail.
    Q_INVOKABLE void showPlatform(const QString &id);
    QVariantMap collection() const;
    Q_INVOKABLE void openCollection(const QString &id);
    Q_INVOKABLE void closeCollection();
    Q_INVOKABLE QVariantMap collectionStates(const QStringList &ids) const;
    Q_INVOKABLE QString setCollectionMembers(const QStringList &ids, const QString &collectionId, bool member);
    Q_INVOKABLE QVariantMap collectionDraft(const QStringList &ids, bool fromFilters) const;
    Q_INVOKABLE QString collectionNameError(const QString &id, const QString &name) const;
    Q_INVOKABLE QVariantMap collectionDetails(const QString &id) const;
    Q_INVOKABLE QString editCollection(const QString &id, const QVariantMap &rules, const QStringList &dropAdded,
                                       const QStringList &dropRemoved, const QStringList &moreAdded = {},
                                       const QStringList &moreRemoved = {});
    Q_INVOKABLE int countCollectionMatches(const QString &id, const QVariantMap &rules, const QStringList &dropAdded,
                                           const QStringList &dropRemoved, const QStringList &moreAdded = {},
                                           const QStringList &moreRemoved = {}) const;
    Q_INVOKABLE QVariantList findGames(const QString &search, int limit) const;
    Q_INVOKABLE QString deleteCollection(const QString &id);
    Q_INVOKABLE QString setCollectionIcon(const QString &id, const QString &icon);
    Q_INVOKABLE QString setCollectionRailPin(const QString &id, bool pinned);
    // "" as beforeId puts it last.
    Q_INVOKABLE QString moveRailPinBefore(const QString &id, const QString &beforeId);
    Q_INVOKABLE QVariantList steamCollectionAccounts() const;
    Q_INVOKABLE QVariantMap readSteamCollections(const QString &accountId) const;
    Q_INVOKABLE QVariantMap importSteamCollections(const QString &accountId, const QStringList &steamIds);
    bool tagsOpen() const { return m_tagsOpen; }
    void setTagsOpen(bool open);
    bool savesUnfolded() const { return m_savesUnfolded; }
    void setSavesUnfolded(bool unfolded);
    Q_INVOKABLE void showFiltered(const QString &platform, const QStringList &statuses, const QStringList &tags);
    // Nothing is saved while it shows, so quitting there leaves the user's own view for the next start.
    Q_INVOKABLE void showTemporary(const QString &label, const QVariantMap &spec);
    Q_INVOKABLE void endTemporaryView();
    Q_INVOKABLE void finishTemporaryView();
    // Paired: the rows are reset once, at the last release, for changes made in between.
    Q_INVOKABLE void holdRebuilds() { ++m_rebuildHeld; }
    Q_INVOKABLE void releaseRebuilds();
    void refreshDates();
    QString temporaryView() const { return m_temporary ? m_temporary->label : QString(); }

    Q_INVOKABLE void toggleGroup(const QString &group);
    Q_INVOKABLE bool matchesSearch(const QString &text, const QString &search) const;
    Q_INVOKABLE int nextGameRow(int from, int step) const;
    // The row of a game that may be listed more than once: the copy in `group`, else the current row's copy, else the first.
    Q_INVOKABLE int rowOfGame(const QString &id, const QString &group = {}) const;
    Q_INVOKABLE QList<int> rowsOfGame(const QString &id) const;
    // The row the user is on, so a rebuild keeps them on the same copy of a game listed in several groups.
    Q_INVOKABLE void setCurrentRow(int row);
    Q_INVOKABLE QString groupAt(int row) const;
    Q_INVOKABLE int nextGroupRow(int from, int step) const;
    Q_INVOKABLE int collapseGroupAt(int row);
    Q_INVOKABLE int expandGroupNear(int row);
    Q_INVOKABLE int expandToGame(const QString &id);
    Q_INVOKABLE QString gameIdAt(int row) const;

    Q_INVOKABLE QString setGameValue(const QString &id, const QString &key, const QVariant &value);
    QString recordPlaySession(const QString &id, int minutes, const QDateTime &endedAt);

    Q_INVOKABLE QVariantList sameGameCandidates(const QString &id) const;
    Q_INVOKABLE QString linkCopy(const QString &id, const QString &other);
    Q_INVOKABLE QString unlinkCopy(const QString &id);
    // The copies in `id`'s group, this one first, then the others by platform name; empty when it isn't linked.
    Q_INVOKABLE QVariantMap copyRows(const QString &id) const;
    // One game's row as the Copies tab shows it (also `self` in copyRows, for a game that isn't linked yet).
    Q_INVOKABLE QVariantMap copyRow(const QString &id) const;
    Q_INVOKABLE QString setMainCopy(const QString &id);
    // changes: maps {op: "link"|"unlink"|"main", id}; "link" joins `id` to `gameId`'s group. One edit, one Undo.
    Q_INVOKABLE QString applyCopyChanges(const QString &gameId, const QVariantList &changes);

    Q_INVOKABLE QVariantMap historyFor(const QString &id) const;
    Q_INVOKABLE QVariantMap pageHistory(const QString &id);
    Q_INVOKABLE void media(const QString &id);
    Q_INVOKABLE void allMedia();
    Q_INVOKABLE QVariantMap madeVideoThumbnail(const QString &file) const;
    Q_INVOKABLE QVariantMap mediaGames(const QStringList &ids) const;
    Q_INVOKABLE QString mediaKey(const QString &id) const;
    Q_INVOKABLE QString setMediaFavorite(const QString &path, bool on);
    // Reads the set the media workers loaded; false before that. Bind it together with mediaFavoriteRevision.
    Q_INVOKABLE bool isMediaFavorite(const QString &path) const;
    int mediaFavoriteRevision() const { return m_mediaFavoriteRevision; }
    Q_INVOKABLE void achievements(const QString &id);
    // Looks up how many percent of all players unlocked each achievement of an app, by API name; never called back
    // when the lookup fails.
    using RarityFetcher = std::function<void(qint64 appId, QObject *context,
                                             std::function<void(const QHash<QString, double> &)> done)>;
    void setRarityFetcher(RarityFetcher fetcher) { m_rarityFetcher = std::move(fetcher); }
    Q_INVOKABLE void prepareClip(const QString &token, const QString &videoDir, const QString &ffmpeg);
    Q_INVOKABLE void discardClip(const QString &path);
    Q_INVOKABLE bool showClipFolder(const QString &folder);
    Q_INVOKABLE bool clipExists(const QString &videoDir) const;
    Q_INVOKABLE bool showSteamMediaFolder(const QString &id);
    Q_INVOKABLE void monthStats(int year, int month);
    Q_INVOKABLE void yearStats(int year);
    Q_INVOKABLE void overview();
    Q_INVOKABLE QString shortPlayTime(int minutes) const;
    Q_INVOKABLE QString sizeText(qint64 bytes, int precision = 1) const;
    Q_INVOKABLE QString playTime(int minutes, const QString &format) const;
    Q_INVOKABLE QVariantMap deleteSession(const QString &id, const QString &end);
    Q_INVOKABLE QString restoreSession(const QString &id, const QVariantMap &session);
    Q_INVOKABLE QVariantMap deleteDeviceSession(const QString &id, const QString &device, const QString &end);
    Q_INVOKABLE QString restoreDeviceSession(const QString &id, const QString &device, const QString &end);
    Q_INVOKABLE QVariantMap addSession(const QString &id, const QString &startIso, int minutes);

    Q_INVOKABLE QVariantMap gameAt(int row) const;
    Q_INVOKABLE QVariantMap gameWithId(const QString &id) const;

    QVariantList modManagers() const { return m_modManagers; }
    // A mod manager that is an AppImage and has a release source (its own, or the AppImage's).
    struct ModManagerUpdate
    {
        QString id;
        QString name;
        QString file;
        QString source;
        QString asset;
        bool prereleases = false;
    };
    QList<ModManagerUpdate> modManagerUpdates() const;
    // {appImage, source, asset, prereleases}: whether a typed program is an AppImage, and the update information in it.
    Q_INVOKABLE QVariantMap appImageSource(const QString &exe) const;
    Q_INVOKABLE QVariantList modManagersFor(const QString &gameId) const;
    // `values` has the file's keys; the result has the new `id`, or an `error`.
    Q_INVOKABLE QVariantMap addModManager(const QVariantMap &values);
    Q_INVOKABLE QString setModManagerValue(const QString &id, const QString &key, const QVariant &value)
    {
        return m_store.setModManagerValues(id, {{key, managerValue(key, value)}});
    }
    // Several keys written together, one file change.
    Q_INVOKABLE QString setModManagerValues(const QString &id, const QVariantMap &values);
    Q_INVOKABLE QString gameTitle(const QString &id) const
    {
        const Game *g = game(id);
        return g ? g->title : id;
    }
    // Steam, Epic, Proton and Linux games a manager can serve, by title.
    Q_INVOKABLE QVariantList linkableGames() const;
    // Whether an Epic game can lend its Wine prefix to a manager, read from Heroic's files when asked: `shareable`,
    // `sharedDefault`, `flatpak` and `native`.
    Q_INVOKABLE QVariantMap epicPrefixInfo(const QString &id) const;
    // What the manager dialog offers for a manager's own prefix (`id` empty for a new one): `runner` ("umu", "steam"
    // or "none") and the Proton versions (`tools`: name, displayName), the first being the default (empty name).
    // Looks at the disk, so only the dialog asks, when it opens.
    Q_INVOKABLE QVariantMap modManagerChoices(const QString &id) const;
    // The answer to the question about managers' shortcuts that umu makes unneeded; the error, or "".
    Q_INVOKABLE QString removeModManagerShortcuts() { return m_store.removeModManagerShortcuts(); }
    Q_INVOKABLE QString keepModManagerShortcuts() { return m_store.keepModManagerShortcuts(); }
    // What "Run with" offers: the Proton versions umu-launcher can use (`tools`: name, displayName), `missing` (what to
    // say when umu-run isn't on PATH, else empty), `steamFound` and the default for new games (`defaultRunWith`).
    // Looks at the disk, so only the editor asks, once per game it shows.
    Q_INVOKABLE QVariantMap umuChoices() const;
    Q_INVOKABLE QVariantMap modManagerUninstallChoices(const QString &id);
    QVariantMap uninstallModManager(const QString &id, bool files, bool prefix, bool shortcut, bool permanent);

    QVariantList emulatorList() const { return m_emulatorList; }
    Q_INVOKABLE QString setEmulatorValue(const QString &id, const QString &key, const QVariant &value);
    Q_INVOKABLE QString emulatorIdFor(const QString &name) const { return GameId::slug(name); }
    Q_INVOKABLE QString addEmulator(const QString &name, const QString &startFrom = {}, const QString &id = {})
    {
        return m_store.addEmulator(id.isEmpty() ? GameId::slug(name) : id, name, startFrom);
    }
    Q_INVOKABLE QString removeEmulator(const QString &id) { return m_store.removeEmulator(id); }
    Q_INVOKABLE int pinnedGames(const QString &emulatorId) const;
    Q_INVOKABLE QString emulatorsFile() { return m_store.emulatorsFile(); }
    QVariantList platformSettings() const { return m_platformSettings; }
    Q_INVOKABLE QVariant writtenValue(const QString &where, const QString &id, const QString &key) const;
    Q_INVOKABLE QString setPlatformValue(const QString &id, const QString &key, const QVariant &value)
    {
        return m_store.setPlatformValue(id, key, value);
    }
    Q_INVOKABLE QString platformIdFor(const QString &name) const { return GameId::slug(name); }
    Q_INVOKABLE QString addPlatform(const QString &name, const QString &id = {})
    {
        return m_store.addPlatform(id.isEmpty() ? GameId::slug(name) : id, name);
    }
    Q_INVOKABLE QString removePlatform(const QString &id) { return m_store.removePlatform(id); }
    Q_INVOKABLE QString movePlatform(const QString &id, int step);
    Q_INVOKABLE QString movePlatformBefore(const QString &id, const QString &beforeId);

    Q_INVOKABLE QVariantList matchRomFolders(const QString &parentPath) const;
    // {platform, name, folder} when `problem` says a platform's ROM folder is gone, else empty.
    Q_INVOKABLE QVariantMap missingRomFolder(const QString &problem) const;

    Q_INVOKABLE QString platformsFile() { return m_store.platformsFile(); }
    bool scanning() const { return m_store.scanning(); }

    Q_INVOKABLE void scanNow() { m_store.scanRoms(); }

    bool updatingNames() const { return m_updatingNames; }
    Q_INVOKABLE bool readsNames(const QString &platform) const;
    Q_INVOKABLE void updateRomNames(const QString &platform);
    QVariantList unsureRoms() const;
    Q_INVOKABLE QString answerUnsureRoms(const QStringList &asked, const QStringList &dlc);

    Q_INVOKABLE void copyHeroesNear(int row);

    QVariantMap steam() const;
    QVariantList steamWaiting() const { return m_steamWaiting; }
    QVariantList heroicWaiting() const { return m_heroicWaiting; }
    QVariantMap download() const { return m_download; }
    QVariantMap groupChange() const { return m_groupChange; }
    Q_INVOKABLE QString setSteamValue(const QString &key, const QVariant &value);
    QVariantMap heroic() const;
    Q_INVOKABLE QString setHeroicValue(const QString &key, const QVariant &value);
    Q_INVOKABLE QVariantList steamShortcuts() const;
    Q_INVOKABLE QString addSteamShortcuts(const QVariantList &appIds);
    Q_INVOKABLE QString addSteamShortcutAsModManager(qint64 appId, const QStringList &games = {});
    // A preset on or off in the games of one platform ("steam", "proton", "linux" or "epic"; the Launch presets page's
    // chips): all of them, or `ids`. Steam, Proton and Linux games carry launch options; Epic ones go through Heroic's
    // settings (and wait for Heroic to close).
    Q_INVOKABLE QString setPresetForAll(const QString &platform, const QString &preset, bool on);
    Q_INVOKABLE QString setPresetForGames(const QString &platform, const QString &preset, const QStringList &ids, bool on);
    // How many games of each platform there are ({totals: {platform: n}}, only platforms that have games) and how many
    // have each preset on ({on: {preset: {platform: n}}}). Reads each Epic game's settings, so ask while a page shows it.
    Q_INVOKABLE QVariantMap presetUsage() const;
    // The New preset dialog: what the draft would be (errors per field, `launch` = the launch options it gives a
    // game), then saving it as [presets.<id>] (`editing` empty for a new one) and removing a preset (a built-in one
    // goes back to its built-in version).
    Q_INVOKABLE QVariantMap checkSteamPreset(const QString &editing, const QString &name, const QString &note,
                                             const QString &env, const QString &wrapper, const QString &args) const;
    Q_INVOKABLE QString saveSteamPreset(const QString &editing, const QString &name, const QString &note,
                                        const QString &env, const QString &wrapper, const QString &args);
    Q_INVOKABLE QString removeSteamPreset(const QString &id);
    // The games of the platform, as `id`, `title` and whether the preset is `on`, by title.
    Q_INVOKABLE QVariantList presetGames(const QString &platform, const QString &id) const;
    Q_INVOKABLE QString undoSteamEdits(const QString &id);
    Q_INVOKABLE QString undoAllSteamEdits();
    // The Undo dialog's ticked rows: `steamWaiting` ids and `heroicWaiting` game ids; the first error, or "".
    Q_INVOKABLE QString undoWaitingEdits(const QStringList &steamIds, const QStringList &heroicIds);

    Q_INVOKABLE QVariantMap gameForEditing(const QString &id) const;
    Q_INVOKABLE bool steamPresetOn(const QString &launchOptions, const QString &preset) const;
    Q_INVOKABLE QString setSteamPreset(const QString &launchOptions, const QString &preset, bool on) const;
    Q_INVOKABLE QVariantMap emulatorChoices(const QString &platform) const;
    Q_INVOKABLE QVariantList igdbPlatformIds(const QString &platform) const;
    Q_INVOKABLE QVariantMap inspectRom(const QString &file) const;
    Q_INVOKABLE QVariantList installedApps() const;
    Q_INVOKABLE QVariantMap inspectFlatpak(const QString &appId) const;
    // "user", "system" or "" (not installed); `systemToo` is a per-user app with a system-wide copy under it.
    Q_INVOKABLE QString flatpakScope(const QString &appId) const;
    // The library's side of a Flatpak game's Uninstall, once flatpak has removed the app.
    QString finishFlatpakUninstall(const QString &id, const QString &action);
    // An app's icon as a file URL the art editor takes, an SVG or XPM drawn into a PNG in the cache.
    Q_INVOKABLE QString appIconArt(const QString &file) const;
    Q_INVOKABLE QString emulatorIcon(const QString &id) const;
    Q_INVOKABLE QStringList romNameFilters() const;
    Q_INVOKABLE QVariantMap addGame(const QString &file, const QString &platform, const QString &title,
                                    const QVariantMap &values, const QVariantMap &art);
    // What the install dialog starts from for an installer file: {path, fileName, title, kind ("inno", "nsis",
    // "other"), launchOptions, defaultProton}, with umuChoices() and steamChoices() merged in.
    Q_INVOKABLE QVariantMap installerInfo(const QString &file) const;
    // Where the installer puts the game: {folder, shown, windows (the Z:\ form), exists}; `chosen` empty is
    // [steam] install_folder/<title>.
    Q_INVOKABLE QVariantMap installFolderFor(const QString &title, const QString &chosen = {}) const;
    // Makes the game from its installer (values as addGame's): {id, error}. GameRunner.runInstaller starts it.
    // With `existingId`, the installer runs into that game instead (reinstallProton()): {id, error}.
    Q_INVOKABLE QVariantMap addInstaller(const QString &file, const QString &title, const QVariantMap &values,
                                         const QString &existingId = {});
    // The Proton games that aren't installed, for "Already in the library?": {id, title, iconUrl, detail, tag,
    // runWith, proton, prefix, installDir}, those that look like this installer's title first.
    Q_INVOKABLE QVariantList installTargets(const QString &file) const;
    // Picks the installed game's program (`pick` is an installCandidates() row): sets exe, install_dir, start_dir and
    // the link's arguments, ends install_state. {error} or {trashError} (the installer couldn't be trashed) or empty.
    Q_INVOKABLE QVariantMap finishInstall(const QString &id, const QVariantMap &pick, bool trashInstaller);
    Q_INVOKABLE QString saveGame(const QString &id, const QVariantMap &values);
    Q_INVOKABLE QString locateProgram(const QString &id, const QString &file);
    Q_INVOKABLE QString setArt(const QString &id, const QString &kind, const QString &file);
    // The icon in a Windows program as a PNG file to pick as the icon art, or empty when it has none.
    Q_INVOKABLE QString programIconFile(const QString &exe);
    // A Windows game with no icon art gets its program's icon as its icon art, once: what picks its program
    // (adding it, finishing its install) calls this, so removing the icon later stays removed.
    void adoptProgramIcon(const QString &id, const QString &exe);
    Q_INVOKABLE QString removeArt(const QString &id, const QString &kind);
    Q_INVOKABLE QVariantMap steamLocalArt(qint64 appId) const;
    Q_INVOKABLE qint64 steamAppFor(const QString &id) const;
    Q_INVOKABLE QString removeGame(const QString &id, bool wipe = false);
    // An emulated ROM game's Uninstall: {path, fileName, size} of its ROM file, empty when it has none there (a
    // store or program game, or the file is gone).
    Q_INVOKABLE QVariantMap romUninstallInfo(const QString &id) const;
    // Moves that file to the trash, then removes the game when `alsoRemove`; {error}, or {trashless} when only
    // deleting it for good would do (run again with `permanent`).
    QVariantMap uninstallRomGame(const QString &id, bool permanent, bool alsoRemove);
    Q_INVOKABLE QString unhideGame(const QString &id);
    // Whether the ROM folder scan made the game, which is what Remove from library works on.
    Q_INVOKABLE bool isScannedRom(const QString &id) const { return !m_store.indexPlatformOf(id).isEmpty(); }
    // Puts a removed game back: `key` is a ROM's path or a store game's id, as in removedGames. A ROM is found by the
    // next scan, a store game by the next sync.
    Q_INVOKABLE QString restoreRemovedGame(const QString &platform, const QString &key);
    Q_INVOKABLE QString setGamesValue(const QStringList &ids, const QString &key, const QVariant &value);
    Q_INVOKABLE QString retagGames(const QStringList &ids, const QStringList &add, const QStringList &remove);

    void setUndoDir(const QString &dir);
    // Where the Epic edits waiting for Heroic to close are kept; read now and applied once Heroic is closed.
    void setHeroicPendingFile(const QString &path);
    // Where the Epic games that already had their turn at the ticked presets are kept (see seeEpicGames()).
    void setHeroicSeenFile(const QString &path);
    // For tests and screenshots: stands in for looking at the running processes.
    void setHeroicRunningCheck(std::function<bool()> check) { m_heroicRunning = std::move(check); }
    Q_INVOKABLE bool heroicRunning() const { return m_heroicRunning(); }
    // Legendary's visible jobs (LegendaryJobs::jobs()): an update, install or repair job sets its game Downloading or Queued (Verifying for a repair).
    void setEpicJobs(const QVariantList &jobs);
    bool heroicChecksUpdates() const { return m_heroicSettings.checkUpdates; }
    QString epicInstallFolder() const { return m_heroicSettings.epicInstallFolder; }
    QString epicInstallWine() const { return m_heroicSettings.epicInstallWine; }
    void setViewStateFile(const QString &file);
    LibraryUndo &undoLog() { return m_undo; }
    Q_INVOKABLE void beginEditUndo(const QString &id);
    Q_INVOKABLE void discardEditUndo();
    Q_INVOKABLE QString undo(quint64 token);

    Q_INVOKABLE QVariantMap uninstallChoices(const QString &id);
    // `shownPrefix` is the prefix folder as uninstallChoices() gave it: deleting a chosen one needs it, so the
    // folder deleted is the one the user saw.
    QVariantMap uninstallProtonGame(const QString &id, bool files, bool prefix, bool shortcut,
                                    const QString &action, bool permanent, const QString &shownPrefix = {});
    Q_INVOKABLE QVariantMap epicUninstallChoices(const QString &id);
    QString epicAppName(const QString &id) const;
    QString pendingEditsName(const Game &g) const;
    void applyHeroicPending();
    void saveHeroicPending() const;
    // Turns on Epic's ticked presets in each installed Epic game Lattis sees for the first time.
    void seeEpicGames();
    // An Epic game's Heroic settings for Properties; see docs/code/heroic.md.
    QVariantMap heroicSettingsFor(const QString &id) const;
    Q_INVOKABLE bool heroicPresetOn(const QVariantMap &settings, const QString &preset) const;
    Q_INVOKABLE QVariantMap setHeroicPreset(const QVariantMap &settings, const QString &preset, bool on) const;
    Q_INVOKABLE QString saveHeroicSettings(const QString &id, const QVariantMap &settings);
    QString applyHeroicEdits(const QString &root, const QString &appName, const HeroicGameEdits &edits);
    // Writes the edits now, or queues them while Heroic runs; the error, or empty.
    QString queueHeroicEdits(const QString &appName, const HeroicGameEdits &edits);
    QVariantList wineChoices(const HeroicWine &current) const;
    // The Install dialog's Wine part: {wines, wine (Heroic's default), prefixDir}; empty without Heroic.
    QVariantMap epicInstallWine(const QString &id) const;
    // Before an install: the picked Wine (when it differs from the default) and the game's own prefix (empty
    // for the shared one) go into Heroic's settings for the game.
    QString setEpicInstallSettings(const QString &id, const QVariantMap &wine, const QString &prefix);
    QVariantMap removeEpicPrefix(const QString &id, bool permanent);
    QString epicInstallDir(const QString &id) const;
    // Legendary deletes only the manifest's files, so what the game made while running (shader caches) stays.
    void removeEpicLeftovers(const QString &id, const QString &installDir);
    // Without `can`, every folder counts as trashable up front (the move itself can still refuse).
    void setTrash(const Uninstall::Trash &trash, const Uninstall::CanTrash &can = {})
    {
        m_trash = trash;
        m_canTrash = can ? can : [](const QString &) { return true; };
    }
    // The folders among `folders` the trash would refuse, written for the dialog; empty when `permanent`.
    QString trashRefusals(const QStringList &folders, bool permanent) const;

    QVariantList tags() const { return m_tags; }
    QStringList missingDefaultTags() const { return m_missingDefaultTags; }
    QVariantList hiddenGames() const { return m_hiddenGames; }
    QVariantList ignoredRoms() const { return m_ignoredRoms; }
    // Every removed game, ROMs and store games: {kind: "rom"|"store", platform, platformName, key, title}.
    QVariantList removedGames() const { return m_removedGames; }
    Q_INVOKABLE QString addTag(const QString &name, int color) { return m_store.addTag(name, color); }
    Q_INVOKABLE QString addDefaultTags() { return m_store.addDefaultTags(); }
    Q_INVOKABLE QString setTagColor(const QString &name, int color) { return m_store.setTagColor(name, color); }
    Q_INVOKABLE QString renameTag(const QString &from, const QString &to);
    Q_INVOKABLE QString removeTag(const QString &name);
    Q_INVOKABLE int nextTagColor(int paletteSize) const;
    Q_INVOKABLE QStringList igdbTags(const QStringList &facets, const QStringList &has) const;
    QList<std::pair<QString, QStringList>> tagMappings() const;

    const Game *game(const QString &id) const;
    const Game *gameIncludingHidden(const QString &id) const;

    QList<LookupGame> lookupGames() const;
    QHash<QString, QString> saveGames(const QList<std::pair<QString, QVariantMap>> &games);
    QHash<QString, QString> setArts(const QList<std::array<QString, 3>> &art);
    const Platform *platform(const QString &id) const;
    const QList<EmulatorDef> &emulators() const { return m_emulators; }
    const QList<Game> &allGames() const { return m_games; }
    const QHash<QString, EmulatorInstall> &installs() const { return m_store.snapshot().installs; }
    // Choosing a prefix folder: see PrefixCheck for what the maps hold and when each call is made.
    Q_INVOKABLE QVariantMap checkPrefix(const QString &folder, const QString &proton = {}) const;
    Q_INVOKABLE QVariantMap checkPrefixFolder(const QString &folder) const;
    // linkForProton() on a plain Wine prefix: only once the user chose to use it, or a copy of it.
    Q_INVOKABLE QString prepareWinePrefix(const QString &folder);
    Q_INVOKABLE QString newPrefixFolder(const QString &title) const;
    // Where "Use a copy" puts a Wine prefix's copy.
    Q_INVOKABLE QString wineCopyTarget(const QString &source, const QString &title) const;
    Q_INVOKABLE bool setsPrefix(const QString &launchOptions) const;
    Q_INVOKABLE QVariantMap prefixInfo(const QString &gameId, const QString &folder) const;
    Q_INVOKABLE QVariantMap prefixFolderState(const QString &folder) const;
    // `launchOptions`: the ones about to be saved, when they differ from the game's.
    Q_INVOKABLE QVariantMap prefixQuestion(const QString &id, const QString &folder, bool becomesPrefix,
                                           const QVariant &launchOptions = {}) const;
    // The other games that use a prefix folder, and what to say when one runs it with another Proton.
    Q_INVOKABLE QVariantMap prefixSharing(const QString &id, const QString &folder, const QString &proton) const;
    // Both start prefixMove(), whose finished() has the result; an error means nothing was started.
    Q_INVOKABLE QString movePrefix(const QString &id, const QString &folder, const QString &launchOptions);
    Q_INVOKABLE QString copyPrefix(const QString &source, const QString &target);
    PrefixMoveJob *prefixMove() { return &m_prefixMove; }
    // Moving every game's prefix into the default folder. The candidates, by title, are the Proton games
    // whose prefix isn't directly in it: {id, title, from, to, state ("move", "assign", "blocked"), why,
    // madeHere, fromSteam (from is Steam's own folder), otherDrive}. None while that folder isn't there.
    Q_INVOKABLE QVariantList prefixMoveCandidates() const;
    // Measures their prefixes: prefixBatch()'s sizes and measuring.
    Q_INVOKABLE void moveSize(const QStringList &ids);
    // Bytes free on the default folder's drive; -1 when unknown.
    Q_INVOKABLE double prefixFolderFree() const;
    // Starts prefixBatch() on these candidates, or says why it can't.
    Q_INVOKABLE QString movePrefixes(const QStringList &ids);
    PrefixBatch *prefixBatch() { return &m_prefixBatch; }
    // A move, a copy or a batch of moves is under way.
    bool movingPrefixes() const { return m_prefixMove.running() || m_prefixBatch.running(); }
    // What runs in a game's prefix, or could write to it.
    enum class PrefixUse { Free, Game, ModManager, Program, Steam };
    // A prefix move closes Steam only for a game that has a shortcut there; umu-launcher games have none.
    Q_INVOKABLE bool prefixNeedsSteam(const QString &id) const;
    void setPrefixUse(std::function<PrefixUse(const QString &id)> use) { m_prefixUse = std::move(use); }
    // A path as the last prefix move left it; unchanged when it wasn't in the moved folder.
    Q_INVOKABLE QString movedPath(const QString &path) const;
    // The mod managers that run in the game's prefix.
    QList<ModManager> prefixManagers(const QString &id) const;
    // Why a game's prefix can't be moved right now; empty = it can.
    void setPrefixGuard(std::function<QString(const QString &id)> guard) { m_prefixGuard = std::move(guard); }
    // The prefix folder of a Proton game, or of a mod manager's own; empty while there's none.
    QString protonPrefix(const QString &gameId) const;
    QString protonPrefix(const ModManager &manager) const;
    // The folder saves are backed up into, for the overview's "never backed up"; without it that row is left out.
    void setBackupFolder(std::function<QString()> folder) { m_backupFolder = std::move(folder); }
    // The overview's Compatibility card: the cached ProtonDB tier of each app id, and the ids with no fresh entry
    // (answered as `protonDbPending`, which the page asks ProtonDB for one by one). Without them the card counts nothing.
    void setProtonDb(std::function<QHash<qint64, QString>(const QList<qint64> &)> tiers,
                     std::function<QList<qint64>(const QList<qint64> &)> unfresh)
    {
        m_protonTiers = std::move(tiers);
        m_protonUnfresh = std::move(unfresh);
    }

signals:
    void platformFilterChanged();
    void searchChanged();
    void groupByChanged();
    void gridViewChanged();
    void sortChanged();
    void showSortValueChanged();
    void filtersChanged();
    void moreOpenChanged();
    void achievementStatesChanged();
    void collectionsChanged();
    void collectionChanged();
    void temporaryViewChanged();
    // restored: Back put the old view back; otherwise the user changed something and kept this one.
    void temporaryViewEnded(bool restored);
    void temporaryViewEndRequested();
    void tagsOpenChanged();
    void savesUnfoldedChanged();
    void notInstalledHiddenChanged();
    void platformsChanged();
    void gamesChanged();
    void loadingChanged();
    void problemsChanged();
    void emulatorsChanged();
    void modManagersChanged();
    void platformSettingsChanged();
    void scanningChanged();
    void updatingNamesChanged();
    void unsureRomsChanged();
    void setupPendingChanged();
    void tagsChanged();
    void hiddenGamesChanged();
    void ignoredRomsChanged();
    void removedGamesChanged();
    void steamChanged();
    void heroicChanged();
    void steamWaitingChanged();
    void heroicWaitingChanged();
    void downloadChanged();
    void groupChangeChanged();
    void uninstallSizes(const QString &id, const QString &installDir, const QString &prefix);
    void reloaded();
    void monthStatsReady(int year, int month, const QVariantMap &stats);
    void yearStatsReady(int year, const QVariantMap &stats);
    void overviewReady(const QVariantMap &overview);
    void overviewAchievementsRead();
    void pageHistoryReady(const QString &id, const QVariantMap &played);
    void mediaReady(const QString &id, const QVariantList &clips);
    void mediaLimited(const QString &id);
    void mediaFoldersChanged(const QString &id);
    void videoThumbnailReady(const QString &file, const QString &thumbnail, const QString &length);
    void allMediaReady(const QVariantList &batch, bool done);
    void mediaFavoriteChanged(const QString &path, bool on);
    void achievementsReady(const QString &id, const QVariantList &achievements);
    void clipPrepared(const QString &token, const QString &path, const QString &error);
    void historyChanged(const QStringList &ids);
    // A change the user can undo; token 0 means it can't be, and `text` says so. `failure` is the
    // title where `text` is an error, else empty.
    void undoOffered(quint64 token, const QString &text, const QString &failure);
    // The token undoes nothing from here on.
    void undoDropped(quint64 token);

private:
    RarityFetcher m_rarityFetcher;
    void requestVideoThumbnails(const QVariantList &items);
    QSharedPointer<MediaFavoriteState> mediaFavoriteState();
    static QString gameFileOf(const QString &id);
    QString editGames(const QStringList &ids, const QString &text, const std::function<QString(const QString &)> &change);
    quint64 commitUndo(const QString &text);
    void rollBackEdit();
    QHash<QString, QString> planCopyChanges(const QString &gameId, const QVariantList &changes, QString &error) const;
    QString writeCopyPlan(const QHash<QString, QString> &plan, const QString &text, bool joinPendingUndo = false);
    QString otherGroupTitle(const Game &g, const Game &other) const;
    QString movePlatformWith(const QString &id, const std::function<QString()> &move);
    struct StatsInput;
    StatsInput statsInput() const;
    QVariantMap gameMap(const Game &g) const;
    QVariantList linkedCopies(const Game &g) const;
    struct Row
    {
        int game = -1; // -1 = group header
        QString group;
        int count = 0;
    };

    void rebuild();
    void rebuildGroup(const QString &group);
    void updateOrder();
    QVariantMap steamChoices() const;
    QVariantMap inspectProgram(const QString &path) const;
    QVariantMap inspectLinuxProgram(const QString &path, LinuxProgramKind kind) const;
    QString linuxProgramProblem(const QString &path) const;
    QVariantList linuxPresets(bool flatpak = false) const;
    Uninstall::Places uninstallPlaces(const QString &id, const QStringList &skipManagers = {}) const;
    // What of the library's could be inside a prefix besides what uninstallPlaces() lists.
    void addPrefixContents(Uninstall::Places &places, const QString &id, const QStringList &skipManagers = {}) const;
    // Why a game's prefix mustn't be moved, besides other games using it; empty = it can be.
    QString prefixMoveRefusal(const QString &id, const QString &from, const QString &launchOptions) const;
    // The same, as who is in the way: whose files the folder holds, else whose launch options name it.
    struct PrefixHold
    {
        QString holds;
        QString namedBy;
    };
    PrefixHold prefixHold(const QString &id, const QString &from, const QString &launchOptions) const;
    // A Proton game as a bulk move sees it; nullopt when it isn't one, or its prefix is in the default
    // folder already. `recheck` words the reasons for a game the batch skips.
    std::optional<PrefixBatch::Item> prefixCandidate(const QString &id, const QString &defaultFolder,
                                                     const QStringList &reserved, bool recheck) const;
    QList<PrefixBatch::Item> prefixCandidates() const;
    PrefixMove::Failure sharedReason(const QString &id, const QString &folder, bool recheck) const;
    PrefixMove::Failure useReason(const QString &id, bool recheck) const;
    QString assignPrefix(const PrefixBatch::Item &item);
    static PrefixMove::Failure holdReason(const PrefixHold &hold);
    // movePrefix() once nothing else runs; `batch` words the guard's refusals for the batch's results.
    PrefixMove::Failure startPrefixMove(const QString &id, const QString &folder, const QString &launchOptions,
                                        bool batch);
    MovedFolder noteMove(const QString &from, const QString &to);
    QString commitPrefixMove(const QString &id, const QList<std::pair<QString, QVariant>> &values,
                             const MovedFolder &folder);
    QString moveFavorites(const MovedFolder &folder);
    // Why a game's own folder mustn't be deleted, its prefix considered; empty = it can be.
    QString filesRefusal(const QString &id, const QString &dir) const;
    // Adds accessText and accessCommand when a Flatpak Steam may not reach a prefix folder.
    void addSteamAccess(QVariantMap &out, const QString &folder) const;
    struct PrefixUser
    {
        QString name;
        QString proton; // the version it runs with; empty for none, or one that isn't Lattis's to know
    };
    // The games other than `id` whose prefix is `folder`, by title; the mod managers that run in it.
    QList<PrefixUser> prefixGames(const QString &id, const QString &folder) const;
    QStringList prefixModManagers(const QString &folder) const;
    // Why a game's prefix folder mustn't be deleted, worded to follow "It stays: "; empty = it can be.
    QString prefixRemovalRefusal(const QString &id, const QString &folder) const;
    static QString listed(const QStringList &names); // "A, B and C"
    bool updatePlatforms();
    void filtersEdited();
    ListSettings workingSettings() const;
    ListSettings listSettings() const;
    void updateCollections();
    CollectionMatcher matcherOf(const Collection &collection) const
    {
        return CollectionMatcher(collection, &m_tagNames, [this](const Game &g) { return achievementStateOf(g); });
    }
    QVariantMap detailsOf(const Collection &collection) const;
    QString renameTagInCollections(const QString &from, const QString &to);
    bool enterCollection(const QString &id, bool rebuildNow);
    void leaveCollection(bool rebuildNow);
    bool openFromRail() const;
    void applyListSettings(const ListSettings &settings);
    void loadListSettings();
    void saveListSettings();
    QString settingsFile() const { return m_store.dataDir() + QStringLiteral("/settings.toml"); }
    bool ensureSettingsFile() const;
    // An empty value removes the key, leaving its default.
    QString setPresetFor(const QString &platform, const QString &preset, bool on, const QStringList &only);
    // The games of a platform that can have a preset on (Epic's: the installed ones).
    QList<const Game *> presetGamesOf(const QString &platform) const;
    QString saveSettingsValue(const QString &section, const QString &key, const QString &formatted);
    QVariantMap buildSteam() const;
    QVariantList buildSteamWaiting() const;
    void updateHeroicWaiting();
    void updateSteam();
    QVariantMap buildHeroic() const;
    void updateHeroic();
    void updateDownloads();
    bool applyDownloads();
    bool applyEpicJobs();
    void updateDownloadBar();
    QStringList effectiveTags() const;
    QStringList effectiveExcludedTags() const;
    bool exclusionsActive() const;
    FilterConditions activeFilters() const;
    QStringList existingPlatforms(const QStringList &platforms) const;
    QStringList restorablePlatforms(const QStringList &saved) const;
    bool passesFilters(const Game &game, const FilterConditions &filters, const QDateTime &now) const;
    QString achievementStateOf(const Game &game) const;
    QHash<qint64, qint64> achievementStamps() const;
    void readAchievements();
    void updateAchievementStates();
    bool achievementsWanted() const
    {
        return !m_achievementFilter.isEmpty() || !m_excludedAchievements.isEmpty() || m_sort == QLatin1String("achievements") || collectionsWantAchievements();
    }
    bool collectionsWantAchievements() const;
    const QString &activeGroupBy() const { return m_gridView ? m_gridGroupBy : m_groupBy; }
    QString collapseKey(const QString &group) const { return activeGroupBy() + u'/' + group; }
    QList<Row> computeRows(bool *showingGroups, int *notInstalled, bool expandAll = false) const;
    void reloadFromStore();
    void reloadFromBuilt(BuiltLibrary built);
    void saveViewState() const;
    QUrl heroDisplayUrl(const Game &game) const;
    void makeNextHeroCopy();
    void heroCopyFinished();
    QString rowKey(const Row &row) const;
    bool applyRowChanges(const QList<Row> &rows, const QStringList &oldKeys, const QStringList &newKeys);
    bool applyRowMove(const QList<Row> &rows, const QStringList &oldKeys, const QStringList &newKeys);
    QString launchTip(const Game &game) const;
    QVariantList buildEmulatorList() const;
    QVariantList buildModManagers() const;
    void ensureManagerMenuEntry(const QString &id, const ModManager &manager);
    struct ManagerAppImage
    {
        QString file;
        UpdateSource embedded;
    };
    // Empty `file` unless the program runs directly and is an AppImage or a .exe that is there. A .exe has no embedded source.
    ManagerAppImage managerAppImage(const QString &exe) const;
    // QML lists arrive as QVariantList; the file's list keys take a QStringList.
    static QVariant managerValue(const QString &key, const QVariant &value);
    QVariantList buildPlatformSettings() const;

    struct PlatformProblem
    {
        QString text;
        QString command;
        bool addToProblems = true;
        bool serious = false; // lights the app menu's dot
    };
    QList<PlatformProblem> platformProblems(const Platform &known, const Platform &written,
                                            const QList<EmulatorDef> &emulators) const;

    static inline Library *s_instance = nullptr;

    LibraryStore m_store;
    LibraryUndo m_undo;
    // After the store, which its commits write to, so it stops first.
    PrefixMoveJob m_prefixMove;
    // After the job it runs on, so it stops listening first.
    PrefixBatch m_prefixBatch{m_prefixMove};
    MovedFolder m_movedFolder;
    std::function<QString(const QString &)> m_prefixGuard;
    std::function<PrefixUse(const QString &)> m_prefixUse;
    QHash<quint64, std::function<void()>> m_afterUndo;
    // Where commitUndo() leaves its offer instead of sending it, while set.
    std::pair<quint64, QString> *m_heldOffer = nullptr;
    // The program icons programIconFile() wrote, until the app closes.
    QTemporaryDir m_programIcons;
    Uninstall::Trash m_trash = Uninstall::systemTrash;
    Uninstall::CanTrash m_canTrash = Uninstall::systemCanTrash;
    QList<Game> m_games;
    int m_visibleCount = 0;
    QStringList m_foldedTitles;
    QList<int> m_order;
    QList<Row> m_rows;
    QString m_currentGame;
    QString m_currentGroup;
    std::function<QString()> m_backupFolder;
    std::function<QHash<qint64, QString>(const QList<qint64> &)> m_protonTiers;
    std::function<QList<qint64>(const QList<qint64> &)> m_protonUnfresh;
    QList<qint64> m_protonPending;
    struct AchievementEntry
    {
        int unlocked = 0;
        int total = 0;
        qint64 stamp = 0; // the game's play time and last play when it was read; a different one reads it again
    };
    QHash<qint64, AchievementEntry> m_achievementCache;
    QHash<QString, AchievementEntry> m_achievementOf; // by game id, a linked group's best copy
    bool m_achievementsRunning = false;
    bool m_achievementsRead = false; // the first pass has finished
    QList<Platform> m_platforms;
    QList<Platform> m_allPlatforms;
    QList<EmulatorDef> m_emulators;
    QVariantList m_emulatorList;
    QVariantList m_modManagers;
    // The update information read from an AppImage, kept while its size and time are the same.
    struct EmbeddedSource
    {
        qint64 size = 0;
        qint64 modified = 0;
        UpdateSource source;
    };
    mutable QHash<QString, EmbeddedSource> m_embeddedSources;
    QVariantList m_platformSettings;
    QVariantList m_tags;
    QStringList m_missingDefaultTags;
    QVariantList m_hiddenGames;
    QVariantList m_ignoredRoms;
    QVariantList m_removedGames;
    QHash<QString, QList<PlatformProblem>> m_platformProblems;
    QStringList m_problems;
    QStringList m_seriousProblems; // those of m_problems, but the list settings', that light the app menu's dot
    QSet<QString> m_collapsed;
    QStringList m_platformFilter;
    bool m_railHidden = false;
    int m_newDays = 14; // LibraryOverview::kDefaultNewDays; the app sets it from General at start
    QString m_viewStateFile;
    QStringList m_restorePlatforms;
    QTimer m_viewStateTimer;
    QString m_search;
    QStringList m_searchWords;
    QString m_sort = QStringLiteral("title");
    bool m_sortDescending = false;
    bool m_installedOnly = true;
    bool m_favoritesOnly = false;
    QStringList m_tagFilter;
    bool m_matchAny = false;
    bool m_tagMatchAll = false;
    QStringList m_statusFilter;
    QStringList m_steamFilter;
    int m_yearFrom = 0;
    int m_yearTo = 0;
    double m_minRating = -1;
    QStringList m_playTimeFilter;
    QString m_lastPlayedFilter;
    QStringList m_achievementFilter;
    QStringList m_excludedStatuses;
    QStringList m_excludedSteam;
    QStringList m_excludedTags;
    QStringList m_excludedPlayTimes;
    QStringList m_excludedAchievements;
    bool m_moreOpen = false;
    bool m_showHidden = false;
    // The filters and platform of the normal view while a collection is open; saveListSettings writes these.
    struct HeldFilters
    {
        ListSettings list;
        QStringList steam;
        QStringList excludedSteam;
        QStringList platforms;
    };
    std::optional<HeldFilters> m_held;
    struct TemporaryView
    {
        QString label;
        ListSettings list;
        QStringList steam;
        QStringList excludedSteam;
        QStringList platforms;
        QString search;
        QString collectionId;
    };
    std::optional<TemporaryView> m_temporary;
    bool m_applyingTemporary = false;
    bool m_deferTemporaryEnd = false;
    // While set, rebuild() only marks the rows stale: a reset costs ~100 ms at 2000 games, as the
    // views remake what they show, so a batch of filter changes resets once at its end.
    int m_rebuildHeld = 0;
    bool m_rebuildPending = false;
    struct RebuildBatch
    {
        Library *library;
        explicit RebuildBatch(Library *l) : library(l) { ++library->m_rebuildHeld; }
        ~RebuildBatch();
        RebuildBatch(const RebuildBatch &) = delete;
        RebuildBatch &operator=(const RebuildBatch &) = delete;
    };
    void keepTemporaryView();
    // The open collection sets its own sort or grouping; the held list has the ones to go back to.
    bool m_viewOverridden = false;
    void applyCollectionView(const Collection &collection);
    void applyView(const QString &sort, bool descending, const QString &groupBy, const QString &gridGroupBy);
    QString m_collectionId;
    std::optional<CollectionMatcher> m_matcher;
    QVariantList m_collections;
    QString m_restoreCollection;
    bool m_tagsOpen = true;
    bool m_savesUnfolded = false;
    int m_allMediaGeneration = 0;
    int m_mediaFavoriteRevision = 0;
    QSharedPointer<MediaFavoriteState> m_mediaFavorites;
    VideoThumbnailMaker *m_videoThumbnails = nullptr;
    QHash<QString, QVariantMap> m_madeVideoThumbnails;
    bool m_showSortValue = true;
    int m_notInstalledHidden = 0;
    QSet<QString> m_tagNames;
    ListSettings m_savedList;
    QStringList m_listProblems;
    bool m_listUnreadable = false; // m_listProblems is settings.toml not parsing
    SteamSettings m_steamSettings = parseSteamSettings({}, {}).value;
    mutable QVariantMap m_steam;
    HeroicSettings m_heroicSettings;
    mutable QVariantMap m_heroic;
    QHash<QString, HeroicGameEdits> m_heroicPending; // by app name
    QString m_heroicPendingFile;
    QString m_heroicSeenFile;
    QSet<QString> m_heroicSeen; // app names
    QTimer m_heroicPendingTimer;
    std::function<bool()> m_heroicRunning = [] { return HeroicLocate::running(); };
    SteamDownloads m_downloads;
    QVariantList m_steamWaiting;
    QVariantList m_heroicWaiting;
    QVariantMap m_download;
    struct EpicJob
    {
        bool running = false;
        int percent = -1;
        bool verify = false;
        bool operator==(const EpicJob &) const = default;
    };
    QHash<QString, EpicJob> m_epicJobs; // by appName: the jobs the runner shows
    QHash<QString, GameUpdate> m_epicOriginal; // what each overlaid game showed before its job
    QSet<QString> m_epicOverlaid;     // game ids whose update state comes from a job
    QFileSystemWatcher m_settingsWatcher;
    QTimer m_settingsTimer;
    QVariantMap m_groupChange;
    QTimer m_groupChangeTimer;
    QString m_groupBy = QStringLiteral("platform");
    QString m_gridGroupBy = QStringLiteral("none");
    bool m_gridView = false;
    bool m_showingGroups = false;

    QString m_cacheDir;
    QHash<QString, QString> m_heroFiles;
    QSet<QString> m_heroSettled;
    QFutureWatcher<HeroCache::Result> m_heroCopy;
    QString m_heroCopyId;
    QString m_heroCopyStem;
    QString m_heroFocus;
    bool m_updatingNames = false;
    bool m_heroCopiesStarted = false;
    bool m_heroFailureLogged = false;
};
