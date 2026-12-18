#include "librarycache.h"
#include "atomicwrite.h"
#include "apppaths.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDir>
#include <QFile>

namespace {
constexpr quint32 kMagic = 0x474c4c43;
constexpr QDataStream::Version kStreamVersion = QDataStream::Qt_6_8;
}

// Global and static: Qt's container streaming finds these by argument-dependent lookup.

static QDataStream &operator<<(QDataStream &s, const GameFile &g)
{
    return s << g.title << g.platform << g.description << qint32(g.year) << g.rating << g.tags << g.favorite << g.status
             << qint32(g.igdb) << qint32(g.steamgriddb) << qint32(g.playMinutes) << g.lastPlayed << g.added << g.fileDate << g.hidden << g.emulator << g.rom << qint32(g.romLine) << g.args << g.launchOptions << g.proton << g.skipSteamArt
             << g.exe << g.startDir << g.installDir << g.shortcut << g.installed << g.logoScale << g.logoPosition << g.logoOffsetX << g.logoOffsetY << g.logoScrim << g.logoScrimSide << g.logoScrimStrength << g.ratingSource << g.savePaths << g.savesGame << g.autoBackup << g.noSaves << g.mediaFolders << g.sameAs << g.unavailable << qint32(g.steamApp)
             << g.updateSource << g.updateAsset << g.updatePrereleases << g.prefixDir << g.prefixMade << g.runWith << qint32(g.steamMinutes) << g.flatpak << g.installer << g.installState;
}

static QDataStream &operator>>(QDataStream &s, GameFile &g)
{
    qint32 year = 0;
    qint32 minutes = 0;
    qint32 romLine = 0;
    qint32 igdb = -1;
    qint32 steamgriddb = -1;
    qint32 steamApp = -1;
    qint32 steamMinutes = -1;
    s >> g.title >> g.platform >> g.description >> year >> g.rating >> g.tags >> g.favorite >> g.status >> igdb
        >> steamgriddb >> minutes
        >> g.lastPlayed >> g.added >> g.fileDate >> g.hidden >> g.emulator >> g.rom >> romLine >> g.args >> g.launchOptions >> g.proton >> g.skipSteamArt
        >> g.exe >> g.startDir >> g.installDir >> g.shortcut >> g.installed >> g.logoScale >> g.logoPosition >> g.logoOffsetX >> g.logoOffsetY >> g.logoScrim >> g.logoScrimSide >> g.logoScrimStrength >> g.ratingSource >> g.savePaths >> g.savesGame >> g.autoBackup >> g.noSaves >> g.mediaFolders >> g.sameAs >> g.unavailable >> steamApp >> g.updateSource >> g.updateAsset
        >> g.updatePrereleases >> g.prefixDir >> g.prefixMade >> g.runWith >> steamMinutes >> g.flatpak >> g.installer >> g.installState;
    g.steamMinutes = steamMinutes;
    g.romLine = romLine;
    g.igdb = igdb;
    g.steamgriddb = steamgriddb;
    g.steamApp = steamApp;
    g.year = year;
    g.playMinutes = minutes;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const ModManager &m)
{
    return s << m.id << m.name << m.exe << m.startDir << m.launchOptions << m.games << m.prefix << m.prefixDir
             << m.proton << m.shortcut << m.inSteam << m.updateSource << m.updateAsset << m.updatePrereleases;
}

static QDataStream &operator>>(QDataStream &s, ModManager &m)
{
    return s >> m.id >> m.name >> m.exe >> m.startDir >> m.launchOptions >> m.games >> m.prefix >> m.prefixDir
        >> m.proton >> m.shortcut >> m.inSteam >> m.updateSource >> m.updateAsset >> m.updatePrereleases;
}

static QDataStream &operator<<(QDataStream &s, const Platform &p)
{
    return s << p.id << p.name << p.icon << p.color << p.emulators << p.romFolders << p.igdbPlatforms << p.inRail << p.autoBackup << qint32(p.line);
}

static QDataStream &operator>>(QDataStream &s, Platform &p)
{
    qint32 line = 0;
    s >> p.id >> p.name >> p.icon >> p.color >> p.emulators >> p.romFolders >> p.igdbPlatforms >> p.inRail >> p.autoBackup >> line;
    p.line = line;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const TagDef &t)
{
    return s << t.name << qint32(t.color) << t.igdb << t.igdbGiven;
}

static QDataStream &operator>>(QDataStream &s, TagDef &t)
{
    qint32 color = 0;
    s >> t.name >> color >> t.igdb >> t.igdbGiven;
    t.color = color;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const Collection &c)
{
    s << c.id << c.name << c.added << c.removed << c.steamId << c.sort << c.sortDescending << c.groupBy << c.icon << qint32(c.pinRail)
      << c.rules.has_value();
    if (c.rules) {
        s << c.rules->platforms << c.rules->excludedPlatforms << c.rules->installedOnly << c.rules->favoritesOnly << c.rules->statuses << c.rules->tags
          << c.rules->matchAllTags << c.rules->steamOwnership << qint32(c.rules->yearFrom) << qint32(c.rules->yearTo)
          << c.rules->minRating << c.rules->playTimes << c.rules->lastPlayed << c.rules->achievements
          << c.rules->excludedStatuses << c.rules->excludedTags << c.rules->excludedSteamOwnership
          << c.rules->excludedPlayTimes << c.rules->excludedAchievements << c.rules->matchAny;
    }
    return s;
}

static QDataStream &operator>>(QDataStream &s, Collection &c)
{
    qint32 pinRail = 0;
    bool hasRules = false;
    s >> c.id >> c.name >> c.added >> c.removed >> c.steamId >> c.sort >> c.sortDescending >> c.groupBy >> c.icon >> pinRail >> hasRules;
    c.pinRail = pinRail;
    c.rules.reset();
    if (hasRules) {
        CollectionRules r;
        qint32 yearFrom = 0;
        qint32 yearTo = 0;
        s >> r.platforms >> r.excludedPlatforms >> r.installedOnly >> r.favoritesOnly >> r.statuses >> r.tags >> r.matchAllTags >> r.steamOwnership
            >> yearFrom >> yearTo >> r.minRating >> r.playTimes >> r.lastPlayed >> r.achievements >> r.excludedStatuses
            >> r.excludedTags >> r.excludedSteamOwnership >> r.excludedPlayTimes >> r.excludedAchievements >> r.matchAny;
        r.yearFrom = yearFrom;
        r.yearTo = yearTo;
        c.rules = r;
    }
    return s;
}

static QDataStream &operator<<(QDataStream &s, const IndexEntry &e)
{
    return s << e.appId << e.title << e.owned << e.sharedBy << e.fromApi << qint32(e.storeType);
}

static QDataStream &operator>>(QDataStream &s, IndexEntry &e)
{
    qint32 type = -1;
    s >> e.appId >> e.title >> e.owned >> e.sharedBy >> e.fromApi >> type;
    e.storeType = type;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const HeroicEntry &e)
{
    return s << e.id << e.title << e.store << e.appName << qint32(e.heroicMinutes);
}

static QDataStream &operator>>(QDataStream &s, HeroicEntry &e)
{
    qint32 minutes = -1;
    s >> e.id >> e.title >> e.store >> e.appName >> minutes;
    e.heroicMinutes = minutes;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const HeroicInstalled &i)
{
    return s << i.installDir << i.sizeBytes << qint8(i.update);
}

static QDataStream &operator>>(QDataStream &s, HeroicInstalled &i)
{
    qint8 update = 0;
    s >> i.installDir >> i.sizeBytes >> update;
    i.update = update == qint8(GameUpdate::Waiting) ? GameUpdate::Waiting : GameUpdate::None;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const HeroicListing &l)
{
    const HeroicInstall &i = l.install;
    return s << qint32(i.kind) << i.root << i.pathMissing << i.program.program << i.program.args << i.program.noGui
             << l.installed << l.gone << l.warnings << l.unreadable;
}

static QDataStream &operator>>(QDataStream &s, HeroicListing &l)
{
    HeroicInstall &i = l.install;
    qint32 kind = 0;
    s >> kind >> i.root >> i.pathMissing >> i.program.program >> i.program.args >> i.program.noGui >> l.installed
        >> l.gone >> l.warnings >> l.unreadable;
    i.kind = HeroicInstall::Kind(kind);
    return s;
}

static QDataStream &operator<<(QDataStream &s, const RomEntry &e)
{
    return s << e.path << e.id << e.title << e.titleId << e.size << e.titleSource;
}

static QDataStream &operator<<(QDataStream &s, const RomFile &f)
{
    return s << f.path << f.size;
}

static QDataStream &operator>>(QDataStream &s, RomFile &f)
{
    return s >> f.path >> f.size;
}

static QDataStream &operator>>(QDataStream &s, RomEntry &e)
{
    return s >> e.path >> e.id >> e.title >> e.titleId >> e.size >> e.titleSource;
}

static QDataStream &operator<<(QDataStream &s, const EmulatorEntry &e)
{
    return s << e.id << e.values << e.at;
}

static QDataStream &operator>>(QDataStream &s, EmulatorEntry &e)
{
    return s >> e.id >> e.values >> e.at;
}

static QDataStream &operator<<(QDataStream &s, const ArtSet &a)
{
    return s << a.hero << a.logo << a.icon << a.cover << a.modified;
}

static QDataStream &operator>>(QDataStream &s, ArtSet &a)
{
    return s >> a.hero >> a.logo >> a.icon >> a.cover >> a.modified;
}

static QDataStream &operator<<(QDataStream &s, const ArtCheck &c)
{
    return s << c.art << c.oversized << c.trimLogo;
}

static QDataStream &operator>>(QDataStream &s, ArtCheck &c)
{
    return s >> c.art >> c.oversized >> c.trimLogo;
}

static QDataStream &operator<<(QDataStream &s, const SteamStamp &t)
{
    return s << t.mtimeMs << t.size;
}

static QDataStream &operator>>(QDataStream &s, SteamStamp &t)
{
    return s >> t.mtimeMs >> t.size;
}

static QDataStream &operator<<(QDataStream &s, const SteamApp &a)
{
    return s << a.appId << a.name << a.installDir << a.installed << a.sizeBytes << qint8(a.update) << a.updateBytes
             << qint32(a.updatePercent);
}

static QDataStream &operator>>(QDataStream &s, SteamApp &a)
{
    qint8 update = 0;
    qint32 percent = -1;
    s >> a.appId >> a.name >> a.installDir >> a.installed >> a.sizeBytes >> update >> a.updateBytes >> percent;
    a.updatePercent = percent;
    a.update = update >= qint8(GameUpdate::None) && update <= qint8(GameUpdate::Paused) ? GameUpdate(update)
                                                                                           : GameUpdate::None;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const SteamManifest &m)
{
    return s << m.stamp << m.app << m.ok;
}

static QDataStream &operator>>(QDataStream &s, SteamManifest &m)
{
    return s >> m.stamp >> m.app >> m.ok;
}

static QDataStream &operator<<(QDataStream &s, const SteamAppConfig &c)
{
    return s << qint32(c.playMinutes) << c.lastPlayed << c.launchOptions;
}

static QDataStream &operator>>(QDataStream &s, SteamAppConfig &c)
{
    qint32 minutes = -1;
    s >> minutes >> c.lastPlayed >> c.launchOptions;
    c.playMinutes = minutes;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const UpdateSource &u)
{
    return s << u.source << u.asset << u.prereleases << u.fromAppImage;
}

static QDataStream &operator>>(QDataStream &s, UpdateSource &u)
{
    return s >> u.source >> u.asset >> u.prereleases >> u.fromAppImage;
}

static QDataStream &operator<<(QDataStream &s, const ProgramFiles &f)
{
    return s << f.exe << f.exeFound << f.installDir << f.sizeBytes << f.singleFile << f.appImage << f.embedded
             << f.exeSize << f.exeModified << f.updateSource << f.prefixDir << f.prefixMade << f.flatpakFound << f.installer;
}

static QDataStream &operator>>(QDataStream &s, ProgramFiles &f)
{
    return s >> f.exe >> f.exeFound >> f.installDir >> f.sizeBytes >> f.singleFile >> f.appImage >> f.embedded
        >> f.exeSize >> f.exeModified >> f.updateSource >> f.prefixDir >> f.prefixMade >> f.flatpakFound >> f.installer;
}

static QDataStream &operator<<(QDataStream &s, const SteamShortcut &c)
{
    return s << c.appId << c.name << c.exe << c.exeArgs << c.startDir << c.icon << c.launchOptions << c.lastPlayTime
             << c.hidden;
}

static QDataStream &operator>>(QDataStream &s, SteamShortcut &c)
{
    return s >> c.appId >> c.name >> c.exe >> c.exeArgs >> c.startDir >> c.icon >> c.launchOptions >> c.lastPlayTime
        >> c.hidden;
}

static QDataStream &operator<<(QDataStream &s, const CompatTool &t)
{
    return s << t.name << t.displayName;
}

static QDataStream &operator>>(QDataStream &s, CompatTool &t)
{
    return s >> t.name >> t.displayName;
}

static QDataStream &operator<<(QDataStream &s, const SteamUser &u)
{
    return s << u.accountId << u.steamId64 << u.personaName << u.accountName << u.mostRecent << u.timestamp;
}

static QDataStream &operator>>(QDataStream &s, SteamUser &u)
{
    return s >> u.accountId >> u.steamId64 >> u.personaName >> u.accountName >> u.mostRecent >> u.timestamp;
}

static QDataStream &operator<<(QDataStream &s, const SteamWebApp &a)
{
    return s << a.sizeBytes << qint32(a.playMinutes) << a.lastPlayed << a.acquired;
}

static QDataStream &operator>>(QDataStream &s, SteamWebApp &a)
{
    qint32 minutes = -1;
    s >> a.sizeBytes >> minutes >> a.lastPlayed >> a.acquired;
    a.playMinutes = minutes;
    return s;
}

static QDataStream &operator<<(QDataStream &s, const SteamState &t)
{
    return s << t.enabled << qint32(t.install.kind) << t.install.root << t.install.pathMissing << t.install.users
             << t.install.userId << t.install.userMissing << t.libraryFoldersStamp << t.libraries << t.manifests
             << t.localConfigPath << t.localConfigStamp << t.apps << t.localConfigOk << t.shortcutsPath
             << t.shortcutsStamp << t.shortcuts << t.shortcutsOk << t.configStamp << t.configOk
             << t.compatTools << t.toolDirs << t.toolFiles << t.customTools << t.warnings << t.unreadable
             << t.webActive << t.web << t.webNames;
}

static QDataStream &operator>>(QDataStream &s, SteamState &t)
{
    qint32 kind = 0;
    s >> t.enabled >> kind >> t.install.root >> t.install.pathMissing >> t.install.users >> t.install.userId
        >> t.install.userMissing >> t.libraryFoldersStamp >> t.libraries >> t.manifests >> t.localConfigPath
        >> t.localConfigStamp >> t.apps >> t.localConfigOk >> t.shortcutsPath >> t.shortcutsStamp >> t.shortcuts
        >> t.shortcutsOk >> t.configStamp >> t.configOk >> t.compatTools
        >> t.toolDirs >> t.toolFiles >> t.customTools >> t.warnings >> t.unreadable >> t.webActive >> t.web
        >> t.webNames;
    t.install.kind = SteamInstall::Kind(kind);
    return s;
}

static QDataStream &operator<<(QDataStream &s, const CachedFile &f)
{
    return s << f.stamp.mtimeMs << f.stamp.size << f.warnings << f.ok << f.unreadable;
}

static QDataStream &operator>>(QDataStream &s, CachedFile &f)
{
    return s >> f.stamp.mtimeMs >> f.stamp.size >> f.warnings >> f.ok >> f.unreadable;
}

QStringList LibrarySnapshot::warnings() const
{
    QStringList paths = files.keys();
    paths.sort();
    QStringList out;
    for (const QString &path : std::as_const(paths))
        out += files.value(path).warnings;
    return out + romWarnings + steam.warnings + heroic.warnings;
}

QStringList LibrarySnapshot::unreadableWarnings() const
{
    QStringList paths = files.keys();
    paths.sort();
    QStringList out;
    for (const QString &path : std::as_const(paths)) {
        if (files.value(path).unreadable)
            out += files.value(path).warnings;
    }
    return out + steam.unreadable + heroic.unreadable;
}

namespace LibraryCache {
QString pathFor(const QString &cacheDir, const QString &dataDir)
{
    return QStringLiteral("%1/library-%2.bin").arg(cacheDir, AppPaths::dataDirKey(dataDir));
}

namespace {
// The body (data dir and snapshot) is what the checksum covers; the header says how to read it.
std::optional<LibrarySnapshot> readBody(const QByteArray &body, const QString &dataDir)
{
    QDataStream in(body);
    in.setVersion(kStreamVersion);
    QString cachedDataDir;
    in >> cachedDataDir;
    if (cachedDataDir != QDir(dataDir).absolutePath())
        return std::nullopt;

    LibrarySnapshot s;
    qint32 version = 0;
    in >> version >> s.files >> s.content.platforms >> s.content.tags >> s.content.collections >> s.content.steam >> s.content.heroic >> s.content.roms >> s.content.romDlc >> s.content.romIgnored >> s.content.removedStore
        >> s.content.emulators >> s.content.games >> s.content.modManagers >> s.art >> s.artChecks >> s.romFiles >> s.romWarnings >> s.romMissingFolders
        >> s.romGameFiles >> s.programFiles >> s.steam >> s.steamQueued >> s.heroic;
    quint8 managerUmu = 0;
    in >> managerUmu;
    s.managerUmu = ManagerUmu(managerUmu);
    s.version = version;
    if (in.status() != QDataStream::Ok || !in.atEnd())
        return std::nullopt;
    return s;
}

QByteArray checksum(const QByteArray &body)
{
    return QCryptographicHash::hash(body, QCryptographicHash::Sha256);
}
}

std::optional<LibrarySnapshot> load(const QString &cachePath, const QString &dataDir)
{
    QFile file(cachePath);
    if (!file.open(QIODevice::ReadOnly))
        return std::nullopt;
    QDataStream in(&file);

    quint32 magic = 0;
    quint32 format = 0;
    qint32 streamVersion = 0;
    in >> magic >> format >> streamVersion;
    if (in.status() != QDataStream::Ok || magic != kMagic || format != kFormatVersion
        || streamVersion != qint32(kStreamVersion))
        return std::nullopt;

    QByteArray expected;
    in >> expected;
    const QByteArray body = file.readAll();
    file.close();
    if (in.status() != QDataStream::Ok || expected != checksum(body)) {
        QFile::remove(cachePath);
        return std::nullopt;
    }

    // A count field the checksum didn't catch (a build that changed a struct without bumping
    // kFormatVersion) can still make Qt ask for an absurd allocation.
    try {
        const auto snapshot = readBody(body, dataDir);
        return snapshot;
    } catch (const std::exception &) {
        QFile::remove(cachePath);
        return std::nullopt;
    }
}

bool save(const QString &cachePath, const QString &dataDir, const LibrarySnapshot &s)
{
    QDir().mkpath(QFileInfo(cachePath).absolutePath());

    QByteArray body;
    {
        QDataStream out(&body, QIODevice::WriteOnly);
        out.setVersion(kStreamVersion);
        out << QDir(dataDir).absolutePath();
        out << qint32(s.version) << s.files << s.content.platforms << s.content.tags << s.content.collections << s.content.steam << s.content.heroic
            << s.content.roms << s.content.romDlc << s.content.romIgnored << s.content.removedStore << s.content.emulators << s.content.games << s.content.modManagers << s.art << s.artChecks << s.romFiles << s.romWarnings << s.romMissingFolders
            << s.romGameFiles << s.programFiles << s.steam << s.steamQueued << s.heroic << quint8(s.managerUmu);
        if (out.status() != QDataStream::Ok)
            return false;
    }

    QByteArray bytes;
    {
        QDataStream out(&bytes, QIODevice::WriteOnly);
        out << kMagic << kFormatVersion << qint32(kStreamVersion) << checksum(body);
        if (out.status() != QDataStream::Ok)
            return false;
    }
    bytes.append(body);
    return writeAtomically(cachePath, bytes).isEmpty();
}

Changes diff(const QHash<QString, FileStamp> &onDisk, const QHash<QString, CachedFile> &cached)
{
    Changes out;
    for (auto it = onDisk.cbegin(); it != onDisk.cend(); ++it) {
        const auto old = cached.constFind(it.key());
        if (old == cached.cend())
            out.added.append(it.key());
        else if (old->stamp != it.value())
            out.changed.append(it.key());
    }
    for (auto it = cached.cbegin(); it != cached.cend(); ++it) {
        if (!onDisk.contains(it.key()))
            out.removed.append(it.key());
    }
    out.added.sort();
    out.changed.sort();
    out.removed.sort();
    return out;
}
}
