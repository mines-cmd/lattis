#include "app/services.h"
#include "app/testhooks.h"
#include "core/applog.h"
#include "core/apppaths.h"
#include "core/oldname.h"
#include "core/pluralfallback.h"
#include "core/restart.h"
#include "core/singleinstance.h"
#include "core/uitrace.h"
#include "install/appiconimage.h"
#include "install/exeiconimage.h"
#include "launch/launchcommand.h"
#include "library/artimage.h"
#include "metadata/thumbnailcache.h"

#include <QDir>
#include <QElapsedTimer>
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

static int run(int &argc, char *argv[], const QElapsedTimer &startup, const QStringList &arguments,
               const QStringList &moved, const QString &crashedLog)
{
    QGuiApplication app(argc, argv);
    app.setApplicationDisplayName(QStringLiteral("Lattis"));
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
        qCWarning(lcStartup) << "can't load the bundled Inter font; the text falls back to the system font";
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

    for (const QString &line : moved)
        qCInfo(lcStartup).noquote() << "old name:" << line;

    // A data dir that is a link to a drive that isn't connected: the run goes on a scratch library, and the
    // window asks once it is up. The link is never touched.
    QString dataDir = AppPaths::dataDir();
    const QString missing = AppPaths::missingTarget(dataDir);
    if (missing.isEmpty()) {
        QDir().mkpath(dataDir);
    } else {
        qCWarning(lcStartup).noquote() << "the data dir" << dataDir << "is a link to" << missing << "which isn't there";
        const QString link = dataDir;
        dataDir = AppPaths::temporaryLibrary(missing);
        AppPaths::useTemporaryLibrary(dataDir, missing, link);
    }
    qCInfo(lcStartup).noquote() << "data dir:" << dataDir;

    SingleInstance instance(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation),
                            AppPaths::dataDirKey(dataDir));
    const bool locked = Restart::waits(arguments) ? instance.waitForLock(Restart::kWaitMs) : instance.tryLock();
    if (!locked) {
        if (instance.activateRunning()) {
            qCInfo(lcStartup) << "already running on this data dir; showing its window";
            // Its file would pass for the newest run, and push real ones out of those kept.
            AppLog::discard();
            return 0;
        }
        qCCritical(lcStartup) << "another copy of Lattis holds this data dir but doesn't answer";
        return 1;
    }

    // After the lock: another copy on the same scratch library would lose its files.
    if (!missing.isEmpty()) {
        QDir(dataDir).removeRecursively();
        QDir().mkpath(dataDir);
    }

    Services services(dataDir, arguments, crashedLog);
    ThumbnailCache thumbnails(AppPaths::cacheDir());
    UiTrace::install(app);
    QQmlApplicationEngine engine;
    engine.setNetworkAccessManagerFactory(&thumbnails);
    engine.addImageProvider(QStringLiteral("appicon"), new AppIconImageProvider);
    engine.addImageProvider(QStringLiteral("exeicon"), new ExeIconImageProvider);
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
                qCInfo(lcStartup) << "first frame after" << startup.elapsed() << "ms";
                window->setProperty("startedUp", true);
                AppLog::setScale(window->effectiveDevicePixelRatio());
                services.startAfterFirstFrame();
                QTimer::singleShot(0, window, &AppLog::prune);
                if (!instance.listen())
                    qCWarning(lcStartup) << "can't listen for other copies of the app starting";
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

        TestHooks::start(window, services);
    }

    return app.exec();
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

    // Set before the app object exists, so the state dir already resolves for the log.
    QCoreApplication::setApplicationName(QStringLiteral("lattis"));
    QCoreApplication::setApplicationVersion(QStringLiteral(LATTIS_VERSION));
    // Before the log: opening it makes the new state folder, and the old one is only moved where
    // there is none. The move's lines are logged once the log is open.
    QStringList moved;
    if (qEnvironmentVariableIsEmpty("LATTIS_DATA"))
        moved = OldName::move(OldName::folders(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation)));
    // Before install(), which makes this run's file. A restart is started by the app itself, and its old copy may not have written its last line yet.
    const QString crashedLog = Restart::waits(arguments) ? QString() : AppLog::lastRunCrashed();
    AppLog::install();

    // run() returns once everything it made is destroyed, so their messages come before the last line.
    const int code = run(argc, argv, startup, arguments, moved, crashedLog);
    AppLog::finish(code);
    return code;
}
