#pragma once

#include "emulatorinstaller.h"
#include "gameupdater.h"
#include "installerrows.h"

#include <QObject>
#include <QTimer>
#include <QtQmlIntegration>

#include <functional>

class QJSEngine;
class QQmlEngine;

// See docs/code/install.md.
class Installer : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QVariantMap emulators READ emulators NOTIFY emulatorsChanged)
    // {id, kind, gameId, name, version, from, notes, size, state} of each emulator Lattis installed, and each AppImage
    // game with a release source, that has a newer release. kind is "emulator" or "game"; a game's id is its job key
    // ("game:<gameId>"), which update(), cancel() and retry() take.
    Q_PROPERTY(QVariantList updates READ updates NOTIFY emulatorsChanged)
    Q_PROPERTY(QVariantList skippedUpdates READ skippedUpdates NOTIFY emulatorsChanged)
    // gameId to {state, progress, error, version, updateVersion, upToDate, matched, match, notes, size, source} of each game with
    // a release source that has a job, a known update or was checked.
    Q_PROPERTY(QVariantMap games READ games NOTIFY emulatorsChanged)

public:
    using GameTarget = InstallGameTarget;
    using Setup = InstallSetup;

    // Called once at startup; nothing is made until QML uses it.
    static void setup(const Setup &setup) { s_setup = setup; }
    static Installer *instance();
    // True while the game's AppImage is being replaced; false without making the Installer.
    static bool gameUpdating(const QString &gameId);
    // True while any install, update, uninstall or check is running; false without making the Installer.
    static bool anyBusy();
    static Installer *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit Installer(const Setup &setup, QObject *parent = nullptr);
    ~Installer() override;

    QVariantMap emulators() const { return m_emulators; }
    QVariantList updates() const { return m_updateList; }
    QVariantList skippedUpdates() const { return m_skippedList; }
    QVariantMap games() const { return m_gameRows; }
    static QString gameKey(const QString &gameId) { return InstallJobs::gameKey(gameId); }

    // Checks for updates after delayMs, then once a day, while autoCheck says so.
    void startDailyCheck(std::function<bool()> autoCheck, int delayMs = 10000);

    Q_INVOKABLE void install(const QString &id, const QString &route = QStringLiteral("appimage"));
    // An emulator, or a game by its job key.
    Q_INVOKABLE void update(const QString &id);
    Q_INVOKABLE void uninstall(const QString &id);
    // Hides this update version (an emulator's id, or a game's job key) from the badge and toast until a different
    // release comes or it is installed; unskipUpdate() takes it back.
    Q_INVOKABLE void skipUpdate(const QString &id);
    Q_INVOKABLE void unskipUpdate(const QString &id);
    // An emulator Lattis installed as an AppImage: whether its update check takes pre-releases, and rolling ("nightly")
    // ones too. A change drops the found update and checks again at once.
    Q_INVOKABLE void setChannel(const QString &id, bool prereleases, bool nightlies);
    // One emulator's (or a game's, by its job key), or (no id) every AppImage Lattis installed and every game with a
    // release source, quietly.
    Q_INVOKABLE void checkUpdates(const QString &id = {});
    // Like checkUpdates() for every emulator and game, but updatesChecked() tells the end. Returns how many it is
    // looking at.
    Q_INVOKABLE int checkUpdatesAsked();
    Q_INVOKABLE void updateGame(const QString &gameId) { update(gameKey(gameId)); }
    Q_INVOKABLE void checkGame(const QString &gameId) { checkUpdates(gameKey(gameId)); }
    // Properties' Updates card: what is typed in it, before Save, stands in for the game's saved source until
    // forgetGameSource() (the editor closing). checkGameWith() also checks it; setGameSource() only sets it, so
    // updateGame() can follow a Save.
    Q_INVOKABLE void setGameSource(const QString &gameId, const QString &file, const QString &title,
                                   const QString &source, const QString &asset, bool prereleases,
                                   bool manager = false);
    Q_INVOKABLE void checkGameWith(const QString &gameId, const QString &file, const QString &title,
                                   const QString &source, const QString &asset, bool prereleases,
                                   bool manager = false);
    Q_INVOKABLE void forgetGameSource(const QString &gameId);
    // "github:owner/repo" or "gitlab:host/group/project" for a pasted repository URL, else empty.
    Q_INVOKABLE static QString sourceFromText(const QString &text);
    // Runs a failed job again.
    Q_INVOKABLE void retry(const QString &id);
    // The user's choice on a job whose release lists no checksum (row field `unchecked`): downloads it unverified, this
    // once.
    Q_INVOKABLE void installAnyway(const QString &id);
    Q_INVOKABLE void cancel(const QString &id);
    Q_INVOKABLE void refresh();
    // Asks the main window to open the Updates dialog on one game (its chip, info row and menu entry), or on every
    // update when gameId is empty.
    // How many AppImage games have a release source to check.
    Q_INVOKABLE int checkableGames() const { return m_gameUpdater.targets().size(); }
    Q_INVOKABLE void review(const QString &gameId = {}) { emit reviewRequested(gameId); }

    void setFixturesDir(const QString &dir) { m_jobs.fixturesDir = dir; }
    void setFixtureDelay(int ms) { m_jobs.fixtureDelayMs = ms; }
    // 0: the canned download arrives at once.
    void setFixtureTick(int ms) { m_jobs.fixtureTickMs = ms; }
    // How long the release request may stall (tests shorten it).
    void setTransferTimeout(int ms) { m_jobs.transferTimeoutMs = ms; }

signals:
    void emulatorsChanged();
    void reviewRequested(const QString &gameId);
    // Every look checkUpdatesAsked() started is over; failed of them couldn't reach the release.
    void updatesChecked(int checked, int failed);
    // An AppImage update (an emulator's or a game's, by its name) finished; notes is the release's, possibly empty.
    void emulatorUpdated(const QString &name, const QString &version, const QString &notes, const QString &id);
    // Something to tell the user that no card shows (the old build the trash refused, and where it is).
    void message(const QString &text);

private:
    void rebuild();
    void setSkipped(const QString &id, const QString &version);
    void changed();
    QString lastCheckPath() const;
    // -1 when no check has finished.
    qint64 secondsSinceCheck() const;
    void saveLastCheck();
    void download(const InstallJobs::Target &target);

    static Setup s_setup;
    InstallJobs m_jobs;
    ReleaseLookup m_lookup;
    FlatpakRoute m_flatpak;
    EmulatorInstaller m_emulatorInstaller;
    GameUpdater m_gameUpdater;
    QVariantMap m_emulators;
    QVariantList m_updateList;
    QVariantMap m_gameRows;
    QVariantList m_skippedList;
    QTimer m_changed;
    QTimer m_daily;
    std::function<bool()> m_autoCheck;
};
