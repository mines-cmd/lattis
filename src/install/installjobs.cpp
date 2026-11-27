#include "installjobs.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace {
constexpr qint64 FixtureAssetSize = 2 * 1024 * 1024;
constexpr int FixtureSteps = 40;
}

bool Installer::busy(const QString &id) const
{
    const auto it = m_jobs.constFind(id);
    return it != m_jobs.cend() && it->state != State::Failed;
}

Installer::Job &Installer::startJob(const ReleaseTarget &target, Kind kind)
{
    Job job;
    job.serial = ++m_serial;
    job.kind = kind;
    job.emulatorName = target.name;
    return m_jobs.insert(target.id, job).value();
}

void Installer::useFixtureAsset(ReleaseAsset *asset) const
{
    const QString given = QDir(m_fixturesDir).filePath(asset->name);
    if (QFileInfo::exists(given)) {
        asset->url = QUrl::fromLocalFile(given);
        return;
    }
    // No canned file: a script that sleeps, which has no checksum to match.
    const QString folder = QDir(m_setup.cacheDir).filePath(QStringLiteral("install-fixtures"));
    QDir().mkpath(folder);
    const QString path = QDir(folder).filePath(asset->name);
    const qint64 size = asset->size > 0 ? qMin(asset->size, FixtureAssetSize) : FixtureAssetSize;
    QByteArray bytes = "#!/bin/sh\nsleep 600\n";
    while (bytes.size() < size)
        bytes += QByteArray(63, '#') + '\n';
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        file.write(bytes);
    asset->url = QUrl::fromLocalFile(path);
    asset->size = bytes.size();
    asset->sha256.clear();
}

void Installer::download(const ReleaseTarget &emulator)
{
    const QString id = emulator.id;
    Job &job = m_jobs[id];
    const bool fixtures = !m_fixturesDir.isEmpty();
    if (fixtures)
        useFixtureAsset(&job.asset);
    const bool updating = job.kind == Kind::Update;
    const InstallLocations where = m_setup.locations();
    job.folder = updating ? QFileInfo(job.oldFile).absolutePath()
                          : AppImageInstall::targetFolder(where.applicationsDirs, where.home);
    job.state = State::Downloading;
    job.progress = -1;

    auto *transfer = new AppImageDownload(Http::manager(), job.asset, emulator.inside, job.folder, this);
    job.download = transfer;
    transfer->setReplace(updating);
    // Only Install anyway, or a fixture's made-up file, goes without one.
    transfer->setRequireChecksum(!job.allowUnchecked && !(fixtures && job.asset.sha256.isEmpty()));
    // The same path keeps the game's program, Steam shortcuts and menu entries working.
    if (emulator.game)
        transfer->setTargetName(QFileInfo(emulator.file).fileName());
    if (fixtures) {
        transfer->setRelaxed(true);
        if (m_fixtureTickMs > 0)
            transfer->setPace(qMax<qint64>(1, job.asset.size / FixtureSteps), m_fixtureTickMs);
    }
    connect(transfer, &AppImageDownload::progress, this, [this, id](qint64 done, qint64 total) {
        const auto it = m_jobs.find(id);
        if (it == m_jobs.end())
            return;
        it->progress = total > 0 ? double(done) / double(total) : -1;
        changed();
    });
    connect(transfer, &AppImageDownload::stageChanged, this, [this, id, transfer] {
        const auto it = m_jobs.find(id);
        if (it == m_jobs.end())
            return;
        switch (transfer->stage()) {
        case AppImageDownload::Stage::Downloading: it->state = State::Downloading; break;
        case AppImageDownload::Stage::Extracting: it->state = State::Extracting; break;
        case AppImageDownload::Stage::Installing: it->state = State::Installing; break;
        }
        it->progress = -1;
        rebuild();
    });
    const bool game = emulator.game;
    connect(transfer, &AppImageDownload::finished, this, [this, id, game](const AppImageDownload::Result &result) {
        if (game)
            gameDownloadFinished(id, result);
        else
            downloadFinished(id, result);
    });
    rebuild();
    transfer->start();
}

QString Installer::trashFile(const QString &path)
{
    QString error;
    if (!m_setup.trash)
        return tr("there is no trash to use");
    if (!m_setup.trash(path, &error))
        return error.isEmpty() ? tr("the trash refused it") : error;
    return {};
}

void Installer::trashOld(const QString &old, bool aside)
{
    const QString problem = AppImageInstall::trashOld(old, aside, m_setup.trash);
    if (problem.isEmpty())
        return;
    qCWarning(lcInstall).noquote() << problem;
    emit message(problem);
}

void Installer::fail(const QString &id, const QString &error)
{
    const auto it = m_jobs.find(id);
    if (it == m_jobs.end())
        return;
    qCWarning(lcInstall).noquote() << id << error;
    if (it->quiet) {
        const bool check = it->kind == Kind::Check;
        m_jobs.erase(it);
        rebuild();
        if (check)
            askedDone(id, true);
        return;
    }
    it->state = State::Failed;
    it->progress = -1;
    it->error = error;
    it->reply.clear();
    rebuild();
}
