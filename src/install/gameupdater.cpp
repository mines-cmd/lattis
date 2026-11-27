#include "installjobs.h"
#include "appupdate.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QtConcurrent>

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

bool Installer::updatingGame(const QString &gameId) const
{
    const auto it = m_jobs.constFind(gameKey(gameId));
    return it != m_jobs.cend() && it->kind == Kind::Update
           && (it->state == State::Downloading || it->state == State::Extracting || it->state == State::Installing);
}

Installer::ReleaseTarget Installer::targetOf(const GameTarget &game)
{
    ReleaseTarget target;
    target.id = gameKey(game.id);
    target.name = game.title;
    target.release = game.source;
    target.assets = ReleaseSources::withoutZsync(game.asset);
    target.prereleases = game.prereleases;
    target.game = true;
    target.gameId = game.id;
    target.file = game.file;
    return target;
}

QList<Installer::GameTarget> Installer::gameTargets() const
{
    QList<GameTarget> games = m_setup.games ? m_setup.games() : QList<GameTarget>();
    for (auto it = m_gameOverrides.cbegin(); it != m_gameOverrides.cend(); ++it) {
        const auto same = [&](const GameTarget &g) { return g.id == it.key(); };
        if (const auto found = std::find_if(games.begin(), games.end(), same); found != games.end())
            *found = it.value();
        else
            games.append(it.value());
    }
    return games;
}

void Installer::setGameSource(const QString &gameId, const QString &file, const QString &title, const QString &source,
                              const QString &asset, bool prereleases)
{
    m_gameOverrides.insert(gameId, {gameId, title, file, source.trimmed(), ReleaseSources::withoutZsync(asset),
                                    prereleases});
}

void Installer::checkGameWith(const QString &gameId, const QString &file, const QString &title, const QString &source,
                              const QString &asset, bool prereleases)
{
    const QString key = gameKey(gameId);
    if (busy(key))
        return;
    setGameSource(gameId, file, title, source, asset, prereleases);
    m_updates.remove(key);
    m_upToDate.remove(key);
    m_matched.remove(key);
    const ReleaseTarget target = targetOf(m_gameOverrides.value(gameId));
    startJob(target, Kind::Check);
    if (!QFileInfo(file).isFile()) {
        fail(key, tr("The AppImage file isn't there"));
        return;
    }
    begin(target);
}

void Installer::forgetGameSource(const QString &gameId)
{
    const QString key = gameKey(gameId);
    const auto it = m_gameOverrides.find(gameId);
    if (it == m_gameOverrides.end() || busy(key))
        return;
    const GameTarget typed = it.value();
    m_gameOverrides.erase(it);
    const QList<GameTarget> saved = m_setup.games ? m_setup.games() : QList<GameTarget>();
    const auto same = [&](const GameTarget &g) {
        return g.id == gameId && g.source == typed.source && g.asset == typed.asset && g.prereleases == typed.prereleases;
    };
    if (std::none_of(saved.cbegin(), saved.cend(), same)) {
        m_updates.remove(key);
        m_upToDate.remove(key);
        m_matched.remove(key);
        m_jobs.remove(key);
    }
    rebuild();
}

std::optional<Installer::GameTarget> Installer::findGame(const QString &gameId) const
{
    const QList<GameTarget> games = gameTargets();
    for (const GameTarget &game : games)
        if (game.id == gameId)
            return game;
    return std::nullopt;
}

QString Installer::gameBlocker(const GameTarget &game) const
{
    const QFileInfo file(game.file);
    if (!file.isFile())
        return tr("The AppImage file isn't there");
    if (!QFileInfo(file.absolutePath()).isWritable())
        return tr("%1 can't be written to").arg(QDir::toNativeSeparators(file.absolutePath()));
    QString applications;
    if (m_setup.locations) {
        const InstallLocations where = m_setup.locations();
        applications = where.xdgDirs.contains(QStringLiteral("data"))
                           ? where.xdgDirs.value(QStringLiteral("data")) + QStringLiteral("/applications")
                           : where.home + QStringLiteral("/.local/share/applications");
    }
    if (const QString manager = AppUpdates::managedBy(game.file, applications); !manager.isEmpty())
        return tr("%1 manages this AppImage; update it there").arg(manager);
    return {};
}

void Installer::updateGameFile(const GameTarget &game)
{
    const ReleaseTarget target = targetOf(game);
    startJob(target, Kind::Update);
    if (const QString running = m_setup.gameRunningTitle ? m_setup.gameRunningTitle(game.id) : QString();
        !running.isEmpty()) {
        fail(target.id, tr("Close %1 first").arg(running));
        return;
    }
    if (const QString blocker = gameBlocker(game); !blocker.isEmpty()) {
        fail(target.id, blocker);
        return;
    }
    m_jobs[target.id].oldFile = game.file;
    begin(target);
}

void Installer::checkedGame(const ReleaseTarget &target)
{
    const Job job = m_jobs.value(target.id);
    const ReleaseAsset &asset = job.asset;
    const QFileInfo file(target.file);
    const GameUpdateRecord record = m_gameRecords.value(target.gameId);
    const bool known = record.file == file.absoluteFilePath() && record.size == file.size() && !record.sha256.isEmpty();
    if (known) {
        const bool newer = !asset.sha256.isEmpty() ? record.sha256 != asset.sha256
                                                    : record.assetId != asset.id || record.assetDate != asset.date;
        gameCheckDone(target, newer);
        return;
    }
    // Nothing says which build is installed: its checksum is compared to the release's.
    if (asset.sha256.isEmpty()) {
        gameCheckDone(target, true);
        return;
    }
    const quint64 serial = job.serial;
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, target, serial] {
        const QString hash = watcher->result();
        watcher->deleteLater();
        const auto it = m_jobs.constFind(target.id);
        if (it == m_jobs.cend() || it->serial != serial || it->state != State::Checking)
            return;
        if (hash.isEmpty()) {
            fail(target.id, tr("Couldn't read %1").arg(QDir::toNativeSeparators(target.file)));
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
        saveGameRecord(target.gameId, record);
        gameCheckDone(target, !same);
    });
    watcher->setFuture(QtConcurrent::run(fileSha256, target.file));
}

void Installer::gameCheckDone(const ReleaseTarget &target, bool newer)
{
    const QString key = target.id;
    const Job job = m_jobs.value(key);
    if (newer) {
        m_updates.insert(key, {job.release, job.asset});
        m_upToDate.remove(key);
    } else {
        m_updates.remove(key);
        m_upToDate.insert(key);
    }
    m_jobs.remove(key);
    rebuild();
    askedDone(key, false);
}

void Installer::saveGameRecord(const QString &gameId, const GameUpdateRecord &record)
{
    GameUpdateRecords::Records records = GameUpdateRecords::read(GameUpdateRecords::path(m_setup.stateDir)).value;
    records.insert(gameId, record);
    QString error;
    if (!GameUpdateRecords::write(GameUpdateRecords::path(m_setup.stateDir), records, &error))
        qCWarning(lcInstall).noquote() << error;
    m_gameRecords = records;
}

void Installer::gameDownloadFinished(const QString &key, const AppImageDownload::Result &result)
{
    const auto it = m_jobs.find(key);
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
        fail(key, result.error);
        return;
    }

    const QString gameId = key.mid(gameKey({}).size());
    const QString name = it->emulatorName;
    const Release release = it->release;
    const QString oldFile = it->oldFile;
    GameUpdateRecord record;
    record.file = QFileInfo(result.path).absoluteFilePath();
    record.size = QFileInfo(result.path).size();
    record.sha256 = result.sha256;
    record.assetId = it->asset.id;
    record.assetDate = it->asset.date;
    record.tag = release.tag;
    record.checked = QDate::currentDate().toString(Qt::ISODate);
    m_jobs.erase(it);
    saveGameRecord(gameId, record);
    m_updates.remove(key);
    m_upToDate.insert(key);

    // The new file is in place and recorded; only now does the old one go.
    const QString old = result.replaced.isEmpty() ? oldFile : result.replaced;
    if (!old.isEmpty() && old != result.path)
        trashOld(old, !result.replaced.isEmpty());
    rebuild();
    if (m_setup.redetect)
        m_setup.redetect();
    emit emulatorUpdated(name, release.tag, release.notes);
}
