#pragma once

#include "installjobs.h"
#include "releasefetcher.h"

// See docs/code/install.md.

// A job's release: asked for (or answered from the cache or a fixture), its asset picked, and handed on to the check or
// the download. Also counts the quiet checks the user asked about.
class ReleaseLookup
{
    Q_DECLARE_TR_FUNCTIONS(Installer)

public:
    // All are set before the first job.
    struct Events
    {
        std::function<void(const InstallJobs::Target &target)> check; // a check job has its release
        std::function<void(const InstallJobs::Target &target)> download; // an install or update has its asset
        std::function<void(int checked, int failed)> allChecked;
    };

    explicit ReleaseLookup(InstallJobs &jobs) : m_jobs(jobs) {}

    static std::optional<ReleaseSource> sourceOf(const QString &release, bool prereleases, bool nightlies,
                                                   QString *problem = nullptr);

    // Starts the lookup of the target's job.
    void begin(const InstallJobs::Target &target);
    // Downloads the asset of a job that failed for want of a checksum, unverified, this once.
    void installAnyway(const QString &id);

    void forgetAsked();
    // Waits for every quiet check that is running now, and says how many.
    int askAboutRunning();
    void ended(const QString &id, bool failed);

    Events events;

    // Drops the answer kept for this source, which a changed channel makes the wrong one.
    void forgetCached(const QString &release) const;

private:
    void gotRelease(const InstallJobs::Target &target, quint64 serial, const ReleaseFetcher::Request &request,
                    const ReleaseFetcher::Answer &answer);
    QString cachedReleasePath(const QString &release) const;

    InstallJobs &m_jobs;
    // The jobs askAboutRunning() waits for, and how many of them failed.
    QSet<QString> m_asked;
    int m_askedTotal = 0;
    int m_askedFailed = 0;
};
