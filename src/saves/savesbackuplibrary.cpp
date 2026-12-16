#include "savesbackuplibrary.h"
#include "backupplan.h"
#include "besiderom.h"
#include "emulators.h"
#include "gameid.h"
#include "gameprefix.h"
#include "library.h"
#include "libraryfiles.h"
#include "paths.h"
#include "protonsaves.h"
#include "savesmanifest.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace SavesBackup {
namespace {
BackupPlan::Settings readSettings(const QString &dataDir)
{
    QFile file(dataDir + QStringLiteral("/settings.toml"));
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    return BackupPlan::parseSettings(bytes, file.fileName()).value;
}

QString resolvedFolder(const BackupPlan::Settings &settings, const QString &home)
{
    QString folder = settings.autoFolder;
    if (folder.isEmpty())
        folder = QStringLiteral("~/.local/share/lattis-saves");
    return QDir::cleanPath(Paths::expandHome(folder, home));
}

bool autoBackupOn(const LibrarySnapshot &snapshot, const Game &game)
{
    const int own = snapshot.content.games.value(game.id).autoBackup;
    bool platformOn = false;
    for (const Platform &platform : snapshot.content.platforms) {
        if (platform.id == game.platform)
            platformOn = platform.autoBackup;
    }
    return autoBackupResolved(own, platformOn);
}

QString steamPrefix(const Game &game, const QStringList &libraries)
{
    for (const QString &folder : GamePrefix::folders(GamePrefix::owner(game), libraries)) {
        if (QFileInfo(GamePrefix::driveC(folder)).isDir())
            return folder;
    }
    return {};
}

bool usesManifest(const QString &platform)
{
    return platform == kSteamPlatform || platform == kProtonPlatform || platform == kLinuxPlatform
           || platform == kEpicPlatform;
}

bool eligible(const Game &game)
{
    return !game.rom && usesManifest(game.platform);
}

QString heroicAppName(const LibrarySnapshot &snapshot, const QString &gameId)
{
    for (const HeroicEntry &entry : snapshot.content.heroic) {
        if (entry.id == gameId)
            return entry.appName;
    }
    return {};
}

QList<SavesFinder::Query> copiesOf(const Library &library, const LibrarySnapshot &snapshot, const QString &main)
{
    QList<SavesFinder::Query> out;
    QStringList ids{main};
    if (const Game *mainGame = library.gameIncludingHidden(main))
        ids += mainGame->linked;
    for (const QString &id : ids) {
        const Game *copy = library.gameIncludingHidden(id);
        if (!copy)
            continue;
        const GameFile gameFile = snapshot.content.games.value(id);
        SavesFinder::Query query;
        query.id = copy->id;
        query.title = copy->title;
        query.steamAppId = copy->platform == kSteamPlatform ? int(GameId::steamAppId(copy->id)) : 0;
        query.savesGame = gameFile.savesGame;
        query.baseDir = copy->installDir;
        query.flatpak = copy->flatpak;
        query.savePaths = gameFile.savePaths;
        if (copy->platform == kProtonPlatform || query.steamAppId > 0) {
            query.prefixFolder = copy->platform == kProtonPlatform
                ? library.protonPrefix(copy->id)
                : steamPrefix(*copy, snapshot.steam.libraries);
            query.prefix = GamePrefix::winePrefix(query.prefixFolder);
        } else if (copy->platform == kEpicPlatform && snapshot.heroic.install.found()) {
            query.heroicRoot = snapshot.heroic.install.root;
            query.heroicApp = heroicAppName(snapshot, id);
        }
        out.append(query);
    }
    return out;
}
}

QList<BackupPlan::GameQueries> queriesFor(const Library &library)
{
    const LibrarySnapshot &snapshot = library.store().snapshot();
    QList<BackupPlan::GameQueries> out;
    for (const Game &game : library.allGames()) {
        if (!eligible(game) || (!game.groupId.isEmpty() && game.groupId != game.id))
            continue;
        QList<SavesFinder::Query> copies = copiesOf(library, snapshot, game.id);
        if (!copies.isEmpty())
            out.append({game.id, game.title, std::move(copies)});
    }
    return out;
}

bool anyOn(const Library &library)
{
    const LibraryContent &content = library.store().snapshot().content;
    // Emulator backups need no manifest, so only the other games' choices count.
    for (const Platform &platform : content.platforms) {
        if (platform.autoBackup && usesManifest(platform.id))
            return true;
    }
    for (const GameFile &file : content.games) {
        if (file.autoBackup == 1 && usesManifest(file.platform))
            return true;
    }
    return false;
}

QString autoFolder(const Library &library, const QString &dataDir)
{
    return resolvedFolder(readSettings(dataDir), library.store().installLocations().home);
}

std::optional<Input> inputFor(const Library &library, const QString &gameId, const QString &dataDir,
                              const QString &appVersion, bool ignoreChoice)
{
    const Game *game = library.game(gameId);
    if (!game || (!game->rom && !usesManifest(game->platform)))
        return std::nullopt;
    const LibraryStore &store = library.store();
    const LibrarySnapshot &snapshot = store.snapshot();
    if (!ignoreChoice && (snapshot.content.games.value(game->id).noSaves || !autoBackupOn(snapshot, *game)))
        return std::nullopt;

    const BackupPlan::Settings settings = readSettings(dataDir);

    Input input;
    input.env = SavesFinder::Env::system();
    input.env.home = store.installLocations().home;
    if (game->rom) {
        const Platform *platform = library.platform(game->platform);
        const QString chosen =
            Emulators::choose(game->emulator, platform ? platform->emulators : QStringList(), library.installs());
        const EmulatorDef *def = Emulators::find(library.emulators(), chosen);
        const EmulatorInstall install = library.installs().value(chosen);
        if (!def || !install.found())
            return std::nullopt;
        input.emulatorId = def->id;
        // Only what a restore accepts back: inside the home.
        const auto inHome = [&](const QString &path) { return path.startsWith(input.env.home + u'/'); };
        const auto exists = [](const QString &path) { return QFileInfo(path).exists() || QFileInfo(path).isSymLink(); };
        const GameFile gameFile = snapshot.content.games.value(gameId);
        for (const QString &path : gameFile.savePaths) {
            const QString resolved = QDir::cleanPath(resolveRomFolder(path, dataDir, input.env.home));
            if (inHome(resolved) && exists(resolved) && !input.emulatorPaths.contains(resolved))
                input.emulatorPaths.append(resolved);
        }
        input.ownSaves = !input.emulatorPaths.isEmpty();
        input.gameId = input.ownSaves ? game->id : backupKey(input);
        input.title = input.ownSaves ? game->title : def->name.isEmpty() ? def->id : def->name;
        if (!input.ownSaves) {
            for (const QString &path : Emulators::installPaths(def->saves, install, input.env.home)) {
                if (inHome(path) && exists(path))
                    input.emulatorPaths.append(path);
            }
            for (const BesideRom::GameSaves &saves :
                 BesideRom::find(*def, snapshot.content.platforms, library.allGames())) {
                for (const BesideRom::SaveFile &file : saves.files) {
                    if (inHome(file.path))
                        input.emulatorPaths.append(file.path);
                }
            }
        }
        if (input.emulatorPaths.isEmpty())
            return std::nullopt;
    } else {
        const QString main = game->groupId.isEmpty() ? game->id : game->groupId;
        const Game *mainGame = library.game(main);
        input.gameId = main;
        input.title = mainGame ? mainGame->title : game->title;

        input.copies = copiesOf(library, snapshot, main);
        if (input.copies.isEmpty())
            return std::nullopt;

        if (game->platform == kProtonPlatform) {
            const ProtonSaves::GameSaves saves = ProtonSaves::locate(*game, library.protonPrefix(game->id));
            if (saves.skipped == ProtonSaves::Skipped::No) {
                input.protonPrefix = saves.prefix;
                input.installDirs = ProtonSaves::installDirs(library.allGames());
            }
            input.notCovered = ProtonSaves::notCoveredText(saves.skipped);
        }
    }

    input.manifestDir = SavesManifest::defaultDir();
    input.options.folder = resolvedFolder(settings, input.env.home);
    input.options.keep = settings.autoKeep;
    input.options.maxBytes = qint64(settings.autoMaxMb) << 20;
    input.appVersion = appVersion;
    input.now = QDateTime::currentDateTime();
    return input;
}

QHash<QString, SavesBackupIndex::Owner> owners(const Library &library)
{
    QHash<QString, SavesBackupIndex::Owner> out;
    QHash<QString, QSet<QString>> platforms; // per emulator key
    const LibrarySnapshot &snapshot = library.store().snapshot();
    for (const Game &game : library.allGames()) {
        const Platform *platform = library.platform(game.platform);
        if (game.rom) {
            // A game with saves of its own is backed up under its own id, whatever its emulator's.
            out.insert(game.id, {game.title, false, game.id, 0, {}});
            const QString chosen =
                Emulators::choose(game.emulator, platform ? platform->emulators : QStringList(), library.installs());
            const EmulatorDef *def = Emulators::find(library.emulators(), chosen);
            if (!def)
                continue;
            const QString key = QStringLiteral("emulator-") + def->id;
            SavesBackupIndex::Owner &owner = out[key];
            owner.emulator = true;
            owner.title = def->name.isEmpty() ? def->id : def->name;
            ++owner.games;
            if (owner.backUpVia.isEmpty() && snapshot.content.games.value(game.id).savePaths.isEmpty())
                owner.backUpVia = game.id;
            platforms[key].insert(platform ? platform->name : game.platform);
        } else {
            const QString main = game.groupId.isEmpty() ? game.id : game.groupId;
            const Game *mainGame = library.game(main);
            out.insert(main, {mainGame ? mainGame->title : game.title, false, main, 0, {}});
        }
    }
    for (auto it = platforms.cbegin(); it != platforms.cend(); ++it) {
        if (it->size() == 1)
            out[it.key()].platform = *it->begin();
    }
    return out;
}

QList<Input> inputsForPlayed(const Library &library, const QString &dataDir, const QString &appVersion)
{
    QList<Input> out;
    QSet<QString> keys;
    for (const Game &game : library.allGames()) {
        if (game.hidden || !game.installed || (game.playMinutes <= 0 && !game.lastPlayed.isValid())
            || library.store().snapshot().content.games.value(game.id).noSaves)
            continue;
        std::optional<Input> input = inputFor(library, game.id, dataDir, appVersion, true);
        if (input && !keys.contains(backupKey(*input))) {
            keys.insert(backupKey(*input));
            out.append(std::move(*input));
        }
    }
    return out;
}
}
