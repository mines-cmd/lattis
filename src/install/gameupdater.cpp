#include "gameupdater.h"
#include "runlogged.h"
#include "appupdate.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrent>

using State = InstallJobs::State;
using Kind = InstallJobs::Kind;

namespace {
QString fileSha256(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file))
        return {};
    return QString::fromLatin1(hash.result().toHex());
}
}

bool GameUpdater::updating(const QString &gameId) const
{
    const auto it = m_jobs.jobs.constFind(InstallJobs::gameKey(gameId));
    return it != m_jobs.jobs.cend() && it->kind == Kind::Update
           && (it->state == State::Downloading || it->state == State::Extracting || it->state == State::Installing);
}

InstallJobs::Target GameUpdater::targetOf(const InstallGameTarget &game)
{
    InstallJobs::Target target;
    target.id = InstallJobs::gameKey(game.id);
    target.name = game.title;
    target.release = game.source;
    target.assets = ReleaseSources::withoutZsync(game.asset);
    target.prereleases = game.prereleases;
    target.nightlies = true;
    target.game = true;
    target.gameId = game.id;
    target.file = game.file;
    return target;
}

QList<InstallGameTarget> GameUpdater::targets() const
{
    QList<InstallGameTarget> games = m_jobs.setup.games ? m_jobs.setup.games() : QList<InstallGameTarget>();
    for (auto it = m_overrides.cbegin(); it != m_overrides.cend(); ++it) {
        const auto same = [&](const InstallGameTarget &g) { return g.id == it.key(); };
        if (const auto found = std::find_if(games.begin(), games.end(), same); found != games.end())
            *found = it.value();
        else
            games.append(it.value());
    }
    return games;
}

void GameUpdater::setSource(const InstallGameTarget &typed)
{
    InstallGameTarget game = typed;
    game.source = typed.source.trimmed();
    game.asset = ReleaseSources::withoutZsync(typed.asset);
    m_overrides.insert(game.id, game);
}

void GameUpdater::checkWith(const InstallGameTarget &typed)
{
    const QString key = InstallJobs::gameKey(typed.id);
    if (m_jobs.busy(key))
        return;
    setSource(typed);
    m_jobs.updates.remove(key);
    m_jobs.upToDate.remove(key);
    m_jobs.matched.remove(key);
    const InstallJobs::Target target = targetOf(m_overrides.value(typed.id));
    m_jobs.start(target, Kind::Check);
    if (!QFileInfo(typed.file).isFile()) {
        m_jobs.fail(key, tr("The file isn't there"));
        return;
    }
    m_lookup.begin(target);
}

void GameUpdater::forgetSource(const QString &gameId)
{
    const QString key = InstallJobs::gameKey(gameId);
    const auto it = m_overrides.find(gameId);
    if (it == m_overrides.end() || m_jobs.busy(key))
        return;
    const InstallGameTarget typed = it.value();
    m_overrides.erase(it);
    const QList<InstallGameTarget> saved
        = m_jobs.setup.games ? m_jobs.setup.games() : QList<InstallGameTarget>();
    const auto same = [&](const InstallGameTarget &g) {
        return g.id == gameId && g.source == typed.source && g.asset == typed.asset && g.prereleases == typed.prereleases;
    };
    if (std::none_of(saved.cbegin(), saved.cend(), same)) {
        m_jobs.updates.remove(key);
        m_jobs.upToDate.remove(key);
        m_jobs.matched.remove(key);
        m_jobs.jobs.remove(key);
    }
    m_jobs.events.rebuild();
}

std::optional<InstallGameTarget> GameUpdater::find(const QString &gameId) const
{
    const QList<InstallGameTarget> games = targets();
    for (const InstallGameTarget &game : games)
        if (game.id == gameId)
            return game;
    return std::nullopt;
}

QString GameUpdater::blocker(const InstallGameTarget &game) const
{
    const QFileInfo file(game.file);
    if (!file.isFile())
        return tr("The file isn't there");
    if (!QFileInfo(file.absolutePath()).isWritable())
        return tr("%1 can't be written to").arg(QDir::toNativeSeparators(file.absolutePath()));
    QString applications;
    if (m_jobs.setup.locations) {
        const InstallLocations where = m_jobs.setup.locations();
        applications = where.xdgDirs.contains(QStringLiteral("data"))
                           ? where.xdgDirs.value(QStringLiteral("data")) + QStringLiteral("/applications")
                           : where.home + QStringLiteral("/.local/share/applications");
    }
    if (const QString manager = AppUpdates::managedBy(game.file, applications); !manager.isEmpty())
        return tr("%1 manages this AppImage; update it there").arg(manager);
    return {};
}

void GameUpdater::check(const QString &key)
{
    const QList<InstallGameTarget> games = targets();
    for (const InstallGameTarget &game : games) {
        const QString own = InstallJobs::gameKey(game.id);
        if ((!key.isEmpty() && own != key) || game.source.isEmpty() || game.asset.isEmpty()
            || !QFileInfo(game.file).isFile() || m_jobs.busy(own))
            continue;
        // A job left in the list has failed; the quiet check leaves alone that, and a game whose Properties card is open.
        if (key.isEmpty() && (m_jobs.jobs.contains(own) || m_overrides.contains(game.id)))
            continue;
        const InstallJobs::Target target = targetOf(game);
        m_jobs.start(target, Kind::Check).quiet = key.isEmpty();
        m_lookup.begin(target);
    }
}

void GameUpdater::update(const QString &key)
{
    const auto game = find(key.mid(InstallJobs::gameKey({}).size()));
    if (!game || m_jobs.busy(key))
        return;
    const InstallJobs::Target target = targetOf(*game);
    m_jobs.start(target, Kind::Update);
    if (const QString running = m_jobs.setup.gameRunningTitle ? m_jobs.setup.gameRunningTitle(game->id) : QString();
        !running.isEmpty()) {
        m_jobs.fail(target.id, tr("Close %1 first").arg(running));
        return;
    }
    if (const QString reason = blocker(*game); !reason.isEmpty()) {
        m_jobs.fail(target.id, reason);
        return;
    }
    m_jobs.jobs[target.id].oldFile = game->file;
    m_lookup.begin(target);
}

void GameUpdater::checked(const InstallJobs::Target &target)
{
    const InstallJobs::Job job = m_jobs.jobs.value(target.id);
    const ReleaseAsset &asset = job.asset;
    const QFileInfo file(target.file);
    const GameUpdateRecord record = m_jobs.gameRecords.value(target.gameId);
    const bool known = record.file == file.absoluteFilePath() && record.size == file.size() && !record.sha256.isEmpty();
    if (known) {
        const bool newer = !asset.sha256.isEmpty() ? record.sha256 != asset.sha256
                                                    : record.assetId != asset.id || record.assetDate != asset.date;
        m_jobs.checkDone(target.id, newer);
        return;
    }
    // Nothing says which build is installed: its checksum is compared to the release's.
    if (asset.sha256.isEmpty()) {
        m_jobs.checkDone(target.id, true);
        return;
    }
    const quint64 serial = job.serial;
    auto *watcher = new QFutureWatcher<QString>(m_jobs.owner);
    QObject::connect(watcher, &QFutureWatcher<QString>::finished, m_jobs.owner, [this, watcher, target, serial] {
        const QString hash = watcher->result();
        watcher->deleteLater();
        const auto it = m_jobs.jobs.constFind(target.id);
        if (it == m_jobs.jobs.cend() || it->serial != serial || it->state != State::Checking)
            return;
        if (hash.isEmpty()) {
            m_jobs.fail(target.id, tr("Couldn't read %1").arg(QDir::toNativeSeparators(target.file)));
            return;
        }
        const ReleaseAsset &asset = it->asset;
        const QFileInfo file(target.file);
        GameUpdateRecord record;
        record.file = file.absoluteFilePath();
        record.size = file.size();
        record.sha256 = hash;
        const bool same = hash == asset.sha256;
        if (same) {
            record.tag = it->release.tag;
            record.assetId = asset.id;
            record.assetDate = asset.date;
        }
        record.checked = QDate::currentDate().toString(Qt::ISODate);
        record.skipped = m_jobs.gameRecords.value(target.gameId).skipped;
        m_jobs.saveGameRecord(target.gameId, record);
        m_jobs.checkDone(target.id, !same);
    });
    watcher->setFuture(runLogged(fileSha256, target.file));
}

void GameUpdater::installed(const QString &key, const InstallJobs::Job &job, const AppImageDownload::Result &result)
{
    const QString gameId = key.mid(InstallJobs::gameKey({}).size());
    GameUpdateRecord record;
    record.file = QFileInfo(result.path).absoluteFilePath();
    record.size = QFileInfo(result.path).size();
    record.sha256 = result.sha256;
    record.assetId = job.asset.id;
    record.assetDate = job.asset.date;
    record.tag = job.release.tag;
    record.checked = QDate::currentDate().toString(Qt::ISODate);
    m_jobs.saveGameRecord(gameId, record);
    m_jobs.updates.remove(key);
    m_jobs.upToDate.insert(key);

    // The new file is in place and recorded; only now does the old one go.
    const QString old = result.replaced.isEmpty() ? job.oldFile : result.replaced;
    if (!old.isEmpty() && old != result.path)
        m_jobs.trashOld(old, !result.replaced.isEmpty());
    m_jobs.events.rebuild();
    if (m_jobs.setup.redetect)
        m_jobs.setup.redetect();
    m_jobs.events.updated(job.emulatorName, job.release.tag, job.release.notes, key);
}
