#include "app/services.h"
#include "core/runlogged.h"

#include "core/dateformat.h"
#include "core/datamove.h"
#include "core/applog.h"
#include "core/apppaths.h"
#include "core/gamepagemigration.h"
#include "core/generalsettings.h"
#include "core/notifications.h"
#include "core/restart.h"
#include "core/uninstall.h"
#include "install/appiconsync.h"
#include "install/applocation.h"
#include "install/appupdate.h"
#include "install/ffmpegtool.h"
#include "install/githubauth.h"
#include "install/installer.h"
#include "install/releasefetcher.h"
#include "launch/launchcommand.h"
#include "library/romdbfetch.h"
#include "metadata/bulklookup.h"
#include "metadata/metadataclient.h"
#include "metadata/protondb.h"
#include "saves/gamesaves.h"
#include "saves/savesbackuplibrary.h"
#include "saves/savessettings.h"
#include "backup/backups.h"
#include "steam/friendsactivity.h"
#include "steam/steamfriends.h"
#include "steam/steamlibrarysync.h"
#include "steam/steammessages.h"
#include "steam/steamstatus.h"

#include <QClipboard>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QImageReader>
#include <QLocale>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QUrl>
#include <QTimer>
#include <QtConcurrent>

#include <utility>

Q_LOGGING_CATEGORY(lcStartup, "lattis.startup")

Services::Services(const QString &dataDirectory, const QStringList &arguments, const QString &crashedLog)
    : m_dataDir(dataDirectory)
{
    const QString &dataDir = m_dataDir;

    // Set before the library is built, which sorts titles in the default locale. A missing
    // settings.toml gives the same default as the file the theme creates.
    {
        QFile file(dataDir + QStringLiteral("/settings.toml"));
        const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        if (!parseGeneralSettings(bytes, QStringLiteral("settings.toml")).value.systemLocale)
            QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    }
    // The cache is read and the game list built while the theme and settings load.
    QFuture<LibraryPreload> libraryPreload = runLogged(&Library::preload, dataDir, AppPaths::cacheDir());

    // All are exposed to QML as singletons (see their create()); they must outlive the engine.
    // Theme first: it creates settings.toml, which Actions and General read too.
    Theme &theme = m_theme.emplace(dataDir);
    {
        QString migrationError;
        const QString marker = AppPaths::stateDir() + QStringLiteral("/game-page-migrated-") + AppPaths::dataDirKey(dataDir);
        GamePageMigration::run(dataDir + QStringLiteral("/settings.toml"), marker, theme.legacyGamePage(), &migrationError);
        if (!migrationError.isEmpty())
            qCWarning(lcStartup).noquote() << "can't move the game page settings out of the style:" << migrationError;
    }
    General &general = m_general.emplace(dataDir);
    general.setVerboseFlag(arguments.contains(QLatin1String("--verbose")));
    general.setMissingLibrary(Paths::tilde(AppPaths::missingLibrary(), QDir::homePath()));
    DateFormat::setSystemLocale(general.systemLocale());
    m_actions.emplace(dataDir);
    RomDbFetch::setEnabled(true);
    Library &library = m_library.emplace(dataDir, AppPaths::cacheDir(), NewLibrary::WithSetup, libraryPreload.takeResult());
    // Qt Quick's first image load calls supportedImageFormats(), which loads every image format
    // plugin installed: about 40 ms on a desktop with KDE's set, on the GUI thread during the QML
    // load. Started here, it overlaps the QML load; earlier, it slowed the theme down as much.
    (void)runLogged([] { QImageReader::supportedImageFormats(); });
    library.store().setStateDir(AppPaths::stateDir());
    if (const QByteArray fake = qgetenv("LATTIS_HEROIC_RUNNING"); !fake.isEmpty())
        library.setHeroicRunningCheck([running = fake != "0"] { return running; });
    library.setHeroicPendingFile(AppPaths::stateDir() + QStringLiteral("/heroic-pending-")
                                 + AppPaths::dataDirKey(dataDir) + QStringLiteral(".json"));
    library.setHeroicSeenFile(AppPaths::stateDir() + QStringLiteral("/heroic-seen-")
                              + AppPaths::dataDirKey(dataDir) + QStringLiteral(".json"));
    library.setUndoDir(AppPaths::stateDir() + QStringLiteral("/undo"));
    // Before the view state: several saved platforms are only restored while the rail is hidden.
    library.setRailHidden(general.railHidden());
    QObject::connect(&general, &General::railHiddenChanged, &library,
                     [&library, &general] { library.setRailHidden(general.railHidden()); });
    library.setNewDays(general.newDays());
    QObject::connect(&general, &General::overviewChanged, &library,
                     [&library, &general] { library.setNewDays(general.newDays()); });
    QObject::connect(&general, &General::dateFormatChanged, &library, [&library] { library.refreshDates(); });
    library.setViewStateFile(AppPaths::stateDir() + QStringLiteral("/view-") + AppPaths::dataDirKey(dataDir)
                             + QStringLiteral(".json"));
    GameRunner &runner = m_runner.emplace(&library, dataDir, AppLog::dir());
    if (const QString legendary = qEnvironmentVariable("LATTIS_LEGENDARY"); !legendary.isEmpty())
        runner.setLegendaryProgram(legendary);
    SteamWebApi::adoptLegacyCache(AppPaths::cacheDir(), AppPaths::dataDirKey(dataDir));
    library.store().setSteamWebCache(SteamWebApi::cachePath(AppPaths::cacheDir(), AppPaths::dataDirKey(dataDir)));
    library.setRarityFetcher([](qint64 appId, QObject *context, auto done) {
        MetadataHttp *http = MetadataClient::instance()->http();
        if (!http || http->usesFixtures())
            return;
        const SteamWebApi::Request request = SteamWebApi::achievementPercentagesRequest(appId);
        http->steamWeb(request.path, request.query, context, [done = std::move(done)](const MetadataReply &reply) {
            if (reply.ok())
                done(SteamWebApi::parseAchievementPercentages(reply.json));
        });
    });
    {
        SteamLibrarySync::Setup web;
        web.dataDir = dataDir;
        web.cacheDir = AppPaths::cacheDir();
        web.cacheKey = AppPaths::dataDirKey(dataDir);
        web.stateFile = AppPaths::stateDir() + QStringLiteral("/steam-library-") + AppPaths::dataDirKey(dataDir)
                        + QStringLiteral(".toml");
        web.steamId = [&library] { return library.store().snapshot().steam.install.activeSteamId64(); };
        web.held = [&library] { return library.setupPending(); };
        web.http = [] { return MetadataClient::instance()->http(); };
        web.changed = [&library] { library.store().refresh(); };
        web.fixturesDir = qEnvironmentVariable("LATTIS_STEAM_WEB_FIXTURES");
        // A fixture run never reaches the real keyring.
        if (!web.fixturesDir.isEmpty())
            web.secrets = std::make_shared<MemorySecretStore>();
        SteamLibrarySync::setup(web);

        SteamFriends::Setup friends;
        friends.dataDir = dataDir;
        friends.cacheDir = AppPaths::cacheDir();
        friends.cacheKey = AppPaths::dataDirKey(dataDir);
        friends.steamId = web.steamId;
        friends.held = web.held;
        friends.http = web.http;
        friends.fixturesDir = web.fixturesDir;
        SteamFriends::setup(friends);

        SteamMessages::Setup messages;
        messages.dataDir = dataDir;
        messages.cacheDir = AppPaths::cacheDir();
        messages.cacheKey = AppPaths::dataDirKey(dataDir);
        messages.steamId = web.steamId;
        messages.held = web.held;
        messages.http = web.http;
        messages.fixturesDir = web.fixturesDir;
        messages.active = [] { return QGuiApplication::applicationState() == Qt::ApplicationActive; };
        // Only an account that is signed in: the keyring is never asked here.
        messages.accessToken = [](QObject *context, std::function<void(const QString &)> done) {
            SteamLibrarySync *sync = SteamLibrarySync::instance();
            if (!sync->signedIn()) {
                done({});
                return;
            }
            if (!sync->authStarted() || sync->auth()->status() != SteamAuth::Status::SignedIn) {
                // A fixture run is signed in without a real session.
                done(QStringLiteral("fixture-token"));
                return;
            }
            sync->auth()->accessToken(context, [done = std::move(done)](const QString &token, const QString &) { done(token); });
        };
        messages.contact = [](const QString &steamId) {
            SteamMessages::Contact contact;
            if (const auto person = SteamFriends::instance()->person(steamId)) {
                contact.known = true;
                contact.name = person->name;
                contact.avatarPath = person->avatarPath;
                contact.presence = person->gameId > 0 ? QStringLiteral("playing")
                                 : person->online ? QStringLiteral("online") : QStringLiteral("offline");
            }
            return contact;
        };
        SteamMessages::setup(messages);
    }
    SteamStatus::setup({[&library] { return library.store().snapshot().steam.install; },
                        [&runner] { return runner.steamRunning(); },
                        [&runner](const QString &url) { return runner.openSteamUrl(url); }});
    FriendsActivity::setup([&runner](const QString &url) { return runner.openSteamUrl(url); });
    m_windowState.emplace(AppPaths::stateDir(), AppPaths::dataDirKey(dataDir));

    BulkLookup::setLibrary([&library] { return library.lookupGames(); },
                           [&library](const auto &games) { return library.saveGames(games); },
                           [&library](const auto &art) { return library.setArts(art); },
                           [&library] { return library.tagMappings(); });
    ScanLookup &scanLookup = m_scanLookup.emplace([&library] { return library.lookupGames(); },
                                                  [&library](const auto &games) { return library.saveGames(games); },
                                                  [&library](const auto &art) { return library.setArts(art); },
                                                  dataDir + QStringLiteral("/settings.toml"), nullptr, nullptr,
                                                  [&library] { return library.tagMappings(); });
    SteamArtFetch &steamArtFetch = m_steamArtFetch.emplace(
        [&library](const QStringList &ids) {
            const QSet<QString> wanted(ids.cbegin(), ids.cend());
            const LibraryContent &content = library.store().snapshot().content;
            QList<SteamArtFetch::Wanted> out;
            for (const LookupGame &g : library.lookupGames()) {
                const qint64 appId = GameId::steamAppId(g.id);
                if (appId <= 0 || g.platform != kSteamPlatform || !wanted.contains(g.id))
                    continue;
                const QStringList skip = content.games.value(g.id).skipSteamArt;
                QStringList kinds;
                for (const QString &kind : {QStringLiteral("cover"), QStringLiteral("hero"), QStringLiteral("logo")}) {
                    if (!g.art.contains(kind) && !skip.contains(kind))
                        kinds.append(kind);
                }
                out.append({g.id, appId, kinds});
            }
            return out;
        },
        [&library](const auto &art) { return library.setArts(art); });
    QObject::connect(&library.store(), &LibraryStore::gamesAdded, &steamArtFetch, &SteamArtFetch::add);
    QObject::connect(&library.store(), &LibraryStore::gamesAdded, &scanLookup, &ScanLookup::add);
    Notifications::setup({&general, &library,
                          [&library] {
                              return (library.steamWaiting().isEmpty() ? 0 : 1) + (library.heroicWaiting().isEmpty() ? 0 : 1)
                                     + (library.readOnly() ? 1 : 0);
                          },
                          AppPaths::stateDir(), crashedLog.isEmpty() ? QString() : AppLog::dir() + QLatin1Char('/') + crashedLog});
    Backups::setup({dataDir, AppPaths::stateDir(), AppPaths::dataDirKey(dataDir),
                    [&library, &dataDir] {
                        const LibraryStore &store = library.store();
                        const LibrarySnapshot &snapshot = store.snapshot();
                        BackupPlan::Sources s;
                        s.dataDir = store.dataDir();
                        s.home = store.installLocations().home;
                        s.library = {store.versionStatus().version, store.versionStatus().id};
                        s.platforms = snapshot.content.platforms;
                        s.games = library.allGames();
                        s.emulators = library.emulators();
                        s.installs = library.installs();
                        s.saveGames = SavesBackup::queriesFor(library);
                        s.savesEnv = SavesFinder::Env::system();
                        s.savesEnv.home = s.home;
                        s.manifestDir = SavesManifest::defaultDir();
                        s.saveBackupsFolder = SavesBackup::autoFolder(library, dataDir);
                        s.prefixOf = GamePrefix::lookup(snapshot.steam.libraries, s.home);
                        return s;
                    },
                    [&library, &runner] {
                        QStringList titles;
                        for (const QString &id : runner.running())
                            titles.append(runner.runningTitle(id));
                        return titles;
                    },
                    [&library](bool on) { library.store().hold(on); },
                    [&library, arguments] {
                        library.store().forgetCache();
                        library.store().markImported();
                        QString error;
                        if (Restart::start(arguments, &error))
                            qCInfo(lcStartup) << "restarting on the restored library";
                        else
                            qCCritical(lcStartup).noquote() << "can't start the app again after the import:" << error;
                        QCoreApplication::quit();
                    },
                    [&library, &dataDir] {
                        return std::function<SavesBackupIndex::Listing()>(
                            [folder = SavesBackup::autoFolder(library, dataDir), owners = SavesBackup::owners(library)] {
                                return SavesBackupIndex::read(folder, owners, &SavesBackup::archiveTitle);
                            });
                    },
                    [] { GameSaves::instance()->refreshAll(); },
                    [&library, &dataDir] { return SavesBackup::autoFolder(library, dataDir); }});
    DataMove::setup({dataDir, QDir::homePath(),
                     [&library, &runner]() -> DataMove::Busy {
                         DataMove::Busy busy;
                         for (const QString &id : runner.running())
                             busy.games.append(runner.runningTitle(id));
                         if (!busy.games.isEmpty())
                             return busy;
                         if (Installer::anyBusy())
                             busy.job = DataMove::Busy::Job::Install;
                         else if (SteamLibrarySync::instance()->state() == SteamLibrarySync::State::Syncing)
                             busy.job = DataMove::Busy::Job::SteamSync;
                         else if (library.movingPrefixes())
                             busy.job = DataMove::Busy::Job::PrefixMove;
                         return busy;
                     },
                     [&library](bool on) { library.store().hold(on); },
                     [&library, arguments] {
                         library.store().forgetCache();
                         QString error;
                         if (Restart::start(arguments, &error))
                             qCInfo(lcStartup) << "restarting on the moved data folder";
                         else
                             qCCritical(lcStartup).noquote() << "can't start the app again after the move:" << error;
                         QCoreApplication::quit();
                     },
                     !AppPaths::missingLibrary().isEmpty()});
    SavesBackup::Service &savesBackup = m_savesBackup.emplace(
        [&library, &dataDir](const QString &id) {
            return SavesBackup::inputFor(library, id, dataDir, QStringLiteral(LATTIS_VERSION));
        },
        [&library, &runner](const QString &id) {
            if (runner.running().contains(id))
                return true;
            const QStringList open = runner.runningManagers();
            for (const QVariant &manager : library.modManagersFor(id)) {
                if (open.contains(manager.toMap().value(QStringLiteral("id")).toString()))
                    return true;
            }
            return false;
        },
        [&runner] { return runner.minSessionSeconds(); });
    SavesSettings::setup({dataDir, SavesManifest::defaultDir()});
    library.setBackupFolder([&library, &dataDir] { return SavesBackup::autoFolder(library, dataDir); });
    library.setProtonDb([](const QList<qint64> &ids) { return ProtonDb::instance()->cachedTiers(ids); },
                        [](const QList<qint64> &ids) { return ProtonDb::instance()->unfresh(ids); });
    GameSaves::setup(
        {[&library, &dataDir](const QString &id) {
             return SavesBackup::inputFor(library, id, dataDir, QStringLiteral(LATTIS_VERSION), true);
         },
         [&library, &dataDir] {
             return SavesBackup::inputsForPlayed(library, dataDir, QStringLiteral(LATTIS_VERSION));
         },
         [&library](const QString &id, const QString &name) {
             return library.saveGame(id, {{QStringLiteral("saves_game"), name.isEmpty() ? QVariant() : QVariant(name)}});
         },
         {},
         [&library, &dataDir] { return SavesBackup::autoFolder(library, dataDir); },
         [&library] { return SavesBackup::owners(library); }});
    QObject::connect(&runner, &GameRunner::copyRequested, &runner,
                     [](const QString &text) { QGuiApplication::clipboard()->setText(text); });
    QObject::connect(&runner, &GameRunner::sessionStarted, &savesBackup, &SavesBackup::Service::started);
    QObject::connect(&runner, &GameRunner::sessionEnded, &savesBackup, &SavesBackup::Service::ended);
    QObject::connect(&savesBackup, &SavesBackup::Service::message, &runner, &GameRunner::message);
    QObject::connect(&savesBackup, &SavesBackup::Service::finished, GameSaves::instance(), &GameSaves::refreshLast);
    QObject::connect(&savesBackup, &SavesBackup::Service::finished, GameSaves::instance(), &GameSaves::refreshAll);
    runner.setFindSaves([](const QString &id, std::function<void(const QStringList &)> done) {
        GameSaves::instance()->findPaths(id, std::move(done));
    });
    runner.setUpdating([](const QString &id) { return Installer::gameUpdating(id); });
    Installer::setup({AppPaths::stateDir(), AppPaths::cacheDir(), [&library] { return library.emulators(); },
                      [&library] { return library.store().installLocations(); }, [&library] { library.scanNow(); },
                      [] { return programEnvironment(QProcessEnvironment::systemEnvironment().toStringList()); },
                      [](const QString &path, QString *error) { return Uninstall::systemTrash(path, error); },
                      [&library, &runner](const QString &emulatorName) {
                          const QString id = runner.runningIn(emulatorName);
                          const Game *game = id.isEmpty() ? nullptr : library.game(id);
                          return game ? game->title : id;
                      },
                      [&library] {
                          QList<Installer::GameTarget> targets;
                          const auto files = library.store().snapshot().programFiles;
                          for (auto it = files.cbegin(); it != files.cend(); ++it) {
                              const Game *game = library.game(it.key());
                              if (!game || !it->appImage || !it->updateSource.isSet() || it->updateSource.asset.isEmpty())
                                  continue;
                              targets.append({it.key(), game->title, it->exe, it->updateSource.source,
                                              it->updateSource.asset, it->updateSource.prereleases});
                          }
                          for (const Library::ModManagerUpdate &m : library.modManagerUpdates())
                              targets.append({ModManagers::kKeyPrefix + m.id, m.name, m.file, m.source, m.asset,
                                              m.prereleases, true});
                          return targets;
                      },
                      [&runner](const QString &gameId) {
                          const QStringList running = runner.running();
                          return running.contains(gameId) ? runner.runningTitle(gameId) : QString();
                      }});
    GitHubAuth::setup(AppPaths::stateDir());
    ReleaseFetcher::setAuth(&GitHubAuth::instance);
    {
        AppUpdate::Setup update;
        update.stateDir = AppPaths::stateDir();
        update.cacheDir = AppPaths::cacheDir();
#ifdef LATTIS_UPDATES
        update.enabled = true;
#endif
        update.appImage = qEnvironmentVariable("APPIMAGE");
        update.applicationsDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                                 + QStringLiteral("/applications");
        update.autoCheck = [&general] { return general.checkForUpdates(); };
        update.skippedVersion = [&general] { return general.skippedUpdate(); };
        update.setSkippedVersion = [&general](const QString &version) { general.setSkippedUpdate(version); };
        update.trash = [](const QString &path, QString *error) { return Uninstall::systemTrash(path, error); };
        update.runningGame = [&library, &runner] {
            const QStringList running = runner.running();
            if (running.isEmpty())
                return QString();
            return runner.runningTitle(running.first());
        };
        update.restart = [arguments](QString *error) {
            if (!Restart::start(arguments, error))
                return false;
            QCoreApplication::quit();
            return true;
        };
        AppUpdate::setup(update);
    }
    // A screenshot or UI test run on the user's own data folder would render into, and clean up,
    // their real icons folder.
    const bool scratchRun = !qEnvironmentVariableIsEmpty("LATTIS_SCREENSHOT") || !qEnvironmentVariableIsEmpty("LATTIS_UI_SCRIPT");
    if (!scratchRun || !qEnvironmentVariableIsEmpty("XDG_DATA_HOME")) {
        AppIconUpdater::Setup setup;
        setup.choice = [&general] { return general.appIcon(); };
        setup.menuEntry = [&general] { return general.appMenuEntry(); };
        setup.activeColors = [&theme] { return theme.activeColors(); };
        setup.availableColors = [&theme] { return theme.availableColors(); };
        setup.dogColors = [&theme](const QString &name) { return theme.dogColors(name); };
        setup.applied = [&general](const QString &icon, const QString &managedBy) {
            general.setAppIconApplied(icon, managedBy);
        };
        setup.dataHome = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
        setup.dataDirs = QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation);
        setup.dataDirs.removeAll(setup.dataHome);
        setup.entries = qEnvironmentVariableIsEmpty("LATTIS_INSTALL_FIXTURES");
        setup.managedBy = &AppUpdates::managedBy;
        m_appIcon = std::make_unique<AppIconUpdater>(setup);
        AppIconUpdater *updater = m_appIcon.get();
        QObject::connect(&general, &General::appIconChanged, updater, [updater] { updater->request(); });
        QObject::connect(&general, &General::settingsChanged, updater,
                         [updater, &general, menuEntry = general.appMenuEntry()]() mutable {
                             if (std::exchange(menuEntry, general.appMenuEntry()) != menuEntry)
                                 updater->request();
                         });
        // Dragging through themes in the picker switches the theme many times; only where it
        // settles gets an icon.
        const auto settled = [updater] { updater->request(AppIconUpdater::kSettleMs); };
        QObject::connect(&theme, &Theme::activeColorsChanged, updater, settled);
        QObject::connect(&theme, &Theme::availableChanged, updater, settled);
        QObject::connect(&theme, &Theme::valueChanged, updater, [settled](const QString &section, const QString &key) {
            if (section == QLatin1String("rail") && key.startsWith(QLatin1String("dog_")))
                settled();
        });
    }
    const auto syncMenuEntry = [updater = m_appIcon.get()] {
        if (updater)
            updater->request();
    };
    {
        AppLocation::Setup location;
        location.appImage = qEnvironmentVariable("APPIMAGE");
        location.home = QDir::homePath();
        location.applicationsDir = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
                                   + QStringLiteral("/applications");
        location.moved = [&general, syncMenuEntry](const QString &newPath) {
            qputenv("APPIMAGE", newPath.toUtf8());
            AppUpdate::instance()->setAppImage(newPath);
            general.refreshAutostart();
            syncMenuEntry();
        };
        AppLocation::setup(location);
    }
    FfmpegTool::setup({AppPaths::toolsDir(),
                       [] { return programEnvironment(QProcessEnvironment::systemEnvironment().toStringList()); }});
}

// The schedule's timer starts here, at the first frame: its first check is 2 minutes later, so nothing of it is on the
// startup path but reading the settings.
void Services::startScheduledBackups()
{
    Library &library = *m_library;
    GameRunner &runner = *m_runner;
    ScheduledBackups::Setup setup;
    setup.stateDir = AppPaths::stateDir();
    setup.dataDirKey = AppPaths::dataDirKey(m_dataDir);
    setup.dataDir = m_dataDir;
    setup.home = QDir::homePath();
    setup.settings = [dir = m_dataDir] { return ScheduledBackups::settingsIn(dir); };
    setup.autoFolder = [&library, dir = m_dataDir] { return SavesBackup::autoFolder(library, dir); };
    setup.runningGames = [&runner] { return runner.running(); };
    setup.onboarding = [&library] { return library.setupPending(); };
    setup.host = [] { return ScheduledBackups::backupsHost(Backups::instance()); };
    // A screenshot run cannot wait two minutes for the first check.
    if (const int first = qEnvironmentVariableIntValue("LATTIS_SCHEDULED_BACKUP_MS"); first > 0)
        setup.firstCheckMs = first;
    ScheduledBackups &scheduled = m_scheduled.emplace(setup);
    QObject::connect(&runner, &GameRunner::runningChanged, &scheduled, &ScheduledBackups::gamesChanged);
    // The notifications are made after the first frame; the failures are handed to them when they change.
    QTimer::singleShot(0, &scheduled, [&scheduled] {
        Notifications *notifications = Notifications::instance();
        const auto publish = [&scheduled, notifications] { notifications->setBackupFailures(scheduled.failures()); };
        QObject::connect(&scheduled, &ScheduledBackups::failuresChanged, notifications, publish);
        QObject::connect(notifications, &Notifications::backupRetryRequested, &scheduled, &ScheduledBackups::retry);
        publish();
    });
    scheduled.start();
}

void Services::startAfterFirstFrame()
{
    Library &library = *m_library;
    GameRunner &runner = *m_runner;
    General &general = *m_general;
    AppIconUpdater *updater = m_appIcon.get();

    // After the first frame, so the first frame is no later for it.
    m_watchdog = std::make_unique<Watchdog::Handle>();
    QTimer::singleShot(0, &library, &Library::startRefresh);
    QTimer::singleShot(0, &runner, &GameRunner::start);
    QTimer::singleShot(0, &general, &General::refreshAutostart);
    if (updater)
        QTimer::singleShot(0, updater, &AppIconUpdater::begin);
    // Not before the first frame, and its own 10 s after it.
    QTimer::singleShot(0, [] { AppUpdate::instance()->startDailyCheck(); });
    QTimer::singleShot(0, [&general] {
        Installer::instance()->startDailyCheck([&general] { return general.checkForUpdates(); });
    });
    QTimer::singleShot(0, [&library] { SavesSettings::startDailyCheck([&library] { return SavesBackup::anyOn(library); }); });
    QTimer::singleShot(0, [] { SteamLibrarySync::instance()->startDaily(); });
    startScheduledBackups();
    QTimer::singleShot(0, [&runner] {
        QObject::connect(Notifications::instance(), &Notifications::crashReportRequested, &runner,
                         &GameRunner::makeReport);
    });
    QTimer::singleShot(0, [] { SteamFriends::instance()->startDaily(); });
    QTimer::singleShot(0, [] {
        SteamMessages *messages = SteamMessages::instance();
        Notifications *notifications = Notifications::instance();
        const auto row = [](const SteamMessages::Message &m) {
            return QVariantMap{{QStringLiteral("steamId"), m.steamId},
                               {QStringLiteral("name"), m.name},
                               {QStringLiteral("avatar"), m.avatar.isEmpty() ? QString() : QUrl::fromLocalFile(m.avatar).toString()},
                               {QStringLiteral("presence"), m.presence},
                               {QStringLiteral("text"), m.text},
                               {QStringLiteral("count"), m.count},
                               {QStringLiteral("at"), m.at.toMSecsSinceEpoch()}};
        };
        const auto publish = [messages, notifications, row] {
            QVariantList rows;
            for (const SteamMessages::Message &m : messages->messages())
                rows.append(row(m));
            notifications->setMessages(rows);
        };
        QObject::connect(messages, &SteamMessages::changed, notifications, publish);
        // A name or a picture that arrives after the message does.
        QObject::connect(SteamFriends::instance(), &SteamFriends::changed, notifications, publish);
        QObject::connect(notifications, &Notifications::messageDismissed, messages, &SteamMessages::dismiss);
        QObject::connect(notifications, &Notifications::messagesPollRequested, messages, &SteamMessages::pollNow);
        QObject::connect(qGuiApp, &QGuiApplication::applicationStateChanged, messages, [messages] { messages->activeChanged(); });
        publish();
        messages->start();
    });
}
