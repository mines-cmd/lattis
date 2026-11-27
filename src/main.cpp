#include "app/services.h"
#include "core/apppaths.h"
#include "core/oldname.h"
#include "core/pluralfallback.h"
#include "core/restart.h"
#include "core/singleinstance.h"
#include "core/uidriver.h"
#include "install/appiconimage.h"
#include "install/appupdate.h"
#include "install/installer.h"
#include "launch/launchcommand.h"
#include "library/artimage.h"
#include "metadata/thumbnailcache.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QTimer>

#ifdef __GLIBC__
#include <malloc.h>
#endif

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
    qInfo().noquote() << QStringLiteral("memory: %1 MB, peak %2 MB")
                             .arg(rssKb / 1024.0, 0, 'f', 1)
                             .arg(peakKb / 1024.0, 0, 'f', 1);
}

void logHook(const char *name, const QString &argument = {})
{
    qInfo().noquote() << "hook:" << name << argument;
}
}

int main(int argc, char *argv[])
{
    QElapsedTimer startup;
    startup.start();

    // As given, for a restart: QGuiApplication takes Qt's own options out of argv.
    QStringList arguments;
    for (int i = 0; i < argc; ++i)
        arguments.append(QString::fromLocal8Bit(argv[i]));

    // Qt picks the portal theme only inside Flatpak or Snap, so file dialogs would be Qt's own
    // unthemed ones (an AppImage can't carry the desktop's Qt theme either). The portal opens the
    // file picker the user configured for their desktop. A global gtk3 theme, set for GTK-flavoured
    // Qt apps, would force the GNOME picker, so it is overridden too.
    const QByteArray platformTheme = qgetenv("QT_QPA_PLATFORMTHEME");
    if (platformTheme.isEmpty() || platformTheme == "gtk3") {
        qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
        restorePlatformTheme(QString::fromLocal8Bit(platformTheme));
    }

    QGuiApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("lattis"));
    app.setApplicationDisplayName(QStringLiteral("Lattis"));
    app.setApplicationVersion(QStringLiteral(LATTIS_VERSION));
    app.setDesktopFileName(QStringLiteral("lattis"));
    app.installTranslator(new PluralFallback(&app));
    // The desktop finds the icon through lattis.desktop; this is for X11 and for Wayland
    // compositors that take a window's own icon.
    QIcon icon;
    for (int size : {16, 24, 32, 48, 64, 128, 256, 512})
        icon.addFile(QStringLiteral(":/qt/qml/Launcher/resources/logo/icons/lattis-%1.png").arg(size), QSize(size, size));
    app.setWindowIcon(icon);
    // Inter is the schema's default font.family; a failure leaves the text in the system font.
    if (QFontDatabase::addApplicationFont(QStringLiteral(":/qt/qml/Launcher/resources/fonts/InterVariable.ttf")) < 0)
        qWarning() << "can't load the bundled Inter font; the text falls back to the system font";
    // Art the library copies is shrunk, but art put in art/ by hand can be huge. Images are
    // shown through sourceSize, so only the scaled copy stays in memory.
    ArtImage::allowLargeImages();
#ifdef __GLIBC__
    // glibc keeps what the image, video and worker threads free for reuse, about 50 MB after
    // a few game pages. Handing it back takes under 2 ms.
    QTimer trimTimer;
    trimTimer.callOnTimeout([] { malloc_trim(0); });
    trimTimer.start(std::chrono::minutes(1));
#endif

    if (qEnvironmentVariableIsEmpty("LATTIS_DATA")) {
        const auto moved = OldName::move(OldName::folders(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)));
        for (const QString &line : moved)
            qInfo().noquote() << "old name:" << line;
    }

    const QString dataDir = AppPaths::dataDir();
    QDir().mkpath(dataDir);
    qInfo().noquote() << "data dir:" << dataDir;

    SingleInstance instance(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation),
                            AppPaths::dataDirKey(dataDir));
    const bool locked = Restart::waits(arguments) ? instance.waitForLock(Restart::kWaitMs) : instance.tryLock();
    if (!locked) {
        if (instance.activateRunning()) {
            qInfo() << "already running on this data dir; showing its window";
            return 0;
        }
        qCritical() << "another copy of Lattis holds this data dir but doesn't answer";
        return 1;
    }

    Services services(dataDir, arguments);
    ThumbnailCache thumbnails(AppPaths::cacheDir());
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&thumbnails);
    engine.addImageProvider(QStringLiteral("appicon"), new AppIconImageProvider);
    QObject::connect(
        &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
        [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.loadFromModule("Launcher", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;

    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst())) {
        QObject::connect(
            window, &QQuickWindow::frameSwapped, window,
            [&startup, &services, &instance, window] {
                qInfo() << "first frame after" << startup.elapsed() << "ms";
                window->setProperty("startedUp", true);
                services.startAfterFirstFrame();
                if (!instance.listen())
                    qWarning() << "can't listen for other copies of the app starting";
            },
            Qt::SingleShotConnection);

        QObject::connect(&instance, &SingleInstance::activateRequested, window, [window] {
            // On Wayland the compositor may only mark the window as urgent instead (focus
            // stealing prevention; Hyprland: misc:focus_on_activate).
            window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
            window->show();
            window->raise();
            window->requestActivate();
        });

        // Runs on the first frame, before a UI script starts, so a script can use the field.
        if (const QString spec = qEnvironmentVariable("LATTIS_DATE_FIELD"); !spec.isEmpty()) {
            QObject::connect(window, &QQuickWindow::frameSwapped, window, [window, spec] {
                logHook("dateFieldForScreenshot", spec);
                QMetaObject::invokeMethod(window, "dateFieldForScreenshot", Q_ARG(QVariant, spec));
            }, Qt::SingleShotConnection);
        }

        if (const QString script = qEnvironmentVariable("LATTIS_UI_SCRIPT"); !script.isEmpty()) {
            auto *driver = new UiDriver(window, script, window);
            QObject::connect(window, &QQuickWindow::frameSwapped, driver, &UiDriver::start,
                             Qt::SingleShotConnection);
        }

        const QString screenshot = qEnvironmentVariable("LATTIS_SCREENSHOT");
        if (!screenshot.isEmpty()) {
            Library &library = services.library();
            GameRunner &runner = services.runner();
            ScanLookup &scanLookup = services.scanLookup();
            bool ok = false;
            const int delay = qEnvironmentVariableIntValue("LATTIS_SCREENSHOT_DELAY", &ok);
            const int actualDelay = ok ? delay : 1500;
            if (const QString game = qEnvironmentVariable("LATTIS_SCREENSHOT_LAUNCH"); !game.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [window, game] {
                    logHook("selectAndLaunch", game);
                    QMetaObject::invokeMethod(window, "selectAndLaunch", Q_ARG(QVariant, game));
                });
            }
            const QStringList select =
                qEnvironmentVariable("LATTIS_SELECT_GAME").split(u',', Qt::SkipEmptyParts);
            for (qsizetype i = 0; i < select.size(); ++i) {
                // Precise: a timer of 2 s or more is coarse by default, and Qt fires neighbouring
                // ones together, so the games would be selected in pairs.
                const auto when = std::chrono::milliseconds(actualDelay / 2 + int(i) * 500);
                QTimer::singleShot(when, Qt::PreciseTimer, window, [window, game = select[i]] {
                    logHook("selectGame", game);
                    QMetaObject::invokeMethod(window, "selectGame", Q_ARG(QVariant, game));
                });
            }
            const QStringList epicUpdates =
                qEnvironmentVariable("LATTIS_EPIC_UPDATE").split(u',', Qt::SkipEmptyParts);
            for (const QString &game : epicUpdates) {
                QTimer::singleShot(actualDelay / 2, window, [&runner, game] {
                    logHook("epicUpdate", game);
                    runner.update(game);
                });
            }
            const QStringList epicVerifies =
                qEnvironmentVariable("LATTIS_EPIC_VERIFY").split(u',', Qt::SkipEmptyParts);
            for (const QString &game : epicVerifies) {
                QTimer::singleShot(actualDelay / 2, window, [&runner, game] {
                    logHook("epicVerify", game);
                    if (const QString error = runner.verifyEpic(game); !error.isEmpty())
                        qWarning().noquote() << "epicVerify:" << error;
                });
            }
            const QStringList epicInstalls =
                qEnvironmentVariable("LATTIS_EPIC_INSTALL").split(u',', Qt::SkipEmptyParts);
            for (const QString &game : epicInstalls) {
                QTimer::singleShot(actualDelay / 2, window, [&runner, game] {
                    logHook("epicInstall", game);
                    const QString error = runner.installEpic(game, runner.epicInstallPlan(game).value(QStringLiteral("folder")).toString());
                    if (!error.isEmpty())
                        qWarning().noquote() << "epicInstall:" << error;
                });
            }
            if (const QString arg = qEnvironmentVariable("LATTIS_EPIC_INSTALL_DIALOG"); !arg.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, &library, arg] {
                    logHook("epicInstallDialog", arg);
                    const QString game = arg.section(u'/', 0, 0);
                    QMetaObject::invokeMethod(window, "askEpicInstall", Q_ARG(QVariant, library.gameWithId(game)),
                                              Q_ARG(QVariant, arg.section(u'/', 1)));
                });
            }
            if (const QString game = qEnvironmentVariable("LATTIS_EDIT_GAME"); !game.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [window, game] {
                    logHook("selectAndEdit", game);
                    QMetaObject::invokeMethod(window, "selectAndEdit", Q_ARG(QVariant, game));
                });
            }
            if (const QString file = qEnvironmentVariable("LATTIS_ADD_GAME"); !file.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [window, file] {
                    logHook("addGameFile", file);
                    QMetaObject::invokeMethod(window, "addGameFile", Q_ARG(QVariant, file));
                });
            }
            if (const QString ids = qEnvironmentVariable("LATTIS_SCAN_LOOKUP"); !ids.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [&scanLookup, ids] {
                    logHook("scanLookup", ids);
                    scanLookup.add(ids.split(u',', Qt::SkipEmptyParts));
                });
            }
            if (const QString change = qEnvironmentVariable("LATTIS_UNDO"); !change.isEmpty()) {
                QTimer::singleShot(actualDelay * 5 / 8, window, [window, change] {
                    logHook("makeUndoableChange", change);
                    QMetaObject::invokeMethod(window, "makeUndoableChange", Q_ARG(QVariant, change));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_DRAG_PLATFORM"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("dragPlatformForScreenshot", spec);
                    QMetaObject::invokeMethod(window, "dragPlatformForScreenshot", Q_ARG(QVariant, spec));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_DRAG_TOOLBAR"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("dragToolbarForScreenshot", spec);
                    QMetaObject::invokeMethod(window, "dragToolbarForScreenshot", Q_ARG(QVariant, spec));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_INSTALL"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [spec] {
                    logHook("install", spec);
                    for (const QString &one : spec.split(u',', Qt::SkipEmptyParts)) {
                        const QStringList parts = one.split(u'/');
                        Installer::instance()->install(parts.first(), parts.value(1, QStringLiteral("appimage")));
                    }
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_UPDATE"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [spec] {
                    logHook("update", spec);
                    for (const QString &one : spec.split(u',', Qt::SkipEmptyParts))
                        Installer::instance()->update(one);
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_STEAM_UNDO") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("askSteamUndo");
                    QMetaObject::invokeMethod(window, "askSteamUndo");
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_UNINSTALL") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("uninstallInEditor");
                    QMetaObject::invokeMethod(window, "uninstallInEditor");
                });
            }
            if (const int tab = qEnvironmentVariableIntValue("LATTIS_EDIT_TAB"); tab > 0) {
                QTimer::singleShot(actualDelay * 5 / 8, window, [window, tab] {
                    logHook("tabInEditor", QString::number(tab));
                    QMetaObject::invokeMethod(window, "tabInEditor", Q_ARG(QVariant, tab));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_COPY_CHANGES"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("copyChangesInEditor", spec);
                    QMetaObject::invokeMethod(window, "copyChangesInEditor", Q_ARG(QVariant, spec));
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_MEDIA_FOLDERS") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("mediaFoldersInEditor");
                    QMetaObject::invokeMethod(window, "mediaFoldersInEditor");
                });
            }
            if (const QString mode = qEnvironmentVariable("LATTIS_UPDATE"); !mode.isEmpty()) {
                QTimer::singleShot(actualDelay / 4, window, [] {
                    logHook("AppUpdate::check");
                    AppUpdate::instance()->check();
                });
                if (mode == u"update") {
                    QTimer::singleShot(actualDelay / 2, window, [] {
                        logHook("AppUpdate::update");
                        auto *update = AppUpdate::instance();
                        update->setPace(qMax<qint64>(1, update->size() / 40), 60);
                        update->update();
                    });
                }
            }
            if (qEnvironmentVariableIntValue("LATTIS_LOOK_UP") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("lookUpInEditor");
                    QMetaObject::invokeMethod(window, "lookUpInEditor");
                });
            }
            if (const QString bulk = qEnvironmentVariable("LATTIS_BULK_LOOKUP"); !bulk.isEmpty() && bulk != u'0') {
                const bool replace = qEnvironmentVariableIntValue("LATTIS_BULK_REPLACE") == 1;
                const QString size = qEnvironmentVariable("LATTIS_BULK_SIZE");
                QTimer::singleShot(actualDelay / 2, window, [window, bulk, replace, size] {
                    logHook("openBulkLookupForScreenshot");
                    QMetaObject::invokeMethod(window, "openBulkLookupForScreenshot", Q_ARG(QVariant, bulk),
                                              Q_ARG(QVariant, replace), Q_ARG(QVariant, size));
                });
            }
            if (qEnvironmentVariableIsSet("LATTIS_BULK_TAG_SEARCH")) {
                const QString search = qEnvironmentVariable("LATTIS_BULK_TAG_SEARCH");
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, search] {
                    logHook("bulkTagsForScreenshot", search);
                    QMetaObject::invokeMethod(window, "bulkTagsForScreenshot", Q_ARG(QVariant, search));
                });
            }
            if (const QString state = qEnvironmentVariable("LATTIS_BULK_FILTER"); !state.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, state] {
                    logHook("bulkFilterForScreenshot", state);
                    QMetaObject::invokeMethod(window, "bulkFilterForScreenshot", Q_ARG(QVariant, state));
                });
            }
            if (const QString name = qEnvironmentVariable("LATTIS_DETAILED_LOOKUP"); !name.isEmpty() && name != u'0') {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, name] {
                    logHook("detailedLookupInEditor", name);
                    QMetaObject::invokeMethod(window, "detailedLookupInEditor", Q_ARG(QVariant, name));
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_DETAILED_USE") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4 + 700, window, [window] {
                    logHook("useDetailedLookupInEditor");
                    QMetaObject::invokeMethod(window, "useDetailedLookupInEditor");
                });
            }
            if (const QString kind = qEnvironmentVariable("LATTIS_ART_BROWSER"); !kind.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4 + 700, window, [window, kind] {
                    logHook("browseArtInEditor", kind);
                    QMetaObject::invokeMethod(window, "browseArtInEditor", Q_ARG(QVariant, kind));
                });
            }
            if (const QString mode = qEnvironmentVariable("LATTIS_LOGO_MENU"); !mode.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, mode] {
                    logHook("logoForScreenshot", mode);
                    QMetaObject::invokeMethod(window, "logoForScreenshot", Q_ARG(QVariant, mode));
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_INSTALL_DIALOG") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("installDialogForScreenshot");
                    QMetaObject::invokeMethod(window, "installDialogForScreenshot");
                });
            }
            if (const QString id = qEnvironmentVariable("LATTIS_GAME_MENU"); !id.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, id] {
                    logHook("gameMenuForScreenshot", id);
                    QMetaObject::invokeMethod(window, "gameMenuForScreenshot", Q_ARG(QVariant, id));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_GAME_PAGE_MENU"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("gamePageMenuForScreenshot", spec);
                    QMetaObject::invokeMethod(window, "gamePageMenuForScreenshot", Q_ARG(QVariant, spec));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_CLIP"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("clipForScreenshot", spec);
                    QMetaObject::invokeMethod(window, "clipForScreenshot", Q_ARG(QVariant, spec));
                });
            }
            if (const QString ids = qEnvironmentVariable("LATTIS_SELECT_GAMES"); !ids.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [window, ids] {
                    logHook("selectGamesForScreenshot", ids);
                    QMetaObject::invokeMethod(window, "selectGamesForScreenshot", Q_ARG(QVariant, ids));
                });
            }
            if (const QString id = qEnvironmentVariable("LATTIS_COLLECTION_DIALOG"); !id.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, id] {
                    logHook("collectionDialogForScreenshot", id);
                    QMetaObject::invokeMethod(window, "collectionDialogForScreenshot", Q_ARG(QVariant, id));
                });
            }
            if (const QString id = qEnvironmentVariable("LATTIS_PLAY_HISTORY"); !id.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, id] {
                    logHook("playHistoryForScreenshot", id);
                    QMetaObject::invokeMethod(window, "playHistoryForScreenshot", Q_ARG(QVariant, id));
                });
            }
            if (const QString month = qEnvironmentVariable("LATTIS_STATS"); !month.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, month] {
                    logHook("statsForScreenshot", month);
                    QMetaObject::invokeMethod(window, "statsForScreenshot", Q_ARG(QVariant, month));
                });
            }
            if (qEnvironmentVariableIsSet("LATTIS_OVERVIEW")) {
                const QString mode = qEnvironmentVariable("LATTIS_OVERVIEW");
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, mode] {
                    logHook("overviewForScreenshot", mode);
                    QMetaObject::invokeMethod(window, "overviewForScreenshot", Q_ARG(QVariant, mode));
                });
            }
            if (const QString spec = qEnvironmentVariable("LATTIS_GALLERY"); !spec.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, spec] {
                    logHook("galleryForScreenshot", spec);
                    QMetaObject::invokeMethod(window, "galleryForScreenshot", Q_ARG(QVariant, spec));
                });
            }
            if (const QString mode = qEnvironmentVariable("LATTIS_APP_MENU"); !mode.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, mode] {
                    logHook("appMenuForScreenshot", mode);
                    QMetaObject::invokeMethod(window, "appMenuForScreenshot", Q_ARG(QVariant, mode));
                });
            }
            if (const QString id = qEnvironmentVariable("LATTIS_PLATFORM_MENU"); !id.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, id] {
                    logHook("platformMenuForScreenshot", id);
                    QMetaObject::invokeMethod(window, "platformMenuForScreenshot", Q_ARG(QVariant, id));
                });
            }
            if (const QString menu = qEnvironmentVariable("LATTIS_RAIL_MENU"); !menu.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, menu] {
                    logHook("railMenuForScreenshot", menu);
                    QMetaObject::invokeMethod(window, "railMenuForScreenshot", Q_ARG(QVariant, menu));
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_TOOLBAR_MENU") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("toolbarMenuForScreenshot", {});
                    QMetaObject::invokeMethod(window, "toolbarMenuForScreenshot");
                });
            }
            if (const QString action = qEnvironmentVariable("LATTIS_ACTION"); !action.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, action] {
                    logHook("run", action);
                    QMetaObject::invokeMethod(window, "run", Q_ARG(QVariant, action));
                });
            }
            if (const QString step = qEnvironmentVariable("LATTIS_SETUP_STEP"); !step.isEmpty()) {
                QTimer::singleShot(actualDelay / 2, window, [window, step] {
                    logHook("openSetupAt", step);
                    QMetaObject::invokeMethod(window, "openSetupAt", Q_ARG(QVariant, step));
                });
            }
            if (const QString folder = qEnvironmentVariable("LATTIS_FIND_ROM_FOLDERS"); !folder.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, folder] {
                    logHook("openFindRomFoldersForScreenshot", folder);
                    QMetaObject::invokeMethod(window, "openFindRomFoldersForScreenshot", Q_ARG(QVariant, folder));
                });
            }
            if (const QString mode = qEnvironmentVariable("LATTIS_EMULATOR_NOTES"); !mode.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, mode] {
                    logHook("emulatorNotesForScreenshot", mode);
                    QMetaObject::invokeMethod(window, "emulatorNotesForScreenshot", Q_ARG(QVariant, mode));
                });
            }
            if (const QString platform = qEnvironmentVariable("LATTIS_SETUP_ROW"); !platform.isEmpty()) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window, platform] {
                    logHook("expandSetupRowForScreenshot", platform);
                    QMetaObject::invokeMethod(window, "expandSetupRowForScreenshot", Q_ARG(QVariant, platform));
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_TEST_METADATA_KEY") == 1) {
                QTimer::singleShot(actualDelay * 3 / 4, window, [window] {
                    logHook("testMetadataKeyForScreenshot");
                    QMetaObject::invokeMethod(window, "testMetadataKeyForScreenshot");
                });
            }
            if (qEnvironmentVariableIntValue("LATTIS_OPEN_FILTERS") == 1) {
                QTimer::singleShot(actualDelay / 2, window, [window] {
                    logHook("run", QStringLiteral("open_filters"));
                    QMetaObject::invokeMethod(window, "run", Q_ARG(QVariant, QStringLiteral("open_filters")));
                });
            }
            const QString openAt = qEnvironmentVariable("LATTIS_OPEN_SETTINGS");
            const bool openSettings = !openAt.isEmpty() && openAt != u'0';
            const QString settingsScreenshot = qEnvironmentVariable("LATTIS_SCREENSHOT_SETTINGS");

            if (const int speed = qEnvironmentVariableIntValue("LATTIS_SCROLL"); speed > 0) {
                QTimer::singleShot(actualDelay / 2, window, [window, speed] {
                    logHook("scrollList", QVariant(speed).toString());
                    QMetaObject::invokeMethod(window, "scrollList", Q_ARG(QVariant, speed));
                });
            }
            QTimer::singleShot(actualDelay, window, [window, screenshot, openSettings, openAt, settingsScreenshot, actualDelay] {
                window->grabWindow().save(screenshot);
                logMemory();
                if (const QString bulk = qEnvironmentVariable("LATTIS_SCREENSHOT_BULK"); !bulk.isEmpty()) {
                    for (QWindow *w : QGuiApplication::topLevelWindows()) {
                        if (auto *quick = qobject_cast<QQuickWindow *>(w); quick && w->objectName() == QLatin1String("bulkLookupWindow"))
                            quick->grabWindow().save(bulk);
                    }
                }
                if (!openSettings || settingsScreenshot.isEmpty()) {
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
                if (const QString spec = qEnvironmentVariable("LATTIS_DRAG_PLATFORM"); !spec.isEmpty()) {
                    QTimer::singleShot(actualDelay / 2, window, [window, spec] {
                        logHook("dragPlatformInSettings", spec);
                        QMetaObject::invokeMethod(window, "dragPlatformInSettings", Q_ARG(QVariant, spec));
                    });
                }
                if (const QString kind = qEnvironmentVariable("LATTIS_THEME_DIALOG"); !kind.isEmpty()) {
                    QTimer::singleShot(actualDelay / 2, window, [window, kind] {
                        logHook("themeDialogInSettings", kind);
                        QMetaObject::invokeMethod(window, "themeDialogInSettings", Q_ARG(QVariant, kind));
                    });
                }
                QTimer::singleShot(actualDelay, window, [settingsScreenshot] {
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

    return app.exec();
}
