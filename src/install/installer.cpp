#include "installer.h"
#include "installjobs.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QNetworkReply>

Q_LOGGING_CATEGORY(lcInstall, "launcher.install")

Installer::Setup Installer::s_setup;

namespace {
constexpr int DayMs = 24 * 60 * 60 * 1000;
}

Installer *Installer::instance()
{
    static Installer *installer = [] {
        auto *i = new Installer(s_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(i, QJSEngine::CppOwnership);
        return i;
    }();
    return installer;
}

namespace {
Installer *s_made = nullptr;
}

bool Installer::gameUpdating(const QString &gameId)
{
    return s_made && s_made->updatingGame(gameId);
}

Installer::Installer(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_setup(setup)
    , m_fixturesDir(qEnvironmentVariable("LATTIS_INSTALL_FIXTURES"))
{
    s_made = this;
    m_changed.setSingleShot(true);
    m_changed.setInterval(80);
    connect(&m_changed, &QTimer::timeout, this, &Installer::rebuild);
    if (auto *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            const QStringList ids = m_jobs.keys();
            for (const QString &id : ids)
                cancel(id);
        });
    }
    m_daily.setSingleShot(true);
    connect(&m_daily, &QTimer::timeout, this, [this] {
        if (m_autoCheck && m_autoCheck())
            checkUpdates();
        m_daily.start(DayMs);
    });
    refresh();
}

Installer::~Installer()
{
    if (s_made == this)
        s_made = nullptr;
}

void Installer::startDailyCheck(std::function<bool()> autoCheck, int delayMs)
{
    m_autoCheck = std::move(autoCheck);
    m_daily.start(delayMs);
}

void Installer::refresh()
{
    m_flatpakProgram = FlatpakInstall::program();
    m_records = InstallRecords::read(InstallRecords::path(m_setup.stateDir)).value;
    m_gameRecords = GameUpdateRecords::read(GameUpdateRecords::path(m_setup.stateDir)).value;
    rebuild();
}

void Installer::changed()
{
    if (!m_changed.isActive())
        m_changed.start();
}

QString Installer::sourceFromText(const QString &text)
{
    return ReleaseSources::fromUrl(text);
}

void Installer::update(const QString &id)
{
    if (id.startsWith(gameKey({}))) {
        const auto game = findGame(id.mid(gameKey({}).size()));
        if (game && !busy(id))
            updateGameFile(*game);
        return;
    }
    const QList<EmulatorDef> defs = m_setup.emulators ? m_setup.emulators() : QList<EmulatorDef>();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || busy(id))
        return;
    const auto record = installedByApp(id);
    startJob(targetOf(*def), Kind::Update);
    if (!record || record->route != QLatin1String("appimage")) {
        fail(id, tr("%1 wasn't installed as an AppImage by Lattis, so it can't be updated here").arg(def->name));
        return;
    }
    if (const QString game = gameRunning(*def); !game.isEmpty()) {
        fail(id, tr("Close %1 first").arg(game));
        return;
    }
    m_jobs[id].oldFile = record->file;
    begin(targetOf(*def));
}

void Installer::checkUpdates(const QString &id)
{
    const QList<EmulatorDef> defs = m_setup.emulators ? m_setup.emulators() : QList<EmulatorDef>();
    if (id.isEmpty() || id.startsWith(gameKey({}))) {
        const QList<GameTarget> games = gameTargets();
        for (const GameTarget &game : games) {
            if ((!id.isEmpty() && gameKey(game.id) != id) || game.source.isEmpty() || game.asset.isEmpty()
                || !QFileInfo(game.file).isFile() || busy(gameKey(game.id)))
                continue;
            // A job left in m_jobs has failed; the quiet check leaves alone that, and a game whose Properties card is open.
            if (id.isEmpty() && (m_jobs.contains(gameKey(game.id)) || m_gameOverrides.contains(game.id)))
                continue;
            const ReleaseTarget target = targetOf(game);
            startJob(target, Kind::Check).quiet = id.isEmpty();
            begin(target);
        }
        if (!id.isEmpty())
            return;
    }
    const QStringList ids = id.isEmpty() ? m_records.keys() : QStringList{id};
    for (const QString &target : ids) {
        const EmulatorDef *def = Emulators::find(defs, target);
        if (!def || def->release.isEmpty() || def->releaseAsset.isEmpty() || busy(target))
            continue;
        const auto record = installedByApp(target);
        if (!record || record->route != QLatin1String("appimage"))
            continue;
        startJob(targetOf(*def), Kind::Check).quiet = id.isEmpty();
        begin(targetOf(*def));
    }
}

void Installer::retry(const QString &id)
{
    const auto it = m_jobs.constFind(id);
    if (it == m_jobs.cend() || it->state != State::Failed)
        return;
    const Kind kind = it->kind;
    const QString route = it->route;
    switch (kind) {
    case Kind::Install: install(id, route); break;
    case Kind::Update: update(id); break;
    case Kind::Check: checkUpdates(id); break;
    case Kind::Uninstall: uninstall(id); break;
    }
}

void Installer::cancel(const QString &id)
{
    const auto it = m_jobs.find(id);
    if (it == m_jobs.end())
        return;
    if (it->state == State::Failed || it->state == State::Idle) {
        m_jobs.erase(it);
        rebuild();
        return;
    }
    if (it->flatpak) {
        it->flatpak->cancel();
        return;
    }
    if (it->state == State::Checking) {
        if (it->reply)
            it->reply->abort();
        m_jobs.erase(it);
        rebuild();
        return;
    }
    if (it->download)
        it->download->cancel();
}
