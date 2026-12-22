#include "emulatorinstaller.h"
#include "problems.h"
#include "desktopentry.h"

#include <QDate>
#include <QFile>
#include <QFileInfo>

using Kind = InstallJobs::Kind;

std::optional<InstallRecord> EmulatorInstaller::installedByApp(const QString &id) const
{
    const auto it = m_jobs.records.constFind(id);
    if (it == m_jobs.records.cend() || !InstallRecords::stillThere(*it, m_jobs.userFlatpaks()))
        return std::nullopt;
    return *it;
}

InstallJobs::Target EmulatorInstaller::targetOf(const EmulatorDef &emulator) const
{
    InstallJobs::Target target;
    target.id = emulator.id;
    target.name = emulator.name;
    target.release = emulator.release;
    target.assets = emulator.releaseAsset;
    const auto record = m_jobs.records.constFind(emulator.id);
    const InstallRecords::Channel channel = InstallRecords::channelOf(
        record == m_jobs.records.cend() ? nullptr : &*record, emulator.releasePrereleases);
    target.prereleases = channel.prereleases;
    target.nightlies = channel.nightlies;
    target.inside = emulator.releaseInside;
    return target;
}

QList<EmulatorDef> EmulatorInstaller::definitions() const
{
    return m_jobs.setup.emulators ? m_jobs.setup.emulators() : QList<EmulatorDef>();
}

QString EmulatorInstaller::gameRunning(const EmulatorDef &emulator) const
{
    return m_jobs.setup.runningGame ? m_jobs.setup.runningGame(emulator.name) : QString();
}

void EmulatorInstaller::install(const QString &id, const QString &route)
{
    const QList<EmulatorDef> defs = definitions();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || m_jobs.busy(id))
        return;
    m_jobs.start(targetOf(*def), Kind::Install).route = route;
    if (route == QLatin1String("appimage"))
        m_lookup.begin(targetOf(*def));
    else if (route == QLatin1String("flatpak"))
        m_flatpak.begin(*def, Kind::Install, def->flatpak);
    else
        m_jobs.fail(id, tr("%1 can't be installed that way").arg(def->name));
}

void EmulatorInstaller::update(const QString &id)
{
    const QList<EmulatorDef> defs = definitions();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || m_jobs.busy(id))
        return;
    const auto record = installedByApp(id);
    m_jobs.start(targetOf(*def), Kind::Update);
    if (!record || record->route != QLatin1String("appimage")) {
        m_jobs.fail(id, tr("%1 wasn't installed as an AppImage by Lattis, so it can't be updated here").arg(def->name));
        return;
    }
    if (const QString game = gameRunning(*def); !game.isEmpty()) {
        m_jobs.fail(id, tr("Close %1 first").arg(game));
        return;
    }
    m_jobs.jobs[id].oldFile = record->file;
    m_lookup.begin(targetOf(*def));
}

void EmulatorInstaller::uninstall(const QString &id)
{
    const QList<EmulatorDef> defs = definitions();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || m_jobs.busy(id))
        return;
    const auto record = installedByApp(id);
    m_jobs.start(targetOf(*def), Kind::Uninstall);
    if (!record) {
        m_jobs.fail(id, tr("%1 wasn't installed by Lattis, so it can't be uninstalled here").arg(def->name));
        return;
    }
    if (const QString game = gameRunning(*def); !game.isEmpty()) {
        m_jobs.fail(id, tr("Close %1 first").arg(game));
        return;
    }
    if (record->route == QLatin1String("flatpak"))
        m_flatpak.begin(*def, Kind::Uninstall, record->file);
    else
        removeAppImage(*def, *record);
}

void EmulatorInstaller::check(const QString &id)
{
    const QList<EmulatorDef> defs = definitions();
    const QStringList ids = id.isEmpty() ? m_jobs.records.keys() : QStringList{id};
    for (const QString &target : ids) {
        const EmulatorDef *def = Emulators::find(defs, target);
        if (!def || def->release.isEmpty() || def->releaseAsset.isEmpty() || m_jobs.busy(target))
            continue;
        const auto record = installedByApp(target);
        if (!record || record->route != QLatin1String("appimage"))
            continue;
        m_jobs.start(targetOf(*def), Kind::Check).quiet = id.isEmpty();
        m_lookup.begin(targetOf(*def));
    }
}

void EmulatorInstaller::setChannel(const QString &id, bool prereleases, bool nightlies)
{
    const QList<EmulatorDef> defs = definitions();
    const EmulatorDef *def = Emulators::find(defs, id);
    const auto record = installedByApp(id);
    if (!def || !record || record->route != QLatin1String("appimage"))
        return;
    InstallRecord changed = *record;
    changed.prereleases = prereleases;
    changed.nightlies = nightlies;
    if (changed == *record)
        return;
    m_jobs.saveRecord(id, &changed);
    // The answer cached for this source is the other channel's.
    m_lookup.forgetCached(def->release);
    if (const auto job = m_jobs.jobs.constFind(id); job != m_jobs.jobs.cend() && job->kind == Kind::Check)
        m_jobs.cancel(id);
    m_jobs.updates.remove(id);
    m_jobs.upToDate.remove(id);
    m_jobs.saveUpdates();
    m_jobs.events.rebuild();
    check(id);
}

void EmulatorInstaller::checked(const InstallJobs::Target &target)
{
    const QString id = target.id;
    const InstallRecord record = m_jobs.records.value(id);
    const ReleaseAsset asset = m_jobs.jobs.value(id).asset;
    // A rolling tag (DuckStation's) never changes, so the file decides, not the tag.
    const bool newer = !record.sha256.isEmpty() && !asset.sha256.isEmpty()
                           ? record.sha256 != asset.sha256
                           : record.assetId != asset.id || record.assetDate != asset.date;
    m_jobs.checkDone(id, newer);
}

void EmulatorInstaller::installed(const QString &id, const InstallJobs::Job &job,
                                  const AppImageDownload::Result &result)
{
    const bool updated = job.kind == Kind::Update;
    InstallRecord record;
    if (const auto previous = m_jobs.records.constFind(id); previous != m_jobs.records.cend()) {
        record.prereleases = previous->prereleases;
        record.nightlies = previous->nightlies;
    }
    record.route = QStringLiteral("appimage");
    record.file = result.path;
    record.tag = job.release.tag;
    record.prerelease = job.release.prerelease;
    record.sha256 = job.asset.sha256;
    record.assetId = job.asset.id;
    record.assetDate = job.asset.date;
    record.installed = QDate::currentDate().toString(Qt::ISODate);

    QString menuProblem;
    const DesktopEntry::Made menu = DesktopEntry::make(
        id, result.path,
        m_jobs.fixturesDir.isEmpty() ? m_jobs.setup.locations().xdgDirs.value(QStringLiteral("data")) : QString(),
        &menuProblem);
    if (!menuProblem.isEmpty())
        qCWarning(lcInstall).noquote() << "no menu entry for" << result.path << menuProblem;
    Problems::report(QStringLiteral("install"), result.path,
                     menuProblem.isEmpty() ? QString() : tr("No menu entry for %1: %2").arg(result.path, menuProblem));
    record.desktop = menu.desktop;
    record.icon = menu.icon;
    if (const auto previous = m_jobs.records.constFind(id);
        previous != m_jobs.records.cend() && previous->icon != record.icon && !previous->icon.isEmpty())
        QFile::remove(previous->icon);
    m_jobs.saveRecord(id, &record);
    m_jobs.upToDate.insert(id);

    // The new file is in place and recorded; only now does the old one go.
    if (updated) {
        m_jobs.updates.remove(id);
        const QString old = result.replaced.isEmpty() ? job.oldFile : result.replaced;
        if (!old.isEmpty() && old != result.path)
            m_jobs.trashOld(old, !result.replaced.isEmpty());
    }
    m_jobs.events.rebuild();
    if (m_jobs.setup.redetect)
        m_jobs.setup.redetect();
    if (updated)
        m_jobs.events.updated(job.emulatorName, job.release.tag, job.release.notes, id);
}

void EmulatorInstaller::removeAppImage(const EmulatorDef &emulator, const InstallRecord &record)
{
    if (const QString problem = m_jobs.trashFile(record.file); !problem.isEmpty()) {
        m_jobs.fail(emulator.id,
                    tr("Couldn't move %1 to the trash: %2").arg(QFileInfo(record.file).fileName(), problem));
        return;
    }
    DesktopEntry::remove({record.desktop, record.icon});
    m_jobs.jobs.remove(emulator.id);
    m_jobs.updates.remove(emulator.id);
    m_jobs.upToDate.remove(emulator.id);
    m_jobs.saveRecord(emulator.id, nullptr);
    m_jobs.events.rebuild();
    if (m_jobs.setup.redetect)
        m_jobs.setup.redetect();
}
