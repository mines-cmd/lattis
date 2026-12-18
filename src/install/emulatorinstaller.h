#pragma once

#include "flatpakroute.h"
#include "releaselookup.h"

// See docs/code/install.md.

// Installing, updating, checking and uninstalling emulators.
class EmulatorInstaller
{
    Q_DECLARE_TR_FUNCTIONS(Installer)

public:
    EmulatorInstaller(InstallJobs &jobs, ReleaseLookup &lookup, FlatpakRoute &flatpak)
        : m_jobs(jobs), m_lookup(lookup), m_flatpak(flatpak)
    {
    }

    void install(const QString &id, const QString &route);
    void update(const QString &id);
    void uninstall(const QString &id);
    // One emulator's update, or (no id) that of every AppImage Lattis installed, quietly.
    void check(const QString &id);
    // Sets an installed emulator's channel; a change drops the found update and checks again.
    void setChannel(const QString &id, bool prereleases, bool nightlies);
    // A check job has its release.
    void checked(const InstallJobs::Target &target);
    // An install's or update's AppImage is in place.
    void installed(const QString &id, const InstallJobs::Job &job, const AppImageDownload::Result &result);

private:
    InstallJobs::Target targetOf(const EmulatorDef &emulator) const;
    QList<EmulatorDef> definitions() const;
    std::optional<InstallRecord> installedByApp(const QString &id) const;
    QString gameRunning(const EmulatorDef &emulator) const;
    void removeAppImage(const EmulatorDef &emulator, const InstallRecord &record);

    InstallJobs &m_jobs;
    ReleaseLookup &m_lookup;
    FlatpakRoute &m_flatpak;
};
