#include "installjobs.h"

#include "http.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>

Q_LOGGING_CATEGORY(lcInstall, "lattis.install")

namespace {
constexpr qint64 FixtureAssetSize = 2 * 1024 * 1024;
constexpr int FixtureSteps = 40;
}

InstallJobs::InstallJobs(const InstallSetup &setup, QObject *owner)
    : setup(setup)
    , owner(owner)
    , fixturesDir(qEnvironmentVariable("LATTIS_INSTALL_FIXTURES"))
{
}

bool InstallJobs::busy(const QString &id) const
{
    const auto it = jobs.constFind(id);
    return it != jobs.cend() && it->state != State::Failed;
}

InstallJobs::Job &InstallJobs::start(const Target &target, Kind kind)
{
    Job job;
    job.serial = ++m_serial;
    job.kind = kind;
    job.emulatorName = target.name;
    return jobs.insert(target.id, job).value();
}

void InstallJobs::useFixtureAsset(ReleaseAsset *asset) const
{
    const QString given = QDir(fixturesDir).filePath(asset->name);
    if (QFileInfo::exists(given)) {
        asset->url = QUrl::fromLocalFile(given);
        return;
    }
    // No canned file: a script that sleeps, which has no checksum to match.
    const QString folder = QDir(setup.cacheDir).filePath(QStringLiteral("install-fixtures"));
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

void InstallJobs::download(const Target &target,
                           std::function<void(const Job &, const AppImageDownload::Result &)> installed)
{
    const QString id = target.id;
    Job &job = jobs[id];
    const bool fixtures = !fixturesDir.isEmpty();
    if (fixtures)
        useFixtureAsset(&job.asset);
    const bool updating = job.kind == Kind::Update;
    const InstallLocations where = setup.locations();
    job.folder = updating ? QFileInfo(job.oldFile).absolutePath()
                          : AppImageInstall::targetFolder(where.applicationsDirs, where.home);
    job.state = State::Downloading;
    job.progress = -1;

    auto *transfer = new AppImageDownload(Http::manager(), job.asset, target.inside, job.folder, owner);
    job.download = transfer;
    transfer->setReplace(updating);
    // Only Install anyway, or a fixture's made-up file, goes without one.
    transfer->setRequireChecksum(!job.allowUnchecked && !(fixtures && job.asset.sha256.isEmpty()));
    // The same path keeps the game's program, Steam shortcuts and menu entries working.
    if (target.game)
        transfer->setTargetName(QFileInfo(target.file).fileName());
    if (fixtures) {
        transfer->setRelaxed(true);
        if (fixtureTickMs > 0)
            transfer->setPace(qMax<qint64>(1, job.asset.size / FixtureSteps), fixtureTickMs);
    }
    QObject::connect(transfer, &AppImageDownload::progress, owner, [this, id](qint64 done, qint64 total) {
        const auto it = jobs.find(id);
        if (it == jobs.end())
            return;
        it->progress = total > 0 ? double(done) / double(total) : -1;
        events.changed();
    });
    QObject::connect(transfer, &AppImageDownload::stageChanged, owner, [this, id, transfer] {
        const auto it = jobs.find(id);
        if (it == jobs.end())
            return;
        switch (transfer->stage()) {
        case AppImageDownload::Stage::Downloading: it->state = State::Downloading; break;
        case AppImageDownload::Stage::Extracting: it->state = State::Extracting; break;
        case AppImageDownload::Stage::Installing: it->state = State::Installing; break;
        }
        it->progress = -1;
        events.rebuild();
    });
    QObject::connect(transfer, &AppImageDownload::finished, owner,
                     [this, id, installed = std::move(installed)](const AppImageDownload::Result &result) {
        const auto it = jobs.find(id);
        if (it == jobs.end())
            return;
        if (it->download)
            it->download->deleteLater();
        if (result.cancelled) {
            jobs.erase(it);
            events.changed();
            return;
        }
        if (!result.ok) {
            fail(id, result.error);
            return;
        }
        installed(jobs.take(id), result);
    });
    events.rebuild();
    transfer->start();
}

void InstallJobs::checkDone(const QString &id, bool newer)
{
    const Job job = jobs.value(id);
    if (newer) {
        updates.insert(id, {job.release, job.asset});
        upToDate.remove(id);
    } else {
        updates.remove(id);
        upToDate.insert(id);
    }
    jobs.remove(id);
    events.rebuild();
    events.checkEnded(id, false);
}

void InstallJobs::readRecords()
{
    records = InstallRecords::read(InstallRecords::path(setup.stateDir)).value;
    gameRecords = GameUpdateRecords::read(GameUpdateRecords::path(setup.stateDir)).value;
    const FoundUpdateRecords::Records found = FoundUpdateRecords::read(FoundUpdateRecords::path(setup.stateDir)).value;
    for (auto it = found.cbegin(); it != found.cend(); ++it) {
        const FoundUpdateRecord &f = it.value();
        const bool game = it.key().startsWith(gameKey({}));
        const QString installedAsset = game ? gameRecords.value(it.key().mid(gameKey({}).size())).assetId
                                            : records.value(it.key()).assetId;
        if (!f.assetId.isEmpty() && f.assetId == installedAsset)
            continue;
        ReleaseAsset asset{f.assetId, f.assetName, QUrl(f.assetUrl), f.size, f.sha256, f.assetDate};
        Release release{f.tag, f.date, f.notes, f.prerelease, {asset}, f.url};
        updates.insert(it.key(), {release, asset});
    }
    savedUpdates = updates;
}

void InstallJobs::saveUpdates()
{
    if (updates == savedUpdates)
        return;
    FoundUpdateRecords::Records found;
    for (auto it = updates.cbegin(); it != updates.cend(); ++it) {
        const Release &r = it->release;
        const ReleaseAsset &a = it->asset;
        found.insert(it.key(), {r.tag, r.date, r.notes, r.prerelease, a.id, a.name, a.url.toString(), a.size, a.sha256, a.date, r.url});
    }
    QString error;
    if (!FoundUpdateRecords::write(FoundUpdateRecords::path(setup.stateDir), found, &error))
        qCWarning(lcInstall).noquote() << error;
    savedUpdates = updates;
}

void InstallJobs::saveRecord(const QString &id, const InstallRecord *record)
{
    InstallRecords::Records written = InstallRecords::read(InstallRecords::path(setup.stateDir)).value;
    if (record)
        written.insert(id, *record);
    else
        written.remove(id);
    QString error;
    if (!InstallRecords::write(InstallRecords::path(setup.stateDir), written, &error))
        qCWarning(lcInstall).noquote() << error;
    records = written;
}

void InstallJobs::saveGameRecord(const QString &gameId, const GameUpdateRecord &record)
{
    GameUpdateRecords::Records written = GameUpdateRecords::read(GameUpdateRecords::path(setup.stateDir)).value;
    if (record == GameUpdateRecord())
        written.remove(gameId);
    else
        written.insert(gameId, record);
    QString error;
    if (!GameUpdateRecords::write(GameUpdateRecords::path(setup.stateDir), written, &error))
        qCWarning(lcInstall).noquote() << error;
    gameRecords = written;
}

QSet<QString> InstallJobs::userFlatpaks() const
{
    const InstallLocations where = setup.locations ? setup.locations() : InstallLocations();
    return where.flatpakDirs.isEmpty() ? QSet<QString>() : Emulators::installedFlatpaks({where.flatpakDirs.first()});
}

QString InstallJobs::trashFile(const QString &path) const
{
    QString error;
    if (!setup.trash)
        return tr("there is no trash to use");
    if (!setup.trash(path, &error))
        return error.isEmpty() ? tr("the trash refused it") : error;
    return {};
}

void InstallJobs::trashOld(const QString &old, bool aside)
{
    const QString problem = AppImageInstall::trashOld(old, aside, setup.trash);
    if (problem.isEmpty())
        return;
    qCWarning(lcInstall).noquote() << problem;
    events.message(problem);
}

void InstallJobs::fail(const QString &id, const QString &error)
{
    const auto it = jobs.find(id);
    if (it == jobs.end())
        return;
    qCWarning(lcInstall).noquote() << id << error;
    if (it->quiet) {
        const bool check = it->kind == Kind::Check;
        jobs.erase(it);
        events.rebuild();
        if (check)
            events.checkEnded(id, true);
        return;
    }
    it->state = State::Failed;
    it->progress = -1;
    it->error = error;
    it->reply.clear();
    events.rebuild();
}

void InstallJobs::cancel(const QString &id)
{
    const auto it = jobs.find(id);
    if (it == jobs.end())
        return;
    if (it->state == State::Failed || it->state == State::Idle) {
        jobs.erase(it);
        events.rebuild();
        return;
    }
    if (it->flatpak) {
        it->flatpak->cancel();
        return;
    }
    if (it->state == State::Checking) {
        if (it->reply)
            it->reply->abort();
        jobs.erase(it);
        events.rebuild();
        return;
    }
    if (it->download)
        it->download->cancel();
}
