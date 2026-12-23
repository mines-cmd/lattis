#pragma once

#include "backup/scheduledbackups.h"
#include "core/general.h"
#include "core/watchdog.h"
#include "core/windowstate.h"
#include "input/actions.h"
#include "install/appiconsync.h"
#include "launch/gamerunner.h"
#include "library/library.h"
#include "metadata/scanlookup.h"
#include "metadata/steamartfetch.h"
#include "saves/savesbackup.h"
#include "theme/theme.h"

#include <QLoggingCategory>

#include <memory>
#include <optional>

Q_DECLARE_LOGGING_CATEGORY(lcStartup)

// Every object the app is built from, made and connected in an order that matters. Must outlive the QML engine.
class Services
{
public:
    // `arguments` are the ones main() got, for a restart.
    // `crashedLog`: the file name of a log the last run left without a clean end, for the Needs you item; empty for none.
    Services(const QString &dataDir, const QStringList &arguments, const QString &crashedLog = {});

    void startAfterFirstFrame();

    GameRunner &runner() { return *m_runner; }
    ScanLookup &scanLookup() { return *m_scanLookup; }

private:
    void startScheduledBackups();

    // Destroyed from the last to the first: a member may use only the ones above it.
    const QString m_dataDir;
    std::optional<Theme> m_theme;
    std::optional<General> m_general;
    std::optional<Actions> m_actions;
    std::optional<Library> m_library;
    std::optional<GameRunner> m_runner;
    std::optional<WindowState> m_windowState;
    std::optional<ScanLookup> m_scanLookup;
    std::optional<SteamArtFetch> m_steamArtFetch;
    std::optional<SavesBackup::Service> m_savesBackup;
    std::unique_ptr<AppIconUpdater> m_appIcon;
    std::unique_ptr<Watchdog::Handle> m_watchdog;
    std::optional<ScheduledBackups> m_scheduled;
};
