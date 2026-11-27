#include "installjobs.h"

#include <QDir>
#include <QNetworkReply>

namespace InstallerParts {
std::optional<ReleaseSource> sourceOf(const QString &release, bool prereleases, QString *problem)
{
    auto source = ReleaseSources::parse(release, problem);
    if (source && source->host == ReleaseSource::Host::GitHub)
        source->prereleases = prereleases;
    return source;
}
}
using namespace InstallerParts;

namespace {
QString releaseFileName(const QString &release)
{
    QString name = release;
    name.replace(u':', u'-').replace(u'/', u'-');
    return name + QStringLiteral(".json");
}
}

int Installer::checkUpdatesAsked()
{
    m_asked.clear();
    checkUpdates();
    // Includes a look already running, whose end counts too.
    for (auto it = m_jobs.cbegin(); it != m_jobs.cend(); ++it)
        if (it->kind == Kind::Check && it->quiet)
            m_asked.insert(it.key());
    m_askedTotal = m_asked.size();
    m_askedFailed = 0;
    return m_askedTotal;
}

void Installer::askedDone(const QString &id, bool failed)
{
    if (!m_asked.remove(id))
        return;
    if (failed)
        ++m_askedFailed;
    if (m_asked.isEmpty())
        emit updatesChecked(m_askedTotal, m_askedFailed);
}

QString Installer::cachedReleasePath(const QString &release) const
{
    return QDir(m_setup.cacheDir).filePath(QStringLiteral("releases/") + releaseFileName(release));
}

void Installer::begin(const ReleaseTarget &emulator)
{
    const QString id = emulator.id;
    Job &job = m_jobs[id];
    QString problem;
    const auto source = sourceOf(emulator.release, emulator.prereleases, &problem);
    if (emulator.release.isEmpty() || emulator.assets.isEmpty()) {
        fail(id, tr("%1 has no AppImage to download").arg(emulator.name));
        return;
    }
    if (!source) {
        fail(id, problem);
        return;
    }
    job.state = State::Checking;
    job.progress = -1;
    const quint64 serial = job.serial;
    const Kind kind = job.kind;
    rebuild();

    ReleaseFetcher::Request request{.source = *source,
                                    .assets = emulator.assets,
                                    .cacheFile = cachedReleasePath(emulator.release),
                                    // Only the quiet looks reuse an answer; an install or update asks again for the newest.
                                    .useCache = kind == Kind::Check,
                                    .fixtureDelayMs = m_fixtureDelayMs,
                                    .timeoutMs = m_transferTimeoutMs,
                                    .abortOnQuit = true};
    if (!m_fixturesDir.isEmpty()) {
        request.fixtureFile = QDir(m_fixturesDir).filePath(releaseFileName(emulator.release));
        request.fixtureMissing = tr("No canned release answer in %1").arg(request.fixtureFile);
    }
    const auto answered = [this, emulator, serial, request](const ReleaseFetcher::Answer &answer) {
        gotRelease(emulator, serial, request, answer);
    };
    if (QNetworkReply *reply = ReleaseFetcher::fetch(request, this, answered))
        job.reply = reply;
}

void Installer::gotRelease(const ReleaseTarget &emulator, quint64 serial, const ReleaseFetcher::Request &request,
                           const ReleaseFetcher::Answer &answer)
{
    const auto it = m_jobs.find(emulator.id);
    if (it == m_jobs.end() || it->serial != serial || it->state != State::Checking)
        return;
    QString reason;
    const auto release = ReleaseFetcher::read(request, answer, &reason);
    if (!release) {
        fail(emulator.id, tr("Couldn't check the latest release: %1").arg(reason));
        return;
    }
    const ReleaseAsset *asset = ReleaseSources::pickAsset(*release, emulator.assets);
    if (!asset) {
        m_matched.insert(emulator.id, QString());
        fail(emulator.id, tr("The latest release (%1) has no download named %2").arg(release->tag, emulator.assets));
        return;
    }
    it->release = *release;
    it->asset = *asset;
    it->target = emulator;
    m_matched.insert(emulator.id, asset->name);
    if (it->kind == Kind::Check) {
        checked(emulator);
    } else if (asset->sha256.isEmpty() && !it->allowUnchecked) {
        fail(emulator.id, AppImageInstall::noChecksumText());
        if (const auto failed = m_jobs.find(emulator.id); failed != m_jobs.end()) {
            failed->unchecked = true;
            rebuild();
        }
    } else {
        download(emulator);
    }
}

void Installer::installAnyway(const QString &id)
{
    const auto it = m_jobs.find(id);
    if (it == m_jobs.end() || it->state != State::Failed || !it->unchecked)
        return;
    it->unchecked = false;
    it->allowUnchecked = true;
    it->error.clear();
    download(it->target);
}
