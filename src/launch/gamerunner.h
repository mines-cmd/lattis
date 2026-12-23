#pragma once

#include "epicinstall.h"
#include "heroiclocate.h"
#include "heroicprefix.h"
#include "legendaryjobs.h"
#include "launchsettings.h"
#include "prefixrun.h"
#include "steamlocate.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <QLoggingCategory>
#include <QObject>
#include <QStringList>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <functional>
#include <optional>

class DetachedProcess;
struct LaunchCommand;
class Library;
struct Game;
struct ModManager;
class QJSEngine;
class QQmlEngine;

// See docs/code/launch.md.

Q_DECLARE_LOGGING_CATEGORY(lcLaunch)

class GameRunner : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QStringList running READ running NOTIFY runningChanged)
    // The project's new-issue page, where a report is attached.
    Q_PROPERTY(QString issueUrl READ issueUrl CONSTANT)
    Q_PROPERTY(QStringList runningManagers READ runningManagers NOTIFY runningChanged)
    // Running games that are still getting ready: umu-launcher is downloading Proton and its runtime (first run).
    Q_PROPERTY(QStringList installing READ installing NOTIFY runningChanged)
    Q_PROPERTY(QStringList starting READ starting NOTIFY startingChanged)
    Q_PROPERTY(QVariantMap waiting READ waiting NOTIFY runningChanged)
    Q_PROPERTY(bool minimizeWhileRunning READ minimizeWhileRunning NOTIFY settingsChanged)
    Q_PROPERTY(int minSessionSeconds READ minSessionSeconds NOTIFY settingsChanged)
    Q_PROPERTY(QStringList problems READ problems NOTIFY settingsChanged)
    Q_PROPERTY(bool closingSteam READ closingSteam NOTIFY closingSteamChanged)
    Q_PROPERTY(bool closingHeroic READ closingHeroic NOTIFY closingHeroicChanged)
    Q_PROPERTY(LegendaryJobs *legendary READ legendary CONSTANT)

public:
    GameRunner(Library *library, const QString &dataDir, const QString &logDir, QObject *parent = nullptr);
    ~GameRunner() override;

    static GameRunner *create(QQmlEngine *, QJSEngine *);

    // Call it after the first frame.
    void start();

    Q_INVOKABLE QString launch(const QString &gameId);
    Q_INVOKABLE QString restartSteamAndLaunch(const QString &gameId);
    Q_INVOKABLE QString openEmulator(const QString &gameId);
    Q_INVOKABLE QString openFolder(const QString &gameId);
    Q_INVOKABLE QString saveFolder(const QString &gameId) const;
    Q_INVOKABLE QString openSaveFolder(const QString &gameId);
    Q_INVOKABLE QString shownPath(const QString &path) const;
    Q_INVOKABLE bool openUrl(const QUrl &url) const;
    Q_INVOKABLE QString openDataFolder();
    Q_INVOKABLE void copyText(const QString &text) { emit copyRequested(text); }
    Q_INVOKABLE QString openPath(const QString &path);
    // Masks the secrets in the game output files, off the main thread; `logsScrubbed` carries the number returned.
    Q_INVOKABLE int scrubLogs();
    // Writes the report zip off the main thread (CrashReport::make) for `log`, or this run's log when empty;
    // `reportMade` says how it went, with `log` as given.
    static QString issueUrl() { return QStringLiteral("https://github.com/mines-cmd/lattis/issues/new"); }
    Q_INVOKABLE void makeReport(const QString &log);
    // Opens the file manager with the file selected, or its folder alone when the file manager can't.
    Q_INVOKABLE void revealPath(const QString &path);
    Q_INVOKABLE bool folderExists(const QString &path) const;
    Q_INVOKABLE QString openFile(const QString &path);
    QString problemFile(const QString &message) const;
    Q_INVOKABLE QString uninstall(const QString &gameId);
    // Steam: opens what updates it. Epic: queues `legendary update` (a problem comes as `message`).
    Q_INVOKABLE QString update(const QString &gameId);
    // The titles of the Epic games whose Legendary job runs or waits, for the quit question.
    Q_INVOKABLE QStringList epicJobTitles() const;
    // The Epic and Flatpak games being uninstalled: quitting would leave their files half deleted.
    Q_INVOKABLE QStringList uninstallTitles() const;
    Q_INVOKABLE QString openSteamProperties(const QString &gameId);
    Q_INVOKABLE QString forceClose(const QString &gameId);
    Q_INVOKABLE QVariantMap uninstallProton(const QString &gameId, bool files, bool prefix, bool shortcut,
                                           const QString &action, bool permanent, const QString &shownPrefix = {});
    // An emulated ROM game's ROM file to the trash (Library::uninstallRomGame), refused while it runs.
    Q_INVOKABLE QVariantMap uninstallRom(const QString &gameId, bool permanent, bool alsoRemove);
    // Runs `flatpak uninstall --user`, then does `action` ("keep", "hide", "remove"): the refusal, or empty
    // and flatpakUninstalled later.
    Q_INVOKABLE QString uninstallFlatpak(const QString &gameId, const QString &action);
    Q_INVOKABLE QVariantMap removeModManager(const QString &id, bool files, bool prefix, bool shortcut,
                                             bool permanent);
    Q_INVOKABLE QString launchModManager(const QString &id);
    Q_INVOKABLE QString forceCloseModManager(const QString &id);
    Q_INVOKABLE QString missingPrefixGame(const QString &managerId) const;
    // The "Run <game> once first" message for that case, or empty.
    Q_INVOKABLE QString missingPrefixMessage(const QString &managerId) const;
    QStringList runningManagers() const;
    // Whether the game's menu and page offer Run a program in the prefix.
    Q_INVOKABLE bool offersPrefixRun(const QString &gameId) const;
    // Asked before the file dialog: {folder} to start it in, or the refusal {title, error, launch (the game
    // whose first run makes the prefix)}. {program}: LATTIS_PREFIX_PROGRAM's, which stands for the dialog.
    Q_INVOKABLE QVariantMap prefixRunPlan(const QString &gameId) const;
    // {id (the session's key), program} once it runs, else the refusal; programEnded follows.
    Q_INVOKABLE QVariantMap runInPrefix(const QString &gameId, const QString &program);
    // Runs the game's installer (its `installer`, with install_state) through umu-launcher in the game's prefix:
    // {id (the session's key)} once it runs, else the refusal {title, error}; installerEnded follows. The prefix
    // and the install folder are listed first, for installCandidates. `showWindows` off runs Inno Setup and NSIS silently.
    Q_INVOKABLE QVariantMap runInstaller(const QString &gameId, bool showWindows = true);
    // Stops the game's installer if it runs (its whole tree); installerEnded's outcome is then "stopped".
    Q_INVOKABLE QString stopInstaller(const QString &gameId);
    // What the picker offers after an install, best first: {exe, startDir, arguments, shortcut, score, size}.
    // After a restart there is no list from before the install, so only the programs a shortcut points at.
    Q_INVOKABLE QVariantList installCandidates(const QString &gameId) const;
    // How the game's last installer run in this launcher ended: {outcome, text, exitCode, candidates}; empty if none.
    Q_INVOKABLE QVariantMap installResult(const QString &gameId) const;
    // The games whose installer runs now.
    QStringList installing() const;
    // The programs running in the game's prefix, as {id, name}.
    Q_INVOKABLE QVariantList programsIn(const QString &gameId) const;
    // What a running id is called: a game's title, or a manager's or program's name.
    Q_INVOKABLE QString runningTitle(const QString &id) const;
    Q_INVOKABLE QString missingEmulator(const QString &gameId) const;
    Q_INVOKABLE QString closeSteamAndApply();
    // Why the game's prefix can't change now: it, or a mod manager in its prefix, is running.
    Q_INVOKABLE QString prefixBusy(const QString &gameId) const;
    // The launch error of a game whose prefix folder isn't available; empty otherwise.
    Q_INVOKABLE QString prefixUnavailable(const QString &gameId) const;
    // What a game Steam runs now is called; empty when it runs none. Steam isn't closed over one.
    Q_INVOKABLE QString steamGameRunning() const;
    // Closes Steam for a prefix move: steamClosedForMove() says it's gone, and it stays closed until
    // startSteamAgain(), which writes what waits and starts it. A cancel before that starts it as soon
    // as it has closed.
    Q_INVOKABLE QString closeSteamForMove();
    Q_INVOKABLE void cancelCloseSteamForMove();
    Q_INVOKABLE void startSteamAgain();
    // Heroic has no quit command, so it gets SIGTERM; refused while an Epic game runs, which it could take down.
    // Library applies the waiting edits once it's gone.
    Q_INVOKABLE QString closeHeroicAndApply();
    bool closingHeroic() const { return m_heroicCloseTimer.isActive(); }
    Q_INVOKABLE QString openHeroic();
    Q_INVOKABLE bool legendaryFound() const;
    // Heroic's Legendary deletes the files for good; the prefix goes to the trash. The answer comes as
    // epicUninstalled; a result with `trashless` asks to run it again with files off and permanent on.
    Q_INVOKABLE QString uninstallEpic(const QString &gameId, bool files, bool prefix, bool permanent);
    // The Install dialog's start: {appName, folder, sizeState ("known", "checking" or "unknown"), downloadSize,
    // diskSize, platform}. "checking" asks Legendary; the answer comes as epicInstallInfo.
    Q_INVOKABLE QVariantMap epicInstallPlan(const QString &gameId);
    // Bytes free where `folder` is (or would be made); -1 when unknown.
    Q_INVOKABLE double freeSpace(const QString &folder) const;
    Q_INVOKABLE QString sizeText(double bytes) const;
    // Queues `legendary install` into the folder and remembers it for the next install; the error, or empty.
    // `wine` is one of epicInstallWine's `wines[].wine`; `ownPrefix` gives the game a Wine prefix of its own
    // (`prefix`, else epicInstallWine's `prefix`) instead of Heroic's shared one. Both only matter for a Windows build.
    Q_INVOKABLE QString installEpic(const QString &gameId, const QString &folder, const QVariantMap &wine = {},
                                    bool ownPrefix = false, const QString &prefix = {});
    // The Install dialog's Wine settings: {wines (label, wine), wine (the default one), prefix (the game's own
    // would-be prefix folder)}; empty when Heroic isn't found.
    Q_INVOKABLE QVariantMap epicInstallWine(const QString &gameId) const;
    // Queues `legendary repair` (checks every file, downloads the broken ones); the error, or empty. The result
    // comes as `message`. epicJob is the game's job (appName, kind, percent, state, error), empty when it has none.
    Q_INVOKABLE QString verifyEpic(const QString &gameId);
    Q_INVOKABLE QVariantMap epicJob(const QString &gameId) const;
    // Replaces the Legendary found in Heroic's install; an empty one means none is found.
    void setLegendaryProgram(const QString &program) { m_legendary = program; }
    LegendaryJobs *legendary() { return &m_legendaryJobs; }
    bool closingSteam() const { return m_steamClosing != nullptr; }
    Q_INVOKABLE bool steamRunning() const;
    // Hands a steam:// URL to Steam, bare; the error, or empty.
    QString openSteamUrl(const QString &url) { return runSteam({url}); }

    Q_INVOKABLE QString setLaunchValue(const QString &key, const QString &value);

    QStringList starting() const;
    // The games started but not playing yet, by id: what has to close first.
    QVariantMap waiting() const;
    QStringList running() const { return m_sessions.keys() + m_steamSessions.keys() + m_heroicSessions.keys(); }
    QString runningIn(const QString &emulatorName) const
    {
        for (auto it = m_sessions.cbegin(); it != m_sessions.cend(); ++it) {
            if (it->emulatorName == emulatorName)
                return it.key();
        }
        return {};
    }
    bool minimizeWhileRunning() const
    {
        return m_settings.whileRunning == LaunchSettings::WhileRunning::Minimize;
    }
    int minSessionSeconds() const { return m_settings.minSessionSeconds; }
    QStringList problems() const { return m_problems; }
    const LaunchSettings &settings() const { return m_settings; }

    static QStringList steamCommand(SteamInstall::Kind kind);
    void setSteamProgram(const QStringList &program) { m_steamProgram = program; }
    // `umu-run` for a manager in an Epic game's prefix; found on the PATH unless a test sets it (empty: none).
    void setUmuProgram(const QString &program) { m_umuProgram = program; }
    void setHeroicProgram(const HeroicProgram &program) { m_heroicProgram = program; }
    // Finds a game's saves (absolute paths) off the main thread and calls back on it.
    using FindSaves = std::function<void(const QString &gameId, std::function<void(const QStringList &paths)> done)>;
    void setFindSaves(FindSaves find) { m_findSaves = std::move(find); }

    // Whether a game's file is being replaced by an update, so it must not start.
    void setUpdating(std::function<bool(const QString &gameId)> updating) { m_updating = std::move(updating); }

    static int sessionMinutes(qint64 elapsedMs);
    static constexpr int kQuickExitSeconds = 10;
    static constexpr int kSteamStartSeconds = 90;
    // How long umu-launcher gets to print its first download line before the game counts as running.
    static constexpr int kUmuProgressSeconds = 20;
    static constexpr int kSteamGoneSeconds = 5;
    static constexpr int kSteamCloseSeconds = 30;
    static constexpr int kHeroicCloseSeconds = 15;
    void setSteamCloseTimeout(int ms) { m_steamCloseTimer.setInterval(ms); }
    void setSteamGoneTimeout(int ms) { m_steamGoneMs = ms; }
    void setUmuGoneTimeout(int ms) { m_umuGoneMs = ms; }
    void setHeroicCloseTimeout(int ms) { m_heroicCloseMs = ms; }
    // Where Steam's and Heroic's games and Heroic itself are looked for (`/proc`).
    void setProcDir(const QString &dir) { m_procDir = dir; }
    void setSessionPollInterval(int ms) { m_sessionPollMs = ms; }

signals:
    void reportMade(const QString &log, const QString &path, const QString &error);
    void epicUninstalled(const QString &gameId, const QVariantMap &result);
    void flatpakUninstalled(const QString &gameId, const QString &error);
    void epicInstallInfo(const QString &appName, const QVariantMap &plan);
    void runningChanged();
    void startingChanged();
    void closingSteamChanged();
    void steamClosedForMove();
    void closingHeroicChanged();
    void settingsChanged();
    void sessionStarted(const QString &gameId);
    void sessionEnded(const QString &gameId);
    // A program run in a prefix closed. `text` is what its toast turns into (empty: it was force closed, nothing
    // to say), `details` an error's, `kind` the toast's, `action` as in message().
    // A game's installer exited or was stopped; `result` is installResult()'s.
    void installerEnded(const QString &gameId, const QVariantMap &result);
    void programEnded(const QString &key, const QString &text, const QString &details, const QString &kind,
                      const QVariantMap &action);
    // `title` names what failed where `text` is an error; empty otherwise. `action` is what the toast
    // offers next: `kind` ("openPath", "openLog": `path`; "play": `gameId`; "editGame": `gameId`, `tab`; "openHeroic";
    // "settings": `category`, `item`), which QML turns into a call; none: empty.
    void message(const QString &text, const QString &title, const QVariantMap &action = {});
    void copyRequested(const QString &text);
    void emulatorExited(const QString &gameId);
    void logsScrubbed(int ticket);

private:
    struct Session
    {
        QString emulatorName;
        QString logPath;
        QElapsedTimer timer;
        DetachedProcess *process = nullptr;
        bool forceClosed = false;
        // umu-launcher: `starting` from its first download line until "Running '", which is when play time starts.
        bool umu = false;
        bool starting = false;
        bool progressSeen = false;
        // The prefix a umu game, a program or a mod manager runs in with umu. `programIn` is the game whose prefix
        // a program or a manager was started in; empty for a game, and for a manager in its own.
        QString prefixFolder;
        QString programIn;
        // A umu game with a program or a manager in its prefix. umu-run then lasts until that closes too, so the game's own
        // processes say when it ends. `held`: it starts only once the program closes, so nothing counts yet.
        bool joined = false;
        bool held = false;
        bool gameSeen = false;
        QElapsedTimer gone;
    };

    QString chooseEmulator(const QString &gameId, QString *emulatorId) const;
    // The folder of the first own save location that exists.
    QString ownSaveFolder(const QString &gameId) const;
    // The ROM's or emulator's folder, or the prefix's user folder; Linux games have none.
    QString guessedSaveFolder(const QString &gameId) const;
    QString launchProgram(const Game &game);
    QString launchFlatpak(const Game &game);
    // A Proton game run with umu-launcher, without Steam.
    QString launchUmu(const Game &game);
    // The prefix folder a umu run of the game uses, written to prefix_dir when it is a new one and made ready.
    // Returns the error, else empty.
    QString umuPrefix(const Game &game, const GameFile &file, QString *folder);
    struct InstallRun
    {
        QString prefixFolder;
        QString installFolder;
        QString title;
        bool listed = false; // `before` was taken in this run of the launcher
        bool showWindows = true;
        QSet<QString> before;
        QVariantMap result;
    };
    void onInstallerFinished(const QString &gameId, int exitCode, bool crashed);
    void pollUmuStart();
    // Reports a launch that couldn't start as a toast with the details behind Show; the launch itself returns empty.
    void umuFailed(const QString &gameTitle, const QString &why, const QString &details);
    QString launchProtonManager(const ModManager &manager, const QString &key, const QString &exe,
                                const QString &startDir);
    // A manager in an Epic game's prefix: run directly, the way Heroic runs the game.
    QString launchEpicManager(const ModManager &manager, const QString &key, const QString &exe,
                              const QString &startDir, const HeroicPrefix &prefix, const QString &gameId);
    // `gameId`: the game whose prefix it shares; empty for its own.
    QString launchUmuManager(const ModManager &manager, const QString &key, const QString &exe,
                             const QString &startDir, const QString &umuRun, const QString &gameId);
    enum class InPrefix { Game, ModManager, Program };
    // The name of what runs in a game's prefix (empty: nothing), and what it is.
    std::pair<QString, InPrefix> prefixRunner(const QString &gameId) const;
    // The name of a manager of the game that is running, or empty.
    QString runningManagerFor(const QString &gameId) const;
    // The file name of a program, or the name of a mod manager umu runs, running in the game's prefix, or in `folder`; empty when there's none.
    QString runningProgramFor(const QString &gameId, const QString &folder) const;
    // The manager or program that keeps a game from being uninstalled, or empty.
    QString runningInside(const QString &gameId) const;
    void dropEndedWaits();
    // "<game> starts once <program> closes", when a program runs in the prefix it is being started in.
    void noteWaitingForProgram(const QString &gameId, const QString &folder);
    // Games waiting for their prefix to be free, by id, with that prefix folder.
    QHash<QString, QString> m_waiting;
    PrefixRun::Target prefixTarget(const Game &game) const;
    // Marks the umu games running in that prefix as no longer alone in it.
    void joinPrefix(const QString &gameId, const QString &folder);
    void onProgramFinished(const QString &key, int exitCode, bool crashed);
    void endUmuGame(const QString &gameId);
    void recordSession(const QString &gameId, qint64 elapsedMs);
    // Starts it with its output in <logs>/launch/<file>, which is scrubbed when it exits.
    QString startLogged(DetachedProcess *process, const LaunchCommand &command, const QString &workingDir,
                        const QString &logPath);
    QString launchLogDir() const { return m_logDir + QStringLiteral("/launch"); }
    QString startSession(const QString &gameId, const QString &name, const LaunchCommand &command,
                         const QString &workingDir, bool followSession);
    void onFinished(const QString &gameId, DetachedProcess *process, int exitCode, bool crashed);
    QString runSteam(const QStringList &args, bool raiseWindow = false);
    void pollSteamGames();
    void endSteamSession(const QString &gameId);

    struct SteamRef
    {
        quint64 runId = 0;
        quint64 reaperId = 0;
        bool shortcut = false;

        explicit operator bool() const { return runId != 0; }
    };
    static SteamRef steamRefOf(const Game &game);

    struct SteamSession
    {
        SteamRef steam;
        QElapsedTimer since;
        SteamExitWatch *watch = nullptr;
        bool seen = false;
        // Since the watched process exited. Steam can run a step of its own under the same
        // AppId first (a Proton game's install script), so the game is looked for a little longer.
        QElapsedTimer gone;
    };
    void onSteamProcessExited(const QString &gameId);
    QString startSteamGame(const QString &gameId, const SteamRef &steam);
    void addSteamSession(const QString &gameId, const SteamRef &steam);
    QString closeSteamThen(const QString &gameId);
    void onSteamClosed(bool closed);

    struct HeroicSession
    {
        QString appName;
        QString root;
        // Heroic's lastPlayed at the launch: it changes when the game closes, however short the session.
        qint64 lastPlayed = 0;
        QElapsedTimer since;
        // Null once it exits, which says nothing while Heroic was already running: it only passed the URL on.
        DetachedProcess *process = nullptr;
        bool forceClosed = false;
    };
    HeroicProgram heroicProgram() const;
    QString runHeroic(const QStringList &args);
    QString launchHeroicGame(const Game &game);
    void onHeroicProcessExited(const QString &gameId, DetachedProcess *process, int exitCode, bool crashed);
    void pollHeroicGames();
    void endHeroicSession(const QString &gameId);
    void loadSettings();
    QString finishSave(const QString &error);
    QString settingsFile() const { return m_dataDir + QStringLiteral("/settings.toml"); }

    static inline GameRunner *s_instance = nullptr;

    Library *m_library;
    QString m_dataDir;
    QString m_logDir;
    // One thread, so a scrub asked for later ends later.
    QThreadPool m_logPool;
    std::atomic<bool> m_stopScrubbing = false;
    int m_scrubTicket = 0;
    LaunchSettings m_settings;
    QStringList m_problems;
    QHash<QString, Session> m_sessions;
    QStringList m_steamProgram;
    std::optional<QString> m_umuProgram;
    QHash<QString, SteamSession> m_steamSessions;
    QTimer m_steamPoll;
    SteamExitWatch *m_steamClosing = nullptr;
    QTimer m_steamCloseTimer;
    QString m_launchAfterClose;
    bool m_holdSteam = false; // the close under way is for a move
    bool m_steamHeld = false; // closed for one, and not started again yet
    HeroicProgram m_heroicProgram;
    std::optional<QString> m_legendary;
    struct EpicUninstall
    {
        QString appName;
        bool prefix = false;
        bool permanent = false;
        QString installDir;
    };
    QString legendaryProgram() const;
    void onLegendaryFinished(const LegendaryJobs::Result &result);
    void finishEpicUninstall(const QString &gameId, const EpicUninstall &uninstall);
    QString epicTitle(const QString &appName) const;
    QString epicGameId(const QString &appName) const;
    QString updateEpic(const Game &game);
    QVariantMap installPlan(const QString &appName, const EpicInstallInfo *info, const QString &sizeState) const;
    QString installFolder() const;
    void onInfoReady(const QString &appName, const QByteArray &json, const QString &error);
    QHash<QString, EpicInstallInfo> m_epicInfo; // by app name, for this run
    QHash<QString, EpicUninstall> m_epicUninstalling; // by game id
    QHash<QString, QString> m_flatpakUninstalling;    // game id to title
    LegendaryJobs m_legendaryJobs;
    FindSaves m_findSaves;
    std::function<bool(const QString &)> m_updating;
    QHash<QString, HeroicSession> m_heroicSessions;
    QTimer m_heroicPoll;
    QTimer m_umuPoll;
    QTimer m_heroicCloseTimer;
    QElapsedTimer m_heroicCloseSince;
    QFileSystemWatcher m_watcher;
    QTimer m_reloadTimer;
    int m_sessionPollMs = 2000;
    int m_steamGoneMs = kSteamGoneSeconds * 1000;
    int m_umuGoneMs = kSteamGoneSeconds * 1000;
    int m_programCount = 0;
    QHash<QString, InstallRun> m_installs; // by game id
    int m_heroicCloseMs = kHeroicCloseSeconds * 1000;
    QString m_procDir = QStringLiteral("/proc");
};
