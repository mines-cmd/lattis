#include "scheduledbackups.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTimer>

namespace {
constexpr int kWaitingDays = 3;
}

ScheduledBackups::ScheduledBackups(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_setup(setup)
{
    s_instance = this;
    const auto attempts = Schedule::readAttempts(Schedule::attemptsFile(setup.stateDir, setup.dataDirKey));
    for (auto it = attempts.cbegin(); it != attempts.cend(); ++it) {
        if (!it->error.isEmpty())
            m_failure.insert(it.key(), it->error);
    }
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_timer.start(m_setup.checkEveryMs);
        check();
    });
    // Quitting doesn't wait for a running backup: its temporary file is removed, and it runs again at the next start.
    if (auto *app = QCoreApplication::instance()) {
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            m_quitting = true;
            m_timer.stop();
            if (!m_running.isEmpty() && m_host)
                m_host->cancel();
        });
    }
}

Schedule::Settings ScheduledBackups::settingsIn(const QString &dataDir)
{
    static QStringList logged;
    QFile file(dataDir + QStringLiteral("/settings.toml"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const Parsed<BackupPlan::Settings> parsed = BackupPlan::parseSettings(file.readAll(), QStringLiteral("settings.toml"));
    if (parsed.warnings != logged) {
        logged = parsed.warnings;
        for (const QString &warning : parsed.warnings)
            qCWarning(lcBackup).noquote() << warning;
    }
    return parsed.value.schedule;
}

ScheduledBackups::~ScheduledBackups()
{
    if (s_instance == this)
        s_instance = nullptr;
}

void ScheduledBackups::start()
{
    m_timer.start(m_setup.firstCheckMs);
}

QString ScheduledBackups::title(const QString &kind) const
{
    return kind == Backup::kLibrary ? tr("Scheduled library backup failed") : tr("Scheduled saves backup failed");
}

QVariantList ScheduledBackups::failures() const
{
    QVariantList out;
    for (const QString &kind : {Backup::kLibrary, Backup::kSaves}) {
        if (m_failedNow.contains(kind)) {
            out.append(QVariantMap{{QStringLiteral("key"), QStringLiteral("failed:") + kind},
                                   {QStringLiteral("kind"), kind},
                                   {QStringLiteral("title"), title(kind)},
                                   {QStringLiteral("detail"), m_failure.value(kind)},
                                   {QStringLiteral("retry"), true}});
        }
        if (m_folderItem.contains(kind)) {
            const QString folder = m_folderItem.value(kind);
            out.append(QVariantMap{
                {QStringLiteral("key"), QStringLiteral("folder:") + kind},
                {QStringLiteral("kind"), kind},
                {QStringLiteral("title"),
                 kind == Backup::kLibrary ? tr("Library backups are waiting for %1").arg(folder)
                                          : tr("Saves backups are waiting for %1").arg(folder)},
                {QStringLiteral("detail"), tr("Plug the drive in, or pick another folder.")},
                {QStringLiteral("retry"), false}});
        }
    }
    return out;
}

QString ScheduledBackups::problem(const QString &kind) const
{
    const QString why = m_failure.value(kind);
    return why.isEmpty() ? QString() : tr("Scheduled backup failed: %1").arg(why);
}

QString ScheduledBackups::nextText(const QString &kind) const
{
    const Schedule::Settings settings = m_setup.settings();
    const int days = settings.days(kind);
    if (days <= 0)
        return {};
    const QDateTime now = m_setup.now();
    const QDateTime last = Backup::readLast(Backup::lastFile(m_setup.stateDir, m_setup.dataDirKey)).value(kind).time;
    if (Schedule::due(last, days, now)) {
        if (const QString why = m_waiting.value(kind); !why.isEmpty())
            return why;
        return m_checked ? tr("next within the hour") : tr("Next at the next start");
    }
    const qint64 hours = now.secsTo(last.addDays(days)) / 3600;
    if (hours >= 48)
        return tr("next in %n day(s)", "", int((hours + 23) / 24));
    return hours >= 24 ? tr("next tomorrow") : tr("next today");
}

void ScheduledBackups::setWaiting(const QString &kind, const QString &why)
{
    if (m_waiting.value(kind) == why)
        return;
    if (why.isEmpty())
        m_waiting.remove(kind);
    else
        m_waiting.insert(kind, why);
    emit changed();
}

QString ScheduledBackups::folderOf(const Schedule::Settings &settings) const
{
    return settings.folder.isEmpty() ? Schedule::defaultFolder(m_setup.home) : settings.folder;
}

void ScheduledBackups::check()
{
    m_tried.clear();
    step();
}

void ScheduledBackups::retry(const QString &kind)
{
    m_tried.remove(kind);
    step();
}

void ScheduledBackups::gamesChanged()
{
    if (!m_setup.runningGames || m_setup.runningGames().isEmpty())
        check();
}

void ScheduledBackups::step()
{
    if (m_quitting || !m_running.isEmpty())
        return;
    m_checked = true;
    const Schedule::Settings settings = m_setup.settings();
    const QDateTime now = m_setup.now();
    const auto last = Backup::readLast(Backup::lastFile(m_setup.stateDir, m_setup.dataDirKey));
    const QString folder = folderOf(settings);
    const bool isDefault = settings.folder.isEmpty();

    QString next;
    bool itemsChanged = false;
    for (const QString &kind : {Backup::kLibrary, Backup::kSaves}) {
        const int days = settings.days(kind);
        const QDateTime when = last.value(kind).time;
        if (days <= 0 || !Schedule::due(when, days, now)) {
            setWaiting(kind, {});
            m_folderSince.remove(kind);
            itemsChanged |= m_folderItem.remove(kind) > 0;
            continue;
        }
        if (m_tried.contains(kind))
            continue;
        if (next.isEmpty())
            next = kind;
    }
    if (itemsChanged)
        emit failuresChanged();
    if (next.isEmpty())
        return;

    // Library first: a kind due after it waits for the next step, which its end runs.
    const QString kind = next;
    if (m_setup.onboarding && m_setup.onboarding()) {
        setWaiting(kind, {});
        return;
    }
    if (m_setup.runningGames && !m_setup.runningGames().isEmpty()) {
        setWaiting(kind, tr("Waiting for the game to close"));
        return;
    }
    Host *host = m_host ? m_host : (m_setup.host ? m_setup.host() : nullptr);
    if (!host)
        return;
    if (!m_host) {
        m_host = host;
        connect(m_host, &Host::finished, this, &ScheduledBackups::onFinished);
    }
    if (m_host->busy()) {
        setWaiting(kind, tr("Waiting for another backup to finish"));
        return;
    }

    if (!QFileInfo(folder).isDir()) {
        if (isDefault && QFileInfo::exists(m_setup.home)) {
            QDir().mkpath(folder);
        } else {
            setWaiting(kind, tr("Folder not found, waiting for it"));
            // Overdue for 3 days, counted from when it was due, or from when the app first saw the folder missing.
            const QDateTime since = last.value(kind).time.isValid()
                ? last.value(kind).time.addDays(settings.days(kind))
                : m_folderSince.value(kind, now);
            m_folderSince.insert(kind, since);
            if (since.secsTo(now) >= kWaitingDays * 24 * 3600 && m_folderItem.value(kind) != folder) {
                m_folderItem.insert(kind, folder);
                emit failuresChanged();
            }
            return;
        }
    }
    if (m_folderItem.remove(kind) > 0)
        emit failuresChanged();
    m_folderSince.remove(kind);
    if (const QString problem = Schedule::folderProblem(folder, m_setup.dataDir,
                                                        m_setup.autoFolder ? m_setup.autoFolder() : QString());
        !problem.isEmpty()) {
        m_tried.insert(kind);
        fail(kind, problem);
        return step();
    }

    setWaiting(kind, {});
    m_tried.insert(kind);
    const QString path = QDir(folder).filePath(BackupPlan::fileName(kind, now.date()));
    if (const QString error = m_host->start(kind, path); !error.isEmpty()) {
        fail(kind, error);
        return step();
    }
    m_running = kind;
    emit changed();
}

void ScheduledBackups::fail(const QString &kind, const QString &error)
{
    qCWarning(lcBackup).noquote() << "Scheduled" << kind << "backup failed:" << error;
    m_failure.insert(kind, error);
    m_failedNow.insert(kind);
    QString saveError;
    Schedule::writeAttempt(Schedule::attemptsFile(m_setup.stateDir, m_setup.dataDirKey), kind, {m_setup.now(), error}, &saveError);
    emit failuresChanged();
    emit changed();
}

void ScheduledBackups::onFinished(const QString &kind, const QString &path, const QString &error, bool scheduled)
{
    if (!scheduled || kind != m_running) {
        // A backup by hand moves the next scheduled one.
        if (!scheduled)
            emit changed();
        return;
    }
    m_running.clear();
    if (m_quitting)
        return;
    if (!error.isEmpty()) {
        fail(kind, error);
        step();
        return;
    }
    const QString list = Schedule::listFile(m_setup.stateDir, m_setup.dataDirKey);
    QString listError;
    if (!Schedule::record(list, {path, kind, m_setup.now()}, &listError))
        qCWarning(lcBackup).noquote() << "Couldn't list the scheduled backup:" << listError;
    const Schedule::Settings settings = m_setup.settings();
    if (const QString pruned = Schedule::prune(list, kind, settings.keep, m_setup.trash); !pruned.isEmpty())
        qCWarning(lcBackup).noquote() << "Couldn't trash old scheduled backups:" << pruned;
    const bool hadFailure = m_failedNow.remove(kind);
    m_failure.remove(kind);
    QString saveError;
    Schedule::writeAttempt(Schedule::attemptsFile(m_setup.stateDir, m_setup.dataDirKey), kind, {m_setup.now(), {}}, &saveError);
    if (hadFailure)
        emit failuresChanged();
    emit changed();
    step();
}
