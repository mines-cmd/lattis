#pragma once

#include "installjobs.h"

// See docs/code/install.md.

// Emulators installed and removed with flatpak.
class FlatpakRoute
{
    Q_DECLARE_TR_FUNCTIONS(Installer)

public:
    explicit FlatpakRoute(InstallJobs &jobs) : m_jobs(jobs) {}

    // Looks for the flatpak program again.
    void findProgram() { m_program = FlatpakInstall::program(); }
    bool available() const { return !m_program.isEmpty(); }

    // Runs the install or uninstall of the emulator's job.
    void begin(const EmulatorDef &emulator, InstallJobs::Kind kind, const QString &appId);

private:
    void finished(const QString &id, const FlatpakJob::Result &result);

    InstallJobs &m_jobs;
    QString m_program;
};
