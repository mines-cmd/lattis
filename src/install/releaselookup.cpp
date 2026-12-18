#include "releaselookup.h"

#include <QDir>
#include <QNetworkReply>

using State = InstallJobs::State;
using Kind = InstallJobs::Kind;

namespace {
QString releaseFileName(const QString &release)
{
    QString name = release;
    name.replace(u':', u'-').replace(u'/', u'-');
    return name + QStringLiteral(".json");
}
}

std::optional<ReleaseSource> ReleaseLookup::sourceOf(const QString &release, bool prereleases, QString *problem)
{
    auto source = ReleaseSources::parse(release, problem);
    if (source && source->host == ReleaseSource::Host::GitHub)
        source->prereleases = prereleases;
    return source;
}

void ReleaseLookup::forgetAsked()
{
    m_asked.clear();
}

int ReleaseLookup::askAboutRunning()
{
    // Includes a look already running, whose end counts too.
    for (auto it = m_jobs.jobs.cbegin(); it != m_jobs.jobs.cend(); ++it)
        if (it->kind == Kind::Check && it->quiet)
            m_asked.insert(it.key());
    m_askedTotal = m_asked.size();
    m_askedFailed = 0;
    return m_askedTotal;
}

void ReleaseLookup::ended(const QString &id, bool failed)
{
    if (!m_asked.remove(id))
        return;
    if (failed)
        ++m_askedFailed;
    if (m_asked.isEmpty())
        events.allChecked(m_askedTotal, m_askedFailed);
}

QString ReleaseLookup::cachedReleasePath(const QString &release) const
{
    return QDir(m_jobs.setup.cacheDir).filePath(QStringLiteral("releases/") + releaseFileName(release));
}

void ReleaseLookup::begin(const InstallJobs::Target &target)
{
    const QString id = target.id;
    InstallJobs::Job &job = m_jobs.jobs[id];
    QString problem;
    auto source = sourceOf(target.release, target.prereleases, &problem);
    if (target.release.isEmpty() || target.assets.isEmpty()) {
        m_jobs.fail(id, tr("%1 has no AppImage to download").arg(target.name));
        return;
    }
    if (!source) {
        m_jobs.fail(id, problem);
        return;
    }
    if (job.kind == Kind::Check) {
        // A skipped update must not hide the releases behind it; updating anyway still fetches it.
        source->skipVersion = target.game ? m_jobs.gameRecords.value(target.gameId).skipped
                                          : m_jobs.records.value(id).skipped;
    }
    job.state = State::Checking;
    job.progress = -1;
    const quint64 serial = job.serial;
    const Kind kind = job.kind;
    m_jobs.events.rebuild();

    ReleaseFetcher::Request request{.source = *source,
                                    .assets = target.assets,
                                    .cacheFile = cachedReleasePath(target.release),
                                    // Only the quiet looks reuse an answer; an install or update asks again for the newest.
                                    .useCache = kind == Kind::Check,
                                    .fixtureDelayMs = m_jobs.fixtureDelayMs,
                                    .timeoutMs = m_jobs.transferTimeoutMs};
    if (!m_jobs.fixturesDir.isEmpty()) {
        request.fixtureFile = QDir(m_jobs.fixturesDir).filePath(releaseFileName(target.release));
        request.fixtureMissing = tr("No canned release answer in %1").arg(request.fixtureFile);
    }
    const auto answered = [this, target, serial, request](const ReleaseFetcher::Answer &answer) {
        gotRelease(target, serial, request, answer);
    };
    if (QNetworkReply *reply = ReleaseFetcher::fetch(request, m_jobs.owner, answered))
        job.reply = reply;
}

void ReleaseLookup::gotRelease(const InstallJobs::Target &target, quint64 serial,
                               const ReleaseFetcher::Request &request, const ReleaseFetcher::Answer &answer)
{
    const auto it = m_jobs.jobs.find(target.id);
    if (it == m_jobs.jobs.end() || it->serial != serial || it->state != State::Checking)
        return;
    QString reason;
    const auto release = ReleaseFetcher::read(request, answer, &reason);
    if (!release) {
        m_jobs.fail(target.id, tr("Couldn't check the latest release: %1").arg(reason));
        return;
    }
    const ReleaseAsset *asset = ReleaseSources::pickAsset(*release, target.assets);
    if (!asset) {
        m_jobs.matched.insert(target.id, QString());
        m_jobs.fail(target.id,
                    tr("The latest release (%1) has no download named %2").arg(release->tag, target.assets));
        return;
    }
    it->release = *release;
    it->asset = *asset;
    it->target = target;
    m_jobs.matched.insert(target.id, asset->name);
    if (it->kind == Kind::Check) {
        events.check(target);
    } else if (asset->sha256.isEmpty() && !it->allowUnchecked) {
        m_jobs.fail(target.id, AppImageInstall::noChecksumText());
        if (const auto failed = m_jobs.jobs.find(target.id); failed != m_jobs.jobs.end()) {
            failed->unchecked = true;
            m_jobs.events.rebuild();
        }
    } else {
        events.download(target);
    }
}

void ReleaseLookup::installAnyway(const QString &id)
{
    const auto it = m_jobs.jobs.find(id);
    if (it == m_jobs.jobs.end() || it->state != State::Failed || !it->unchecked)
        return;
    it->unchecked = false;
    it->allowUnchecked = true;
    it->error.clear();
    events.download(it->target);
}
