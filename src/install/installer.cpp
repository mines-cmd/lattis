#include "installer.h"

#include "atomicwrite.h"
#include "problems.h"
#include "tomlsection.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJSEngine>

#include <algorithm>

Installer::Setup Installer::s_setup;

namespace {
constexpr int DayMs = 24 * 60 * 60 * 1000;
constexpr qint64 FreshSeconds = 6 * 60 * 60;
}

QString Installer::lastCheckPath() const
{
    return m_jobs.setup.stateDir + QStringLiteral("/update-check.toml");
}

qint64 Installer::secondsSinceCheck() const
{
    QFile file(lastCheckPath());
    if (!file.open(QIODevice::ReadOnly))
        return -1;
    try {
        const toml::table table = toml::parse(std::string_view(file.readAll().constData()));
        if (const auto *text = table["last_check"].as_string()) {
            const QDateTime last = QDateTime::fromString(toQString(text->get()), Qt::ISODate);
            if (last.isValid())
                return last.secsTo(QDateTime::currentDateTimeUtc());
        }
    } catch (const toml::parse_error &) {
    }
    return -1;
}

void Installer::saveLastCheck()
{
    QDir().mkpath(m_jobs.setup.stateDir);
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    Problems::saved(QStringLiteral("install"), lastCheckPath(),
                    writeAtomically(lastCheckPath(), QStringLiteral("last_check = \"%1\"\n").arg(now).toUtf8()));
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
    return s_made && s_made->m_gameUpdater.updating(gameId);
}

bool Installer::anyBusy()
{
    if (!s_made)
        return false;
    const auto &jobs = s_made->m_jobs.jobs;
    return std::any_of(jobs.cbegin(), jobs.cend(), [](const InstallJobs::Job &j) {
        // A check only reads the network; it writes nothing into the data dir.
        return j.state == InstallJobs::State::Downloading || j.state == InstallJobs::State::Extracting
            || j.state == InstallJobs::State::Installing || j.state == InstallJobs::State::Removing;
    });
}

Installer::Installer(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_jobs(setup, this)
    , m_lookup(m_jobs)
    , m_flatpak(m_jobs)
    , m_emulatorInstaller(m_jobs, m_lookup, m_flatpak)
    , m_gameUpdater(m_jobs, m_lookup)
{
    s_made = this;
    m_jobs.events = {.rebuild = [this] { rebuild(); },
                     .changed = [this] { changed(); },
                     .checkEnded = [this](const QString &id, bool failed) { m_lookup.ended(id, failed); },
                     .message = [this](const QString &text) { emit message(text); },
                     .updated = [this](const QString &name, const QString &version, const QString &notes,
                                       const QString &id) { emit emulatorUpdated(name, version, notes, id); }};
    m_lookup.events = {.check =
                           [this](const InstallJobs::Target &target) {
                               if (target.game)
                                   m_gameUpdater.checked(target);
                               else
                                   m_emulatorInstaller.checked(target);
                           },
                       .download = [this](const InstallJobs::Target &target) { download(target); },
                       .allChecked =
                           [this](int checked, int failed) {
                               if (checked > failed)
                                   saveLastCheck();
                               emit updatesChecked(checked, failed);
                           }};
    m_changed.setSingleShot(true);
    m_changed.setInterval(80);
    connect(&m_changed, &QTimer::timeout, this, &Installer::rebuild);
    if (auto *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            const QStringList ids = m_jobs.jobs.keys();
            for (const QString &id : ids)
                cancel(id);
        });
    }
    m_daily.setSingleShot(true);
    connect(&m_daily, &QTimer::timeout, this, [this] {
        qint64 wait = DayMs / 1000;
        if (m_autoCheck && m_autoCheck()) {
            const qint64 age = secondsSinceCheck();
            if (age < 0 || age >= FreshSeconds)
                checkUpdatesAsked();
            else
                wait = qMax<qint64>(wait - age, FreshSeconds);
        }
        m_daily.start(int(wait * 1000));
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
    m_flatpak.findProgram();
    m_jobs.readRecords();
    rebuild();
}

void Installer::changed()
{
    if (!m_changed.isActive())
        m_changed.start();
}

void Installer::rebuild()
{
    InstallerRows::Rows rows = InstallerRows::build(m_jobs, m_gameUpdater.targets(), m_flatpak.available());
    if (rows.emulators != m_emulators || rows.games != m_gameRows) {
        m_emulators = rows.emulators;
        m_updateList = rows.updates;
        m_gameRows = rows.games;
        m_skippedList = rows.skipped;
        emit emulatorsChanged();
    }
    m_jobs.saveUpdates();
}

void Installer::download(const InstallJobs::Target &target)
{
    m_jobs.download(target, [this, id = target.id, game = target.game](const InstallJobs::Job &job,
                                                                       const AppImageDownload::Result &result) {
        if (game)
            m_gameUpdater.installed(id, job, result);
        else
            m_emulatorInstaller.installed(id, job, result);
    });
}

QString Installer::sourceFromText(const QString &text)
{
    return ReleaseSources::fromUrl(text);
}

void Installer::install(const QString &id, const QString &route)
{
    m_emulatorInstaller.install(id, route);
}

void Installer::update(const QString &id)
{
    if (id.startsWith(gameKey({})))
        m_gameUpdater.update(id);
    else
        m_emulatorInstaller.update(id);
}

void Installer::uninstall(const QString &id)
{
    m_emulatorInstaller.uninstall(id);
}

void Installer::skipUpdate(const QString &id)
{
    const auto update = m_jobs.updates.constFind(id);
    if (update == m_jobs.updates.cend())
        return;
    setSkipped(id, InstallerRows::versionOf(*update));
}

void Installer::unskipUpdate(const QString &id)
{
    setSkipped(id, QString());
}

void Installer::setSkipped(const QString &id, const QString &version)
{
    if (id.startsWith(gameKey({}))) {
        const QString gameId = id.mid(gameKey({}).size());
        GameUpdateRecord record = m_jobs.gameRecords.value(gameId);
        if (record.skipped == version)
            return;
        record.skipped = version;
        m_jobs.saveGameRecord(gameId, record);
    } else {
        const auto found = m_jobs.records.constFind(id);
        if (found == m_jobs.records.cend() || found->skipped == version)
            return;
        InstallRecord record = *found;
        record.skipped = version;
        m_jobs.saveRecord(id, &record);
    }
    rebuild();
}

void Installer::setChannel(const QString &id, bool prereleases, bool nightlies)
{
    m_emulatorInstaller.setChannel(id, prereleases, nightlies);
}

void Installer::checkUpdates(const QString &id)
{
    if (id.isEmpty() || id.startsWith(gameKey({}))) {
        m_gameUpdater.check(id);
        if (!id.isEmpty())
            return;
    }
    m_emulatorInstaller.check(id);
}

int Installer::checkUpdatesAsked()
{
    m_lookup.forgetAsked();
    checkUpdates();
    return m_lookup.askAboutRunning();
}

void Installer::setGameSource(const QString &gameId, const QString &file, const QString &title, const QString &source,
                              const QString &asset, bool prereleases, bool manager)
{
    m_gameUpdater.setSource({gameId, title, file, source, asset, prereleases, manager});
}

void Installer::checkGameWith(const QString &gameId, const QString &file, const QString &title, const QString &source,
                              const QString &asset, bool prereleases, bool manager)
{
    m_gameUpdater.checkWith({gameId, title, file, source, asset, prereleases, manager});
}

void Installer::forgetGameSource(const QString &gameId)
{
    m_gameUpdater.forgetSource(gameId);
}

void Installer::retry(const QString &id)
{
    const auto it = m_jobs.jobs.constFind(id);
    if (it == m_jobs.jobs.cend() || it->state != InstallJobs::State::Failed)
        return;
    const InstallJobs::Kind kind = it->kind;
    const QString route = it->route;
    switch (kind) {
    case InstallJobs::Kind::Install: install(id, route); break;
    case InstallJobs::Kind::Update: update(id); break;
    case InstallJobs::Kind::Check: checkUpdates(id); break;
    case InstallJobs::Kind::Uninstall: uninstall(id); break;
    }
}

void Installer::installAnyway(const QString &id)
{
    m_lookup.installAnyway(id);
}

void Installer::cancel(const QString &id)
{
    m_jobs.cancel(id);
}
