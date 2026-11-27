#pragma once

#include "releaselookup.h"

// See docs/code/install.md.

// Checking and updating AppImage games.
class GameUpdater
{
    Q_DECLARE_TR_FUNCTIONS(Installer)

public:
    GameUpdater(InstallJobs &jobs, ReleaseLookup &lookup) : m_jobs(jobs), m_lookup(lookup) {}

    // The games with a release source: the saved ones, with what is typed in a Properties card standing in.
    QList<InstallGameTarget> targets() const;
    void setSource(const InstallGameTarget &typed);
    void checkWith(const InstallGameTarget &typed);
    void forgetSource(const QString &gameId);

    // The game with this job key, or (no key) every game with a release source, quietly.
    void check(const QString &key);
    void update(const QString &key);
    // True while the game's AppImage is being replaced.
    bool updating(const QString &gameId) const;
    // A check job has its release.
    void checked(const InstallJobs::Target &target);
    // An update's AppImage is in place.
    void installed(const QString &key, const InstallJobs::Job &job, const AppImageDownload::Result &result);

private:
    static InstallJobs::Target targetOf(const InstallGameTarget &game);
    std::optional<InstallGameTarget> find(const QString &gameId) const;
    // Why a game's AppImage can't be replaced (empty: it can).
    QString blocker(const InstallGameTarget &game) const;

    InstallJobs &m_jobs;
    ReleaseLookup &m_lookup;
    QHash<QString, InstallGameTarget> m_overrides;
};
