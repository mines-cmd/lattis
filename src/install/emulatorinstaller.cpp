#include "installjobs.h"
#include "desktopentry.h"

#include <QDate>
#include <QFile>
#include <QFileInfo>

namespace InstallerParts {
QSet<QString> userFlatpaks(const Installer::Setup &setup)
{
    const InstallLocations where = setup.locations ? setup.locations() : InstallLocations();
    return where.flatpakDirs.isEmpty() ? QSet<QString>() : Emulators::installedFlatpaks({where.flatpakDirs.first()});
}
}
using namespace InstallerParts;

std::optional<InstallRecord> Installer::installedByApp(const QString &id) const
{
    const auto it = m_records.constFind(id);
    if (it == m_records.cend() || !InstallRecords::stillThere(*it, userFlatpaks(m_setup)))
        return std::nullopt;
    return *it;
}

Installer::ReleaseTarget Installer::targetOf(const EmulatorDef &emulator)
{
    ReleaseTarget target;
    target.id = emulator.id;
    target.name = emulator.name;
    target.release = emulator.release;
    target.assets = emulator.releaseAsset;
    target.prereleases = emulator.releasePrereleases;
    target.inside = emulator.releaseInside;
    return target;
}

QString Installer::gameRunning(const EmulatorDef &emulator) const
{
    return m_setup.runningGame ? m_setup.runningGame(emulator.name) : QString();
}

void Installer::install(const QString &id, const QString &route)
{
    const QList<EmulatorDef> defs = m_setup.emulators ? m_setup.emulators() : QList<EmulatorDef>();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || busy(id))
        return;
    startJob(targetOf(*def), Kind::Install).route = route;
    if (route == QLatin1String("appimage"))
        begin(targetOf(*def));
    else if (route == QLatin1String("flatpak"))
        beginFlatpak(*def, Kind::Install, def->flatpak);
    else
        fail(id, tr("%1 can't be installed that way").arg(def->name));
}

void Installer::uninstall(const QString &id)
{
    const QList<EmulatorDef> defs = m_setup.emulators ? m_setup.emulators() : QList<EmulatorDef>();
    const EmulatorDef *def = Emulators::find(defs, id);
    if (!def || busy(id))
        return;
    const auto record = installedByApp(id);
    startJob(targetOf(*def), Kind::Uninstall);
    if (!record) {
        fail(id, tr("%1 wasn't installed by Lattis, so it can't be uninstalled here").arg(def->name));
        return;
    }
    if (const QString game = gameRunning(*def); !game.isEmpty()) {
        fail(id, tr("Close %1 first").arg(game));
        return;
    }
    if (record->route == QLatin1String("flatpak"))
        beginFlatpak(*def, Kind::Uninstall, record->file);
    else
        removeAppImage(*def, *record);
}

void Installer::checked(const ReleaseTarget &emulator)
{
    if (emulator.game) {
        checkedGame(emulator);
        return;
    }
    const QString id = emulator.id;
    const Job job = m_jobs.value(id);
    const InstallRecord record = m_records.value(id);
    const ReleaseAsset &asset = job.asset;
    // A rolling tag (DuckStation's) never changes, so the file decides, not the tag.
    const bool newer = !record.sha256.isEmpty() && !asset.sha256.isEmpty()
                           ? record.sha256 != asset.sha256
                           : record.assetId != asset.id || record.assetDate != asset.date;
    if (newer) {
        m_updates.insert(id, {job.release, asset});
        m_upToDate.remove(id);
    } else {
        m_updates.remove(id);
        m_upToDate.insert(id);
    }
    m_jobs.remove(id);
    rebuild();
    askedDone(id, false);
}

void Installer::saveRecord(const QString &id, const InstallRecord *record)
{
    InstallRecords::Records records = InstallRecords::read(InstallRecords::path(m_setup.stateDir)).value;
    if (record)
        records.insert(id, *record);
    else
        records.remove(id);
    QString error;
    if (!InstallRecords::write(InstallRecords::path(m_setup.stateDir), records, &error))
        qCWarning(lcInstall).noquote() << error;
    m_records = records;
}

void Installer::downloadFinished(const QString &id, const AppImageDownload::Result &result)
{
    const auto it = m_jobs.find(id);
    if (it == m_jobs.end())
        return;
    if (it->download)
        it->download->deleteLater();
    if (result.cancelled) {
        m_jobs.erase(it);
        changed();
        return;
    }
    if (!result.ok) {
        fail(id, result.error);
        return;
    }

    const bool updated = it->kind == Kind::Update;
    const QString oldFile = it->oldFile;
    const QString updatedName = it->emulatorName;
    const Release updatedRelease = it->release;
    InstallRecord record;
    record.route = QStringLiteral("appimage");
    record.file = result.path;
    record.tag = it->release.tag;
    record.prerelease = it->release.prerelease;
    record.sha256 = it->asset.sha256;
    record.assetId = it->asset.id;
    record.assetDate = it->asset.date;
    record.installed = QDate::currentDate().toString(Qt::ISODate);
    m_jobs.erase(it);

    QString menuProblem;
    const DesktopEntry::Made menu =
        DesktopEntry::make(id, result.path,
                           m_fixturesDir.isEmpty() ? m_setup.locations().xdgDirs.value(QStringLiteral("data")) : QString(),
                           &menuProblem);
    if (!menuProblem.isEmpty())
        qCWarning(lcInstall).noquote() << "no menu entry for" << result.path << menuProblem;
    record.desktop = menu.desktop;
    record.icon = menu.icon;
    if (const auto previous = m_records.constFind(id); previous != m_records.cend() && previous->icon != record.icon
                                                      && !previous->icon.isEmpty())
        QFile::remove(previous->icon);
    saveRecord(id, &record);
    m_upToDate.insert(id);

    // The new file is in place and recorded; only now does the old one go.
    if (updated) {
        m_updates.remove(id);
        const QString old = result.replaced.isEmpty() ? oldFile : result.replaced;
        if (!old.isEmpty() && old != result.path)
            trashOld(old, !result.replaced.isEmpty());
    }
    rebuild();
    if (m_setup.redetect)
        m_setup.redetect();
    if (updated)
        emit emulatorUpdated(updatedName, updatedRelease.tag, updatedRelease.notes);
}

void Installer::removeAppImage(const EmulatorDef &emulator, const InstallRecord &record)
{
    if (const QString problem = trashFile(record.file); !problem.isEmpty()) {
        fail(emulator.id, tr("Couldn't move %1 to the trash: %2").arg(QFileInfo(record.file).fileName(), problem));
        return;
    }
    DesktopEntry::remove({record.desktop, record.icon});
    m_jobs.remove(emulator.id);
    m_updates.remove(emulator.id);
    m_upToDate.remove(emulator.id);
    saveRecord(emulator.id, nullptr);
    rebuild();
    if (m_setup.redetect)
        m_setup.redetect();
}
