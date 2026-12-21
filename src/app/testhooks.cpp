#include "app/testhooks.h"

#include "app/services.h"
#include "core/uidriver.h"
#include "install/appupdate.h"
#include "install/installer.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QQuickWindow>
#include <QTimer>

#include <span>

Q_LOGGING_CATEGORY(lcHooks, "lattis.hooks")

namespace {
void logMemory()
{
    QFile status(QStringLiteral("/proc/self/status"));
    if (!status.open(QIODevice::ReadOnly))
        return;
    qint64 rssKb = 0, peakKb = 0;
    for (const QByteArray &line : status.readAll().split('\n')) {
        if (line.startsWith("VmRSS:"))
            rssKb = line.mid(6).trimmed().split(' ').value(0).toLongLong();
        else if (line.startsWith("VmHWM:"))
            peakKb = line.mid(6).trimmed().split(' ').value(0).toLongLong();
    }
    qCInfo(lcHooks).noquote() << QStringLiteral("memory: %1 MB, peak %2 MB")
                                  .arg(rssKb / 1024.0, 0, 'f', 1)
                                  .arg(peakKb / 1024.0, 0, 'f', 1);
}

void logHook(const char *name, const QString &argument = {})
{
    qCInfo(lcHooks).noquote() << "hook:" << name << argument;
}

struct Target {
    QQuickWindow *window;
    Services &services;
};

// qml/TestHooks.qml in the window, which Main.qml makes the first time it is asked for.
QObject *testHooks(QQuickWindow *window)
{
    QVariant hooks;
    QMetaObject::invokeMethod(window, "testHooks", Q_RETURN_ARG(QVariant, hooks));
    return hooks.value<QObject *>();
}

// Who carries a row out: a function of TestHooks.qml or of the window, or code here.
using Call = void (*)(const Target &target, const char *method, const QVariantList &arguments);

void invoke(QObject *object, const char *method, const QVariantList &a)
{
    switch (a.size()) {
    case 0: QMetaObject::invokeMethod(object, method); break;
    case 1: QMetaObject::invokeMethod(object, method, Q_ARG(QVariant, a[0])); break;
    case 2: QMetaObject::invokeMethod(object, method, Q_ARG(QVariant, a[0]), Q_ARG(QVariant, a[1])); break;
    default:
        QMetaObject::invokeMethod(object, method, Q_ARG(QVariant, a[0]), Q_ARG(QVariant, a[1]), Q_ARG(QVariant, a[2]));
    }
}

void onTestHooks(const Target &target, const char *method, const QVariantList &a)
{
    invoke(testHooks(target.window), method, a);
}

void onWindow(const Target &target, const char *method, const QVariantList &a)
{
    invoke(target.window, method, a);
}

void epicUpdate(const Target &target, const char *, const QVariantList &a)
{
    target.services.runner().update(a[0].toString());
}

void epicVerify(const Target &target, const char *, const QVariantList &a)
{
    if (const QString error = target.services.runner().verifyEpic(a[0].toString()); !error.isEmpty())
        qCWarning(lcHooks).noquote() << "epicVerify:" << error;
}

void epicInstall(const Target &target, const char *, const QVariantList &a)
{
    GameRunner &runner = target.services.runner();
    const QString game = a[0].toString();
    const QString error = runner.installEpic(game, runner.epicInstallPlan(game).value(QStringLiteral("folder")).toString());
    if (!error.isEmpty())
        qCWarning(lcHooks).noquote() << "epicInstall:" << error;
}

void scanLookup(const Target &target, const char *, const QVariantList &a)
{
    target.services.scanLookup().add(a[0].toString().split(u',', Qt::SkipEmptyParts));
}

void installEmulators(const Target &, const char *, const QVariantList &a)
{
    for (const QString &one : a[0].toString().split(u',', Qt::SkipEmptyParts)) {
        const QStringList parts = one.split(u'/');
        Installer::instance()->install(parts.first(), parts.value(1, QStringLiteral("appimage")));
    }
}

void startUpdates(const Target &, const char *, const QVariantList &a)
{
    for (const QString &one : a[0].toString().split(u',', Qt::SkipEmptyParts))
        Installer::instance()->update(one);
}

void skipUpdates(const Target &, const char *, const QVariantList &a)
{
    for (const QString &one : a[0].toString().split(u',', Qt::SkipEmptyParts))
        Installer::instance()->skipUpdate(one);
}

void checkLattis(const Target &, const char *, const QVariantList &)
{
    AppUpdate::instance()->check();
}

void updateLattis(const Target &, const char *, const QVariantList &)
{
    auto *update = AppUpdate::instance();
    update->setPace(qMax<qint64>(1, update->size() / 40), 60);
    update->update();
}

// A file put somewhere while the app runs, as another program would.
void addFile(const Target &, const char *, const QVariantList &a)
{
    const QString path = a[0].toString();
    QDir().mkpath(QFileInfo(path).path());
    if (QFile file(path); !file.open(QIODevice::WriteOnly))
        qCWarning(lcHooks).noquote() << "addFile:" << path << file.errorString();
}

// How a row reads its variable: whether it acts, and what it passes.
enum class Argument {
    Text,       // set and not empty: the value
    IfSet,      // set, empty too: the value
    Switch,     // not empty and not "0": the value
    Presence,   // set and not empty: nothing
    One,        // 1: nothing
    Number,     // above 0: the number
    Each,       // a comma-separated list: one call for each entry
    EachInTurn, // the same, 500 ms apart
};

struct Delay {
    int eighths; // of LATTIS_SCREENSHOT_DELAY
    int extraMs = 0;
};

struct Hook {
    const char *variable;
    Delay delay;
    const char *method; // the function called, and the name the log gives the hook
    Argument argument = Argument::Text;
    Call call = onTestHooks;
    const char *only = nullptr;   // acts only when the value is this
    const char *passes = nullptr; // passed instead of the value
    // Arguments after the value, read from other variables. The log then names the hook alone.
    QVariantList (*more)() = nullptr;
};

QVariantList bulkChoices()
{
    return {qEnvironmentVariableIntValue("LATTIS_BULK_REPLACE") == 1, qEnvironmentVariable("LATTIS_BULK_SIZE")};
}

// What a screenshot run does before its screenshot (LATTIS_SCREENSHOT), each row when its variable asks for it.
// Rows due at the same time act in the table's order.
//
// The other LATTIS_ variables are not rows:
//   the run itself, below: LATTIS_SCREENSHOT, _DELAY, _BULK and _SETTINGS, LATTIS_OPEN_SETTINGS,
//     LATTIS_CLOSE_SETTINGS, LATTIS_DATE_FIELD and LATTIS_UI_SCRIPT (both from the first frame, screenshot or not)
//   read where they take effect: LATTIS_DATA (core/apppaths.cpp), LATTIS_HEROIC_RUNNING, LATTIS_LEGENDARY and
//     LATTIS_STEAM_WEB_FIXTURES (app/services.cpp), LATTIS_FREE_SPACE and LATTIS_PREFIX_PROGRAM
//     (launch/gamerunner.cpp), LATTIS_FLATPAK
//     (install/flatpakinstall.cpp), LATTIS_FFMPEG (install/ffmpegtool.cpp), LATTIS_INSTALL_FIXTURES (install/,
//     app/services.cpp), LATTIS_UPDATE_RELEASE and LATTIS_UPDATE_APPIMAGE (install/appupdate.cpp),
//     LATTIS_METADATA_FIXTURES (metadata/, library/romdbfetch.cpp), LATTIS_ROMDB_URL (library/romdbfetch.cpp),
//     LATTIS_SAVES_MANIFEST_URL (saves/savesmanifest.cpp), LATTIS_BACKUP_TO, LATTIS_IMPORT_FROM and
//     LATTIS_IMPORT_START (backup/backups.cpp), LATTIS_PREFIX_DRIVE (library/librarystore.cpp, prefixmovejob.cpp),
//     LATTIS_PREFIX_HOLD, _FAIL and _ONLY (library/prefixmovejob.cpp, which reads LATTIS_FREE_SPACE too),
//     LATTIS_NO_TRASH (core/uninstall.cpp)
const Hook kHooks[] = {
    // Switches to the grid and groups it, and may collapse groups. Before the rows that select a game.
    {"LATTIS_GRID_GROUPS", {2}, "gridGroupsForScreenshot"},
    // Starts moving these games' prefixes to the default folder, with no dialog: before the launch it refuses.
    {"LATTIS_PREFIX_BATCH", {2}, "prefixBatchForScreenshot"},
    // Selects the game and launches it, as a click would.
    {"LATTIS_SCREENSHOT_LAUNCH", {4}, "selectAndLaunch"},
    // Starts these Epic games' updates, file checks or installs.
    {"LATTIS_EPIC_UPDATE", {4}, "epicUpdate", Argument::Each, epicUpdate},
    {"LATTIS_EPIC_VERIFY", {4}, "epicVerify", Argument::Each, epicVerify},
    {"LATTIS_EPIC_INSTALL", {4}, "epicInstall", Argument::Each, epicInstall},
    // Selects each game in turn. After the installs: one is what puts a not-installed game in the list.
    {"LATTIS_SELECT_GAME", {4}, "selectGame", Argument::EachInTurn},
    // Opens the Epic game's Install dialog.
    {"LATTIS_EPIC_INSTALL_DIALOG", {6}, "epicInstallDialog"},
    // Selects the game and opens its editor.
    {"LATTIS_EDIT_GAME", {4}, "selectAndEdit"},
    // Opens the "+" editor for the file.
    {"LATTIS_ADD_GAME", {4}, "addGameFile", Argument::Text, onWindow},
    // Runs the installing game's installer (a fake umu-run on PATH), for its Installing state.
    {"LATTIS_INSTALL_RUN", {2}, "installRunForScreenshot", Argument::Text, onWindow},
    // Opens the install dialog for the installer file, then does ";"-joined steps on it.
    {"LATTIS_INSTALL_GAME", {5}, "installDialogForScreenshot", Argument::Text, onWindow},
    // Opens the installing game's Finish installing picker, or its cancel dialog and then its ";"-joined steps.
    {"LATTIS_INSTALL_FINISH", {5}, "installFinishForScreenshot", Argument::Text, onWindow},
    {"LATTIS_INSTALL_CANCEL", {5}, "installCancelForScreenshot", Argument::Text, onWindow},
    // Opens "+"'s list of installed apps, then types in it, switches it or moves through it.
    {"LATTIS_ADD_DIALOG", {4}, "addDialogForScreenshot"},
    // Hands the games to the new-games lookup.
    {"LATTIS_SCAN_LOOKUP", {4}, "scanLookup", Argument::Text, scanLookup},
    // Makes a change that can be undone, for its toast.
    {"LATTIS_UNDO", {5}, "makeUndoableChange"},
    // Puts sample messages in the toast stack, and may hold it fanned out, show a close button or
    // open a message's details.
    {"LATTIS_TOASTS", {5}, "toastsForScreenshot"},
    // Holds the rail button, or the toolbar button, dragged that far.
    {"LATTIS_DRAG_PLATFORM", {6}, "dragPlatformForScreenshot"},
    {"LATTIS_DRAG_TOOLBAR", {6}, "dragToolbarForScreenshot"},
    {"LATTIS_DRAG_PIN", {6}, "dragPinForScreenshot"},
    // Starts emulator installs.
    {"LATTIS_INSTALL", {6}, "install", Argument::Text, installEmulators},
    // Starts updates of emulators and games.
    {"LATTIS_UPDATE", {6}, "update", Argument::Text, startUpdates},
    // Skips the found updates of these emulators and games (the same ids).
    {"LATTIS_SKIP_UPDATE", {6}, "skipUpdate", Argument::Text, skipUpdates},
    // Turns on the Updates dialog's Show skipped (after LATTIS_ACTION=update_emulators).
    {"LATTIS_SHOW_SKIPPED", {7}, "showSkippedUpdates", Argument::One, onWindow},
    // Asks to undo what waits for Steam and Heroic.
    {"LATTIS_STEAM_UNDO", {6}, "askSteamUndo", Argument::One, onWindow},
    // Clicks Uninstall in the editor.
    {"LATTIS_UNINSTALL", {6}, "uninstallInEditor", Argument::One},
    // Opens Properties' Hide dialog, Remove dialog or Remove menu.
    {"LATTIS_REMOVE", {6}, "removeInEditor"},
    // Does these ";"-joined things to the Proton game's uninstall dialog (tick a box, click its button).
    {"LATTIS_UNINSTALL_STEPS", {6}, "uninstallStepsInEditor"},
    // Makes this file an eighth of the delay after the dialog opened: between two of its steps.
    {"LATTIS_UNINSTALL_ADD", {7}, "addFile", Argument::Text, addFile},
    // Switches the editor to a tab.
    {"LATTIS_EDIT_TAB", {5}, "tabInEditor", Argument::Number},
    // Makes pending changes in the editor's Copies tab.
    {"LATTIS_COPY_CHANGES", {6}, "copyChangesInEditor"},
    // Does these ";"-joined things to the editor's prefix (pick, save, answer the question).
    {"LATTIS_PREFIX", {6}, "prefixStepsInEditor"},
    // Opens the editor's media folders list.
    {"LATTIS_MEDIA_FOLDERS", {6}, "mediaFoldersInEditor", Argument::One},
    // The same variable again: any value also checks for a newer Lattis, and "update" installs it.
    {"LATTIS_UPDATE", {2}, "AppUpdate::check", Argument::Presence, checkLattis},
    {"LATTIS_UPDATE", {4}, "AppUpdate::update", Argument::Presence, updateLattis, "update"},
    // Looks the game up from the editor.
    {"LATTIS_LOOK_UP", {6}, "lookUpInEditor", Argument::One},
    // Opens "Look up missing info", with LATTIS_BULK_REPLACE and LATTIS_BULK_SIZE.
    {"LATTIS_BULK_LOOKUP", {4}, "openBulkLookupForScreenshot", Argument::Switch, onTestHooks, nullptr, nullptr,
     bulkChoices},
    // Searches the review screen's tags list, and filters its results.
    {"LATTIS_BULK_TAG_SEARCH", {6}, "bulkTagsForScreenshot", Argument::IfSet},
    {"LATTIS_BULK_FILTER", {6}, "bulkFilterForScreenshot"},
    // Opens Detailed lookup in the editor, then takes its result.
    {"LATTIS_DETAILED_LOOKUP", {6}, "detailedLookupInEditor", Argument::Switch},
    {"LATTIS_DETAILED_USE", {6, 700}, "useDetailedLookupInEditor", Argument::One},
    // Opens the editor's art browser on a kind.
    {"LATTIS_ART_BROWSER", {6, 700}, "browseArtInEditor"},
    // Opens the logo's menu, or Adjust logo.
    {"LATTIS_LOGO_MENU", {6}, "logoForScreenshot"},
    // Opens "Install <emulator>" for the selected game.
    {"LATTIS_INSTALL_DIALOG", {6}, "installDialogForScreenshot", Argument::One},
    // Opens a game's menu, or one of its page's right-click menus.
    {"LATTIS_GAME_MENU", {6}, "gameMenuForScreenshot"},
    {"LATTIS_GAME_PAGE_MENU", {6}, "gamePageMenuForScreenshot"},
    // Opens the selected game's newest clip or screenshot, or a tile's menu.
    {"LATTIS_CLIP", {6}, "clipForScreenshot"},
    // Selects several games, as Ctrl+clicks would.
    {"LATTIS_SELECT_GAMES", {4}, "selectGamesForScreenshot"},
    // Types into the search box.
    {"LATTIS_SEARCH", {4}, "searchForScreenshot"},
    // Opens a collection's Edit collection dialog.
    {"LATTIS_COLLECTION_DIALOG", {6}, "collectionDialogForScreenshot"},
    // Opens the collections popup with a collection's menu, or its icon picker.
    {"LATTIS_COLLECTION_MENU", {6}, "collectionMenuForScreenshot"},
    // Opens a game's play history.
    {"LATTIS_PLAY_HISTORY", {6}, "playHistoryForScreenshot"},
    // Opens Play statistics, the Library overview or the Gallery.
    {"LATTIS_STATS", {6}, "statsForScreenshot"},
    {"LATTIS_OVERVIEW", {6}, "overviewForScreenshot", Argument::IfSet},
    {"LATTIS_GALLERY", {6}, "galleryForScreenshot"},
    // Puts these numbers on the notification bell's badge (needs, updates, imports; "-" keeps the real one).
    {"LATTIS_NOTIFICATIONS", {2}, "notificationsForScreenshot"},
    // Opens the notification center, with the group expanded or a row's menu open if asked.
    {"LATTIS_NOTIFICATION_CENTER", {6}, "notificationCenterForScreenshot", Argument::IfSet},
    // Opens the release notes the notification center opens: app, one, all or recent.
    {"LATTIS_RELEASE_NOTES", {6}, "releaseNotesForScreenshot"},
    // Opens the app menu, a platform button's menu, the rail's or the toolbar's.
    {"LATTIS_APP_MENU", {6}, "appMenuForScreenshot"},
    {"LATTIS_PLATFORM_MENU", {6}, "platformMenuForScreenshot"},
    {"LATTIS_PIN_MENU", {6}, "pinMenuForScreenshot"},
    {"LATTIS_RAIL_MENU", {6}, "railMenuForScreenshot"},
    {"LATTIS_TOOLBAR_MENU", {6}, "toolbarMenuForScreenshot", Argument::One},
    // Runs an action.
    {"LATTIS_ACTION", {6}, "run", Argument::Text, onWindow},
    // Opens the Problems dialog.
    {"LATTIS_PROBLEMS", {6}, "openProblems", Argument::Presence, onWindow},
    // Opens the setup guide at a step.
    {"LATTIS_SETUP_STEP", {4}, "openSetupAt"},
    // Opens "Find from one folder" on the guide's Emulators step.
    {"LATTIS_FIND_ROM_FOLDERS", {6}, "openFindRomFoldersForScreenshot"},
    // Fakes an emulator update finishing.
    {"LATTIS_EMULATOR_NOTES", {6}, "emulatorNotesForScreenshot"},
    // Opens a platform's row on the Emulators step.
    {"LATTIS_SETUP_ROW", {6}, "expandSetupRowForScreenshot"},
    // Types a fake IGDB key on the Game info step and tests it.
    {"LATTIS_TEST_METADATA_KEY", {6}, "testMetadataKeyForScreenshot", Argument::One},
    // Opens the filter panel.
    {"LATTIS_OPEN_FILTERS", {4}, "run", Argument::One, onWindow, nullptr, "open_filters"},
    // Scrolls the game list at this many pixels per second.
    {"LATTIS_SCROLL", {4}, "scrollList", Argument::Number},
};

// The same, once the Settings window is open and before its screenshot.
const Hook kSettingsHooks[] = {
    // Holds the Platforms or Game page's row dragged that far.
    {"LATTIS_DRAG_PLATFORM", {4}, "dragPlatformInSettings"},
    // Opens a Customize dialog.
    {"LATTIS_THEME_DIALOG", {4}, "themeDialogInSettings"},
    // Picks the default prefixes folder, as its folder dialog would.
    {"LATTIS_PREFIX_FOLDER", {4}, "prefixFolderInSettings"},
    // Does these ";"-joined things to the Steam page's dialog that moves prefixes to the default folder.
    {"LATTIS_PREFIX_MOVE", {5}, "prefixMoveInSettings"},
    // Opens the shown page's problems button.
    {"LATTIS_SETTINGS_PROBLEMS", {4}, "problemsInSettings", Argument::Presence},
};

// The arguments of each call a row's variable asks for.
QList<QVariantList> calls(const Hook &hook, const QString &value)
{
    if (hook.only && value != QLatin1String(hook.only))
        return {};
    QList<QVariantList> out;
    const auto call = [&](const QVariantList &arguments) { out.append(arguments); };
    switch (hook.argument) {
    case Argument::Text:
        if (!value.isEmpty())
            call({value});
        break;
    case Argument::IfSet:
        if (qEnvironmentVariableIsSet(hook.variable))
            call({value});
        break;
    case Argument::Switch:
        if (!value.isEmpty() && value != u"0")
            call({value});
        break;
    case Argument::Presence:
        if (!value.isEmpty())
            call({});
        break;
    case Argument::One:
        if (qEnvironmentVariableIntValue(hook.variable) == 1)
            call({});
        break;
    case Argument::Number:
        if (const int number = qEnvironmentVariableIntValue(hook.variable); number > 0)
            call({number});
        break;
    case Argument::Each:
    case Argument::EachInTurn:
        for (const QString &entry : value.split(u',', Qt::SkipEmptyParts))
            call({entry});
        break;
    }
    return out;
}

void schedule(std::span<const Hook> hooks, const Target &target, int screenshotDelay)
{
    // A variable with several rows is read for the first of them.
    QHash<QByteArray, QString> values;
    for (const Hook &hook : hooks) {
        auto value = values.constFind(hook.variable);
        if (value == values.cend())
            value = values.insert(hook.variable, qEnvironmentVariable(hook.variable));
        const QList<QVariantList> asked = calls(hook, *value);
        for (qsizetype i = 0; i < asked.size(); ++i) {
            QVariantList arguments = asked[i];
            if (hook.passes)
                arguments = {QString::fromLatin1(hook.passes)};
            const QString logged = hook.more ? QString() : arguments.value(0).toString();
            if (hook.more)
                arguments += hook.more();
            const auto act = [&hook, target, arguments, logged] {
                // Made before the log line, so a frame log times the hook alone.
                if (hook.call == onTestHooks)
                    testHooks(target.window);
                logHook(hook.method, logged);
                hook.call(target, hook.method, arguments);
            };
            const int turn = hook.argument == Argument::EachInTurn ? int(i) * 500 : 0;
            const int ms = screenshotDelay * hook.delay.eighths / 8 + hook.delay.extraMs + turn;
            // Precise: a timer of 2 s or more is coarse by default. Coarse ones don't keep the order of rows due
            // together, and Qt fires neighbouring ones together, so games selected in turn would come in pairs.
            QTimer::singleShot(std::chrono::milliseconds(ms), Qt::PreciseTimer, target.window, act);
        }
    }
}

// Saves the window, then the Settings window when it is asked for, and quits.
void shoot(const Target &target, const QString &screenshot, int delay)
{
    QQuickWindow *window = target.window;
    const QString openAt = qEnvironmentVariable("LATTIS_OPEN_SETTINGS");
    const bool openSettings = !openAt.isEmpty() && openAt != u'0';
    const QString settingsScreenshot = qEnvironmentVariable("LATTIS_SCREENSHOT_SETTINGS");

    QTimer::singleShot(delay, window, [window, target, screenshot, openSettings, openAt, settingsScreenshot, delay] {
        window->grabWindow().save(screenshot);
        logMemory();
        if (const QString bulk = qEnvironmentVariable("LATTIS_SCREENSHOT_BULK"); !bulk.isEmpty()) {
            for (QWindow *w : QGuiApplication::topLevelWindows()) {
                if (auto *quick = qobject_cast<QQuickWindow *>(w); quick && w->objectName() == QLatin1String("bulkLookupWindow"))
                    quick->grabWindow().save(bulk);
            }
        }
        if (!openSettings || settingsScreenshot.isEmpty()) {
            if (qEnvironmentVariableIntValue("LATTIS_KEEP_OPEN") == 1)
                return;
            QCoreApplication::quit();
            return;
        }
        if (openAt == u'1') {
            logHook("openSettings");
            QMetaObject::invokeMethod(window, "openSettings");
        } else {
            const QStringList parts = openAt.split(u'/');
            logHook("openSettingsAt", openAt);
            QMetaObject::invokeMethod(window, "openSettingsAt", Q_ARG(QVariant, parts.first()),
                                      Q_ARG(QVariant, parts.size() > 1 ? QVariant(parts.at(1)) : QVariant()));
        }
        schedule(kSettingsHooks, target, delay);
        QTimer::singleShot(delay, window, [settingsScreenshot] {
            QWindow *settings = nullptr;
            for (QWindow *w : QGuiApplication::allWindows()) {
                if (w->objectName() == QStringLiteral("settingsWindow")) {
                    settings = w;
                    if (auto *quick = qobject_cast<QQuickWindow *>(w))
                        quick->grabWindow().save(settingsScreenshot);
                    break;
                }
            }
            logMemory();
            if (!settings || qEnvironmentVariableIntValue("LATTIS_CLOSE_SETTINGS") != 1) {
                QCoreApplication::quit();
                return;
            }
            logHook("closeSettings");
            settings->hide();
            QTimer::singleShot(3000, [] {
                logMemory();
                QCoreApplication::quit();
            });
        });
    });
}
}

namespace TestHooks {

void start(QQuickWindow *window, Services &services)
{
    // Runs on the first frame, before a UI script starts, so a script can use the field.
    if (const QString spec = qEnvironmentVariable("LATTIS_DATE_FIELD"); !spec.isEmpty()) {
        QObject::connect(window, &QQuickWindow::frameSwapped, window, [window, spec] {
            QObject *hooks = testHooks(window);
            logHook("dateFieldForScreenshot", spec);
            QMetaObject::invokeMethod(hooks, "dateFieldForScreenshot", Q_ARG(QVariant, spec));
        }, Qt::SingleShotConnection);
    }

    if (const QString script = qEnvironmentVariable("LATTIS_UI_SCRIPT"); !script.isEmpty()) {
        auto *driver = new UiDriver(window, script, window);
        QObject::connect(window, &QQuickWindow::frameSwapped, driver, &UiDriver::start,
                         Qt::SingleShotConnection);
    }

    const QString screenshot = qEnvironmentVariable("LATTIS_SCREENSHOT");
    if (!screenshot.isEmpty()) {
        bool ok = false;
        const int delay = qEnvironmentVariableIntValue("LATTIS_SCREENSHOT_DELAY", &ok);
        const int actualDelay = ok ? delay : 1500;
        const Target target{window, services};
        schedule(kHooks, target, actualDelay);
        shoot(target, screenshot, actualDelay);
    }
}

}
