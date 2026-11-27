#include "installjobs.h"

#include <QDate>

void Installer::beginFlatpak(const EmulatorDef &emulator, Kind kind, const QString &appId)
{
    const QString id = emulator.id;
    if (!FlatpakInstall::validId(appId)) {
        fail(id, tr("%1 has no Flatpak").arg(emulator.name));
        return;
    }
    if (m_flatpakProgram.isEmpty()) {
        fail(id, tr("Flatpak isn't installed on this system"));
        return;
    }
    Job &job = m_jobs[id];
    job.state = kind == Kind::Uninstall ? State::Removing : State::Installing;
    job.progress = -1;
    job.appId = appId;
    const QList<QStringList> steps = kind == Kind::Uninstall ? QList<QStringList>{FlatpakInstall::uninstallStep(appId)}
                                                             : FlatpakInstall::installSteps(appId);
    auto *run = new FlatpakJob(m_flatpakProgram, steps, m_setup.environment ? m_setup.environment() : QStringList(), this);
    job.flatpak = run;
    connect(run, &FlatpakJob::finished, this,
            [this, id](const FlatpakJob::Result &result) { flatpakFinished(id, result); });
    rebuild();
    run->start();
}

void Installer::flatpakFinished(const QString &id, const FlatpakJob::Result &result)
{
    const auto it = m_jobs.find(id);
    if (it == m_jobs.end())
        return;
    if (it->flatpak)
        it->flatpak->deleteLater();
    if (result.cancelled) {
        m_jobs.erase(it);
        rebuild();
        return;
    }
    if (!result.ok) {
        fail(id, result.error);
        return;
    }
    const bool removed = it->kind == Kind::Uninstall;
    const QString appId = it->appId;
    m_jobs.erase(it);
    if (removed) {
        m_updates.remove(id);
        m_upToDate.remove(id);
        saveRecord(id, nullptr);
    } else {
        InstallRecord record;
        record.route = QStringLiteral("flatpak");
        record.file = appId;
        record.installed = QDate::currentDate().toString(Qt::ISODate);
        saveRecord(id, &record);
        m_updates.remove(id);
    }
    rebuild();
    if (m_setup.redetect)
        m_setup.redetect();
}
