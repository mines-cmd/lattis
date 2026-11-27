#include "flatpakroute.h"

#include <QDate>

using State = InstallJobs::State;
using Kind = InstallJobs::Kind;

void FlatpakRoute::begin(const EmulatorDef &emulator, Kind kind, const QString &appId)
{
    const QString id = emulator.id;
    if (!FlatpakInstall::validId(appId)) {
        m_jobs.fail(id, tr("%1 has no Flatpak").arg(emulator.name));
        return;
    }
    if (m_program.isEmpty()) {
        m_jobs.fail(id, tr("Flatpak isn't installed on this system"));
        return;
    }
    InstallJobs::Job &job = m_jobs.jobs[id];
    job.state = kind == Kind::Uninstall ? State::Removing : State::Installing;
    job.progress = -1;
    job.appId = appId;
    const QList<QStringList> steps = kind == Kind::Uninstall ? QList<QStringList>{FlatpakInstall::uninstallStep(appId)}
                                                             : FlatpakInstall::installSteps(appId);
    auto *run = new FlatpakJob(m_program, steps,
                               m_jobs.setup.environment ? m_jobs.setup.environment() : QStringList(), m_jobs.owner);
    job.flatpak = run;
    QObject::connect(run, &FlatpakJob::finished, m_jobs.owner,
                     [this, id](const FlatpakJob::Result &result) { finished(id, result); });
    m_jobs.events.rebuild();
    run->start();
}

void FlatpakRoute::finished(const QString &id, const FlatpakJob::Result &result)
{
    const auto it = m_jobs.jobs.find(id);
    if (it == m_jobs.jobs.end())
        return;
    if (it->flatpak)
        it->flatpak->deleteLater();
    if (result.cancelled) {
        m_jobs.jobs.erase(it);
        m_jobs.events.rebuild();
        return;
    }
    if (!result.ok) {
        m_jobs.fail(id, result.error);
        return;
    }
    const bool removed = it->kind == Kind::Uninstall;
    const QString appId = it->appId;
    m_jobs.jobs.erase(it);
    if (removed) {
        m_jobs.updates.remove(id);
        m_jobs.upToDate.remove(id);
        m_jobs.saveRecord(id, nullptr);
    } else {
        InstallRecord record;
        record.route = QStringLiteral("flatpak");
        record.file = appId;
        record.installed = QDate::currentDate().toString(Qt::ISODate);
        m_jobs.saveRecord(id, &record);
        m_jobs.updates.remove(id);
    }
    m_jobs.events.rebuild();
    if (m_jobs.setup.redetect)
        m_jobs.setup.redetect();
}
