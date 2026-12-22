// Library's side of a game's own prefix folder: what Properties and Settings ask while one is chosen,
// the move or copy a Save starts, and who else uses a prefix.
#include "library.h"
#include "gameprefix.h"
#include "heroicsaves.h"
#include "launchoptions.h"
#include "modmanagers.h"
#include "prefixcheck.h"
#include "steampresets.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

#include <algorithm>

namespace {
QString localFolder(const QString &folder)
{
    return folder.startsWith(QLatin1String("file:")) ? QUrl(folder).toLocalFile() : folder;
}

bool present(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();
}

bool sameFolder(const QString &a, const QString &b)
{
    return PrefixCheck::resolved(a) == PrefixCheck::resolved(b);
}

// Whether a variable of the user's own in the launch options points at the folder.
bool namesPrefix(const QString &launchOptions, const QString &folder, const QString &home)
{
    const QString path = LaunchOptions::plainPrefix(launchOptions, home).value_or(QString());
    return !path.isEmpty() && sameFolder(path, folder);
}

// Whether any word of the launch options has a path into one of the folders.
bool mentions(const QString &launchOptions, const QStringList &folders, const QString &home)
{
    for (QString word : LaunchOptions::words(launchOptions)) {
        word.replace(u'\\', u'/');
        for (const QString &variable : {QStringLiteral("${HOME}/"), QStringLiteral("$HOME/"), QStringLiteral("~/")})
            word.replace(variable, home + u'/');
        for (const QString &folder : folders) {
            for (qsizetype at = word.indexOf(folder); at >= 0; at = word.indexOf(folder, at + 1)) {
                const qsizetype end = at + folder.size();
                if (end == word.size() || QStringView(u"/:;,\"'").contains(word.at(end)))
                    return true;
            }
        }
    }
    return false;
}

QVariantMap prefixMap(const PrefixCheck::Result &r, const LibraryStore &store)
{
    const bool existing = r.content == PrefixCheck::Content::Prefix;
    return {{QStringLiteral("folder"), r.folder.isEmpty() ? QString() : store.writtenPath(r.folder)},
            {QStringLiteral("problem"), r.problem},
            {QStringLiteral("warnings"), r.warnings},
            {QStringLiteral("versionWarned"), r.versionWarned},
            {QStringLiteral("content"), existing ? QStringLiteral("prefix")
                                        : r.content == PrefixCheck::Content::Empty ? QStringLiteral("empty")
                                                                                   : QStringLiteral("missing")},
            {QStringLiteral("layout"), !existing || r.layout == GamePrefix::Layout::Steam ? QStringLiteral("steam")
                                       : r.layout == GamePrefix::Layout::Umu ? QStringLiteral("umu")
                                                                             : QStringLiteral("wine")},
            {QStringLiteral("wine"), r.wine()}};
}
}

QVariantMap Library::checkPrefix(const QString &folder, const QString &proton) const
{
    const PrefixCheck::Result r = PrefixCheck::check(localFolder(folder), m_store.prefixContext(proton));
    QVariantMap out = prefixMap(r, m_store);
    const QString picked = GamePrefix::customFolder(localFolder(folder), m_store.installLocations().home);
    out.insert(QStringLiteral("inside"), r.ok() && picked != r.folder);
    out.insert(QStringLiteral("made"), r.ok() && std::any_of(m_games.cbegin(), m_games.cend(), [&r](const Game &g) {
                   return g.prefixMade && g.prefixDir == r.folder;
               }));
    out.insert(QStringLiteral("linkUser"),
               r.wine() ? PrefixCheck::userToLink(r.folder, qEnvironmentVariable("USER")) : QString());
    return out;
}

QVariantMap Library::checkPrefixFolder(const QString &folder) const
{
    return prefixMap(PrefixCheck::checkParent(localFolder(folder), m_store.prefixContext()), m_store);
}

QString Library::prepareWinePrefix(const QString &folder)
{
    const PrefixCheck::Result r = PrefixCheck::check(localFolder(folder), m_store.prefixContext());
    if (!r.ok())
        return r.problem;
    return r.wine() ? PrefixCheck::linkForProton(r.folder, qEnvironmentVariable("USER")) : QString();
}

QString Library::newPrefixFolder(const QString &title) const
{
    const QString folder = m_store.newPrefixFolder(title);
    return folder.isEmpty() ? QString() : m_store.writtenPath(folder);
}

QString Library::wineCopyTarget(const QString &source, const QString &title) const
{
    if (const QString folder = m_store.newPrefixFolder(title); !folder.isEmpty())
        return m_store.writtenPath(folder);
    const QString &home = m_store.installLocations().home;
    const QString from = GamePrefix::customFolder(source, home);
    if (from.isEmpty())
        return {};
    QStringList used;
    for (const GameFile &game : m_store.snapshot().content.games) {
        if (const QString folder = GamePrefix::customFolder(game.prefixDir, home); !folder.isEmpty())
            used.append(folder);
    }
    const QFileInfo info(from);
    return m_store.writtenPath(
        PrefixCheck::freeFolder(info.path(), info.fileName() + QStringLiteral("-proton"), used));
}

bool Library::setsPrefix(const QString &launchOptions) const
{
    return LaunchOptions::setsPrefix(launchOptions);
}

QVariantMap Library::prefixInfo(const QString &gameId, const QString &folder) const
{
    QString path;
    QStringList warnings;
    bool available = true;
    if (folder.isEmpty()) {
        const GameFile game = m_store.snapshot().content.games.value(gameId);
        if (game.platform == kProtonPlatform) {
            path = GamePrefix::folder({gameId, game.platform, quint32(game.shortcut)},
                                      m_store.snapshot().steam.libraries);
        }
    } else {
        path = GamePrefix::customFolder(folder, m_store.installLocations().home);
        available = !path.isEmpty() && GamePrefix::available(path);
        if (available) {
            const QString warning = PrefixCheck::driveWarning(path, m_store.prefixContext(), false);
            if (!warning.isEmpty())
                warnings.append(warning);
        }
    }
    QVariantMap out{{QStringLiteral("path"), path},
                    {QStringLiteral("there"), available && !path.isEmpty() && QFileInfo(path).isDir()},
                    {QStringLiteral("available"), available},
                    {QStringLiteral("warnings"), warnings}};
    if (!folder.isEmpty())
        addSteamAccess(out, path);
    return out;
}

QVariantMap Library::prefixFolderState(const QString &folder) const
{
    const QString path = GamePrefix::customFolder(folder, m_store.installLocations().home);
    const bool there = !path.isEmpty() && GamePrefix::unmountedPoint(path).isEmpty() && QFileInfo(path).isDir();
    QVariantMap out{{QStringLiteral("path"), path},
                    {QStringLiteral("there"), there},
                    {QStringLiteral("warning"),
                     there ? PrefixCheck::driveWarning(path, m_store.prefixContext(), true) : QString()}};
    addSteamAccess(out, path);
    return out;
}

QList<ModManager> Library::prefixManagers(const QString &id) const
{
    QList<ModManager> out;
    for (const ModManager &manager : m_store.snapshot().content.modManagers) {
        if (const auto prefix = m_store.modManagerPrefix(manager.id); prefix && prefix->gameId == id)
            out.append(manager);
    }
    return out;
}

QString Library::listed(const QStringList &names)
{
    return names.size() < 2 ? names.value(0)
                            : tr("%1 and %2").arg(names.mid(0, names.size() - 1).join(QStringLiteral(", ")),
                                                  names.last());
}

QList<Library::PrefixUser> Library::prefixGames(const QString &id, const QString &folder) const
{
    QList<PrefixUser> out;
    if (folder.isEmpty())
        return out;
    const LibrarySnapshot &s = m_store.snapshot();
    const QString &home = m_store.installLocations().home;
    for (const Game &g : m_games) {
        if (g.id == id)
            continue;
        const GameFile file = s.content.games.value(g.id);
        const bool proton = file.platform == kProtonPlatform;
        const QString chosen = proton ? GamePrefix::customFolder(file.prefixDir, home) : QString();
        bool uses = false;
        if (!chosen.isEmpty()) {
            uses = sameFolder(chosen, folder);
        } else if (s.heroic.installed.contains(g.id)) {
            const QString heroics = HeroicSaves::prefix(s.heroic.install.root, epicAppName(g.id));
            uses = !heroics.isEmpty() && sameFolder(heroics, folder);
        } else if (LaunchOptions::setsPrefix(g.launchOptions)) {
            uses = namesPrefix(g.launchOptions, folder, home);
        } else if (proton) {
            const QString steams =
                GamePrefix::folder({g.id, file.platform, quint32(file.shortcut)}, s.steam.libraries);
            uses = !steams.isEmpty() && sameFolder(steams, folder);
        }
        if (uses)
            out.append({g.title, proton ? file.proton : QString()});
    }
    std::sort(out.begin(), out.end(), [](const PrefixUser &a, const PrefixUser &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    return out;
}

QStringList Library::prefixModManagers(const QString &folder) const
{
    QStringList out;
    for (const ModManager &manager : m_store.snapshot().content.modManagers) {
        const auto prefix = m_store.modManagerPrefix(manager.id);
        const QString own = GamePrefix::customFolder(manager.prefixDir, m_store.installLocations().home);
        if ((prefix && sameFolder(prefix->path, folder)) || (!own.isEmpty() && sameFolder(own, folder))
            || namesPrefix(manager.launchOptions, folder, m_store.installLocations().home))
            out.append(manager.name);
    }
    return out;
}

QString Library::prefixRemovalRefusal(const QString &id, const QString &folder) const
{
    const LibrarySnapshot &s = m_store.snapshot();
    const QString &home = m_store.installLocations().home;
    const bool chosen = !s.content.games.value(id).prefixDir.isEmpty();
    if (!QFileInfo(folder).isDir() || !GamePrefix::available(folder))
        return tr("the folder isn't available");
    QStringList users;
    for (const PrefixUser &user : prefixGames(id, folder))
        users.append(user.name);
    // A mod manager sharing Steam's folder with its game has never kept that one from being deleted.
    if (chosen)
        users += prefixModManagers(folder);
    if (!users.isEmpty())
        return (users.size() == 1 ? tr("%1 uses it too") : tr("%1 use it too")).arg(listed(users));

    Uninstall::Places places = uninstallPlaces(id);
    if (chosen) {
        addPrefixContents(places, id);
        const QString there = PrefixCheck::resolved(folder);
        const auto title = [this](const QString &game) {
            const Game *g = gameIncludingHidden(game);
            return g ? g->title : game;
        };
        for (auto it = s.content.games.cbegin(); it != s.content.games.cend(); ++it) {
            const QString other =
                it->platform == kProtonPlatform ? GamePrefix::customFolder(it->prefixDir, home) : QString();
            if (it.key() != id && !other.isEmpty() && there.startsWith(PrefixCheck::resolved(other) + u'/'))
                return tr("it's inside %1's prefix").arg(title(it.key()));
        }
        places.ownPrefix = folder;
    }
    if (QString why = Uninstall::refusal(folder, places); !why.isEmpty()) {
        why[0] = why.at(0).toLower();
        return why;
    }
    return chosen ? PrefixCheck::removalRefusal(folder) : QString();
}

void Library::addPrefixContents(Uninstall::Places &places, const QString &id, const QStringList &skipManagers) const
{
    const LibrarySnapshot &s = m_store.snapshot();
    const QString &home = m_store.installLocations().home;
    const auto title = [this](const QString &game) {
        const Game *g = gameIncludingHidden(game);
        return g ? g->title : game;
    };
    for (const ModManager &manager : s.content.modManagers) {
        const QString exe = GamePrefix::customFolder(manager.exe, home);
        if (!exe.isEmpty() && !skipManagers.contains(manager.id))
            places.otherGames.append({manager.name, exe});
    }
    for (auto it = s.heroic.installed.cbegin(); it != s.heroic.installed.cend(); ++it) {
        if (it.key() == id)
            continue;
        for (const QString &path :
             {it->installDir, HeroicSaves::prefix(s.heroic.install.root, epicAppName(it.key()))}) {
            if (!path.isEmpty())
                places.otherGames.append({title(it.key()), path});
        }
    }
    for (auto it = s.romGameFiles.cbegin(); it != s.romGameFiles.cend(); ++it) {
        if (it.key() != id)
            places.otherGames.append({title(it.key()), it->path});
    }
}

QString Library::prefixMoveRefusal(const QString &id, const QString &from, const QString &launchOptions) const
{
    const PrefixHold hold = prefixHold(id, from, launchOptions);
    if (!hold.holds.isEmpty())
        return tr("It holds %1's files too").arg(hold.holds);
    return hold.namedBy.isEmpty() ? QString() : tr("%1's launch options name a folder in it").arg(hold.namedBy);
}

Library::PrefixHold Library::prefixHold(const QString &id, const QString &from, const QString &launchOptions) const
{
    const LibraryContent &content = m_store.snapshot().content;
    const QString &home = m_store.installLocations().home;
    QStringList following;
    for (const ModManager &manager : prefixManagers(id))
        following.append(manager.id);
    Uninstall::Places places = uninstallPlaces(id, following);
    addPrefixContents(places, id, following);
    if (const QString title = Uninstall::holder(from, places); !title.isEmpty())
        return {title, {}};

    // Launch options are the user's own text, so a path in them refuses the move instead of being rewritten.
    QStringList folders{QDir::cleanPath(from)};
    if (const QString real = QFileInfo(from).canonicalFilePath(); !real.isEmpty() && !folders.contains(real))
        folders.append(real);
    for (auto it = content.games.cbegin(); it != content.games.cend(); ++it) {
        if (mentions(it.key() == id ? launchOptions : it->launchOptions, folders, home)) {
            const Game *g = gameIncludingHidden(it.key());
            return {{}, g ? g->title : it.key()};
        }
    }
    for (const ModManager &manager : content.modManagers) {
        if (mentions(manager.launchOptions, folders, home))
            return {{}, manager.name};
    }
    return {};
}

std::optional<QString> MovedFolder::moved(const QString &path) const
{
    for (const QString &base : {from, canonical}) {
        if (!base.isEmpty() && (path == base || path.startsWith(base + u'/')))
            return to + path.mid(base.size());
    }
    if (const auto it = linked.constFind(path); it != linked.cend())
        return to + *it;
    return std::nullopt;
}

MovedFolder Library::noteMove(const QString &from, const QString &to)
{
    MovedFolder out{QDir::cleanPath(from), QDir::cleanPath(to), QFileInfo(from).canonicalFilePath(), {}};
    const LibraryContent &content = m_store.snapshot().content;
    const QString &home = m_store.installLocations().home;
    QStringList paths;
    for (const GameFile &g : content.games)
        paths << g.exe << g.startDir << g.installDir << g.rom << g.savePaths << g.mediaFolders;
    for (const ModManager &manager : content.modManagers)
        paths << manager.exe << manager.startDir << manager.prefixDir;
    const QString real = PrefixCheck::resolved(from);
    for (const QString &written : std::as_const(paths)) {
        const QString path = GamePrefix::customFolder(written, home);
        if (path.isEmpty() || out.moved(path))
            continue;
        const QString target = PrefixCheck::resolved(path);
        if (target == real || target.startsWith(real + u'/'))
            out.linked.insert(path, target.mid(real.size()));
    }
    return out;
}

QString Library::moveFavorites(const MovedFolder &folder)
{
    const QSharedPointer<MediaFavoriteState> state = mediaFavoriteState();
    QStringList gone, added;
    if (const QString problem = favoritesMoved(*state, folder, &gone, &added); !problem.isEmpty())
        return problem;
    if (gone.isEmpty())
        return {};
    ++m_mediaFavoriteRevision;
    for (const QString &path : std::as_const(gone))
        emit mediaFavoriteChanged(path, false);
    for (const QString &path : std::as_const(added))
        emit mediaFavoriteChanged(path, true);
    return {};
}

QString Library::commitPrefixMove(const QString &id, const QList<std::pair<QString, QVariant>> &values,
                                  const MovedFolder &folder)
{
    const LibraryContent &content = m_store.snapshot().content;
    const QString &home = m_store.installLocations().home;
    const auto rewritten = [this, &folder, &home](const QString &written) -> std::optional<QString> {
        const QString path = GamePrefix::customFolder(written, home);
        if (!path.isEmpty()) {
            if (const auto to = folder.moved(path))
                return m_store.writtenPath(*to);
        }
        return std::nullopt;
    };
    QHash<QString, QList<std::pair<QString, QVariant>>> byGame{{id, values}};
    QStringList mediaChanged;
    for (auto it = content.games.cbegin(); it != content.games.cend(); ++it) {
        const auto one = [&](const QString &key, const QString &written) {
            if (const auto to = rewritten(written))
                byGame[it.key()].append({key, *to});
        };
        const auto list = [&](const QString &key, QStringList paths) {
            bool changed = false;
            for (QString &path : paths) {
                if (const auto to = rewritten(path)) {
                    path = *to;
                    changed = true;
                }
            }
            if (changed)
                byGame[it.key()].append({key, paths});
            return changed;
        };
        one(QStringLiteral("exe"), it->exe);
        one(QStringLiteral("start_dir"), it->startDir);
        one(QStringLiteral("install_dir"), it->installDir);
        one(QStringLiteral("rom"), it->rom);
        if (list(QStringLiteral("save_paths"), it->savePaths))
            byGame[it.key()].append({QStringLiteral("save_folder"), QVariant()});
        if (list(QStringLiteral("media_folders"), it->mediaFolders))
            mediaChanged.append(it.key());
    }
    LibraryStore::Edits games, managers;
    for (auto it = byGame.cbegin(); it != byGame.cend(); ++it)
        games.append({it.key(), it.value()});
    QStringList keys{id};
    keys += byGame.keys();
    for (const ModManager &manager : prefixManagers(id))
        keys.append(ModManagers::kKeyPrefix + manager.id);
    for (const ModManager &manager : content.modManagers) {
        QList<std::pair<QString, QVariant>> changes;
        if (const auto to = rewritten(manager.exe))
            changes.append({QStringLiteral("exe"), *to});
        if (const auto to = rewritten(manager.startDir))
            changes.append({QStringLiteral("start_dir"), *to});
        if (const auto to = rewritten(manager.prefixDir))
            changes.append({QStringLiteral("prefix_dir"), *to});
        if (!changes.isEmpty()) {
            managers.append({manager.id, changes});
            keys.append(ModManagers::kKeyPrefix + manager.id);
        }
    }
    const QString error =
        m_store.setValuesTogether(games, managers, [this, &folder] { return moveFavorites(folder); });
    if (!error.isEmpty())
        return error;
    for (const QString &key : std::as_const(keys))
        m_store.notePrefixMoved(key);
    // An older Undo would point the game back at a folder that's gone.
    m_undo.clear();
    m_movedFolder = folder;
    for (const QString &game : std::as_const(mediaChanged))
        emit mediaFoldersChanged(game);
    return {};
}

QString Library::movedPath(const QString &path) const
{
    const QString full = GamePrefix::customFolder(localFolder(path), m_store.installLocations().home);
    if (!full.isEmpty()) {
        if (const auto to = m_movedFolder.moved(full))
            return m_store.writtenPath(*to);
    }
    return path;
}

QString Library::filesRefusal(const QString &id, const QString &dir) const
{
    if (QString why = Uninstall::refusal(dir, uninstallPlaces(id)); !why.isEmpty())
        return why;
    const GameFile game = m_store.snapshot().content.games.value(id);
    if (game.platform != kProtonPlatform)
        return {};
    const QString &home = m_store.installLocations().home;
    const bool chosen = !game.prefixDir.isEmpty();
    if (!chosen) {
        if (const auto own = LaunchOptions::plainPrefix(game.launchOptions, home)) {
            if (own->isEmpty())
                return tr("can't tell where its launch options' STEAM_COMPAT_DATA_PATH leads");
            return PrefixCheck::within(*own, dir) ? tr("they hold the prefix its launch options name") : QString();
        }
    }
    const QString prefix = chosen ? GamePrefix::customFolder(game.prefixDir, home) : protonPrefix(id);
    if (prefix.isEmpty() || !PrefixCheck::within(prefix, dir))
        return {};
    QStringList users;
    for (const PrefixUser &user : prefixGames(id, prefix))
        users.append(user.name);
    if (chosen) {
        users += prefixModManagers(prefix);
    } else {
        for (const ModManager &manager : m_store.snapshot().content.modManagers) {
            if (namesPrefix(manager.launchOptions, prefix, home))
                users.append(manager.name);
        }
    }
    if (users.isEmpty())
        return {};
    return (users.size() == 1 ? tr("%1 uses the prefix inside them") : tr("%1 use the prefix inside them"))
        .arg(listed(users));
}

QVariantMap Library::prefixSharing(const QString &id, const QString &folder, const QString &proton) const
{
    const QString path = GamePrefix::customFolder(folder, m_store.installLocations().home);
    const QList<PrefixUser> users = prefixGames(id, path);
    // What a version writes in a prefix's `version` file; its name when that isn't known.
    QHash<QString, QString> versions; // each reads the Proton's script
    const auto written = [this, &versions](const QString &tool) {
        auto it = versions.constFind(tool);
        if (it == versions.constEnd()) {
            const PrefixCheck::Context c = m_store.prefixContext(tool);
            it = versions.insert(tool, c.protonVersion.isEmpty() ? c.protonName : c.protonVersion);
        }
        return *it;
    };
    QStringList names, others;
    QString otherTool, warning;
    for (const PrefixUser &user : users) {
        names.append(user.name);
        if (proton.isEmpty() || user.proton.isEmpty() || written(user.proton) == written(proton))
            continue;
        if (otherTool.isEmpty()) {
            otherTool = user.proton;
            warning = PrefixCheck::versionWarning(written(otherTool), m_store.prefixContext(proton));
        }
        if (user.proton == otherTool)
            others.append(user.name);
    }
    QString versionText;
    if (!others.isEmpty()) {
        versionText = (others.size() == 1
                           ? tr("%1 runs it with %2. With two versions, each game rewrites the prefix the other one left.")
                           : tr("%1 run it with %2. With two versions, each game rewrites the prefix the other one left."))
                          .arg(listed(others), m_store.prefixContext(otherTool).protonName);
    }
    return {{QStringLiteral("names"), names},
            {QStringLiteral("listed"), listed(names)},
            {QStringLiteral("versionText"), versionText},
            {QStringLiteral("warning"), warning}};
}

QVariantMap Library::prefixQuestion(const QString &id, const QString &folder, bool becomesPrefix,
                                    const QVariant &launchOptions) const
{
    const GameFile game = m_store.snapshot().content.games.value(id);
    const QString &home = m_store.installLocations().home;
    const QString steams = GamePrefix::folder({id, game.platform, quint32(game.shortcut)},
                                              m_store.snapshot().steam.libraries);
    // The user's own variable says where the game's prefix is, and that one is theirs.
    const QString from = !game.prefixDir.isEmpty() ? GamePrefix::customFolder(game.prefixDir, home)
        : LaunchOptions::setsPrefix(game.launchOptions) ? QString()
                                                        : steams;
    const QString to = folder.isEmpty() ? steams : GamePrefix::customFolder(folder, home);
    QString ask;
    if (game.platform == kProtonPlatform && !from.isEmpty() && !to.isEmpty() && PrefixCheck::isPrefix(from)
        && !sameFolder(from, to))
        ask = becomesPrefix || PrefixCheck::isPrefix(to) ? QStringLiteral("other") : QStringLiteral("move");
    QStringList sharers;
    if (ask == QLatin1String("move")) {
        for (const PrefixUser &user : prefixGames(id, from))
            sharers.append(user.name);
        if (!sharers.isEmpty())
            ask = QStringLiteral("shared");
    }
    QString why;
    if (ask == QLatin1String("move")) {
        why = prefixMoveRefusal(id, from, launchOptions.isValid() ? launchOptions.toString() : game.launchOptions);
        if (!why.isEmpty())
            ask = QStringLiteral("blocked");
    }
    QStringList managers;
    for (const ModManager &manager : prefixManagers(id))
        managers.append(manager.name);
    return {{QStringLiteral("ask"), ask},
            {QStringLiteral("from"), from},
            {QStringLiteral("to"), to},
            {QStringLiteral("toSteam"), folder.isEmpty()},
            {QStringLiteral("sameDrive"), ask == QLatin1String("move") && m_prefixMove.sameDrive(from, to)},
            {QStringLiteral("sharers"), listed(sharers)},
            {QStringLiteral("sharerCount"), sharers.size()},
            {QStringLiteral("why"), why},
            {QStringLiteral("managers"), managers}};
}

bool Library::prefixNeedsSteam(const QString &id) const
{
    return m_store.snapshot().content.games.value(id).runWith != QLatin1String("umu");
}

QString Library::movePrefix(const QString &id, const QString &folder, const QString &launchOptions)
{
    if (m_store.readOnly())
        return tr("Not saved: %1").arg(m_store.versionStatus().reason);
    if (movingPrefixes())
        return tr("Another prefix is being moved.");
    return startPrefixMove(id, folder, launchOptions, false).text;
}

PrefixMove::Failure Library::startPrefixMove(const QString &id, const QString &folder,
                                             const QString &launchOptions, bool batch)
{
    const QVariantMap question = prefixQuestion(id, folder, false, launchOptions);
    const QString from = question.value(QStringLiteral("from")).toString();
    const auto sharedRefusal = [this, id, from] {
        QStringList names;
        for (const PrefixUser &user : prefixGames(id, from))
            names.append(user.name);
        if (names.isEmpty())
            return QString();
        return (names.size() == 1 ? tr("%1 uses the prefix too, so it can't be moved.")
                                  : tr("%1 use the prefix too, so it can't be moved."))
            .arg(listed(names));
    };
    if (question.value(QStringLiteral("ask")).toString() == QLatin1String("shared"))
        return {sharedRefusal(), tr("Shared prefix")};
    if (question.value(QStringLiteral("ask")).toString() == QLatin1String("blocked")) {
        return {question.value(QStringLiteral("why")).toString(),
                holdReason(prefixHold(id, from, launchOptions)).reason};
    }
    if (question.value(QStringLiteral("ask")).toString() != QLatin1String("move"))
        return {tr("There's no prefix to move there."), tr("Nothing to move")};
    const GameFile game = m_store.snapshot().content.games.value(id);
    QString to = question.value(QStringLiteral("to")).toString();
    if (!folder.isEmpty()) {
        if (LaunchOptions::setsPrefix(launchOptions))
            return {tr("Remove STEAM_COMPAT_DATA_PATH from the launch options first"), tr("Set in launch options")};
        const PrefixCheck::Result r = PrefixCheck::check(folder, m_store.prefixContext());
        if (!r.ok())
            return {r.problem, tr("Folder not usable")};
        to = r.folder;
    }
    QList<std::pair<QString, QVariant>> values{
        {QStringLiteral("prefix_dir"), folder.isEmpty() ? QVariant() : QVariant(m_store.writtenPath(to))}};
    // With the folder, as the user's own variable may have had to come out of them first.
    if (launchOptions.trimmed() != game.launchOptions.trimmed())
        values.append({QStringLiteral("launch_options"), launchOptions.trimmed()});
    if (!folder.isEmpty() && !present(to))
        values.append({QStringLiteral("prefix_made"), m_store.writtenPath(to)});

    PrefixMoveJob::Hooks hooks;
    // Asked again before the setting changes and the old folder goes: another game may have taken it up.
    hooks.guard = [this, id, from, launchOptions, sharedRefusal, batch]() -> PrefixMove::Failure {
        // A batch words what changed under it its own way.
        if (batch) {
            if (const PrefixMove::Failure why = sharedReason(id, from, true); !why.isEmpty())
                return why;
            if (PrefixMove::Failure why = holdReason(prefixHold(id, from, launchOptions)); !why.isEmpty()) {
                why.text += u'.';
                return why;
            }
            return useReason(id, true);
        }
        if (const QString why = sharedRefusal(); !why.isEmpty())
            return why;
        if (const QString why = prefixMoveRefusal(id, from, launchOptions); !why.isEmpty())
            return why;
        return m_prefixGuard ? m_prefixGuard(id) : QString();
    };
    hooks.commit = [this, id, values, moved = noteMove(from, to)]() -> PrefixMove::Failure {
        return {commitPrefixMove(id, values, moved), tr("Not saved")};
    };
    hooks.trash = m_trash;
    m_prefixMove.start(from, to, false, hooks);
    return {};
}

PrefixMove::Failure Library::sharedReason(const QString &id, const QString &folder, bool recheck) const
{
    QStringList names;
    for (const PrefixUser &user : prefixGames(id, folder))
        names.append(user.name);
    if (names.isEmpty())
        return {};
    const QString who = names.size() > 2 ? tr("%1 games").arg(names.size()) : listed(names);
    return {(recheck ? tr("Now shared with %1.") : tr("Shared with %1")).arg(who), tr("Shared prefix")};
}

PrefixMove::Failure Library::holdReason(const PrefixHold &hold)
{
    if (!hold.holds.isEmpty())
        return {tr("Holds %1's files").arg(hold.holds), tr("Holds other files")};
    if (hold.namedBy.isEmpty())
        return {};
    return {tr("%1's launch options name a folder in it").arg(hold.namedBy), tr("Named in launch options")};
}

PrefixMove::Failure Library::useReason(const QString &id, bool recheck) const
{
    switch (m_prefixUse ? m_prefixUse(id) : PrefixUse::Free) {
    case PrefixUse::Game:
        return {recheck ? tr("It's running now.") : tr("Running now"), tr("In use")};
    case PrefixUse::ModManager:
        return {recheck ? tr("Its mod manager is running.") : tr("Its mod manager is running"), tr("In use")};
    case PrefixUse::Program:
        return {recheck ? tr("A program is running in it.") : tr("A program is running in it"), tr("In use")};
    // Steam is closed by the move itself; one that starts during it stops the game it reaches.
    case PrefixUse::Steam:
        return recheck ? PrefixMove::Failure(tr("Steam was started."), tr("Steam started")) : PrefixMove::Failure();
    case PrefixUse::Free:
        break;
    }
    return {};
}

std::optional<PrefixBatch::Item> Library::prefixCandidate(const QString &id, const QString &defaultFolder,
                                                          const QStringList &reserved, bool recheck) const
{
    const LibrarySnapshot &s = m_store.snapshot();
    const GameFile game = s.content.games.value(id);
    const Game *shown = gameIncludingHidden(id);
    if (!shown || game.platform != kProtonPlatform || game.proton.isEmpty())
        return std::nullopt;
    const QString &home = m_store.installLocations().home;
    PrefixBatch::Item item;
    item.id = id;
    item.title = shown->title;
    const bool ownVariable = LaunchOptions::setsPrefix(game.launchOptions);
    if (!game.prefixDir.isEmpty()) {
        item.from = GamePrefix::customFolder(game.prefixDir, home);
        item.madeHere = shown->prefixMade;
    } else if (ownVariable) {
        item.from = LaunchOptions::plainPrefix(game.launchOptions, home).value_or(QString());
    } else {
        item.from = GamePrefix::folder({id, game.platform, quint32(game.shortcut)}, s.steam.libraries);
        item.fromSteam = true;
    }
    if (!item.from.isEmpty()) {
        const auto inDefault = [&defaultFolder](const QString &path) {
            return sameFolder(QFileInfo(path).path(), defaultFolder);
        };
        if (inDefault(item.from) || inDefault(PrefixCheck::resolved(item.from)))
            return std::nullopt;
    }

    const auto blocked = [&item](const PrefixMove::Failure &why) {
        item.state = PrefixBatch::State::Blocked;
        item.why = why.text;
        item.reason = why.reason;
        return item;
    };
    const auto sentence = [recheck](PrefixMove::Failure why) {
        if (recheck)
            why.text += u'.';
        return why;
    };
    // Steam's compatdata may not be made yet, so there only the drive itself is asked about.
    const bool there = !item.fromSteam ? !item.from.isEmpty() && GamePrefix::available(item.from)
        : !s.steam.libraries.isEmpty() && GamePrefix::unmountedPoint(item.from).isEmpty()
            && QFileInfo(s.steam.libraries.first()).isDir();
    // Only where the drive can be asked: a prefix out of reach may still hold saves.
    const bool none = item.from.isEmpty() ? item.fromSteam : there && !PrefixCheck::isPrefix(item.from);
    if (!shown->installed && none)
        return std::nullopt;
    if (ownVariable)
        return blocked(sentence({tr("Its launch options set the prefix"), tr("Set in launch options")}));
    if (!there)
        return blocked(sentence({tr("Its drive isn't connected"), tr("Drive missing")}));
    if (const PrefixMove::Failure why = useReason(id, recheck); !why.isEmpty())
        return blocked(why);
    // A game Steam has no shortcut for yet has no folder of Steam's.
    if (!item.from.isEmpty()) {
        if (const PrefixMove::Failure why = sharedReason(id, item.from, recheck); !why.isEmpty())
            return blocked(why);
    }

    const QString to = m_store.newPrefixFolder(item.title, reserved);
    const QVariantMap question = item.from.isEmpty() ? QVariantMap() : prefixQuestion(id, to, false);
    const QString ask = question.value(QStringLiteral("ask")).toString();
    if (ask == QLatin1String("blocked"))
        return blocked(sentence(holdReason(prefixHold(id, item.from, game.launchOptions))));
    item.to = to;
    item.state = ask.isEmpty() ? PrefixBatch::State::Assign : PrefixBatch::State::Move;
    item.otherDrive = !ask.isEmpty() && !question.value(QStringLiteral("sameDrive")).toBool();
    return item;
}

QList<PrefixBatch::Item> Library::prefixCandidates() const
{
    const QString folder = m_store.defaultPrefixFolder();
    QList<PrefixBatch::Item> out;
    if (folder.isEmpty() || !GamePrefix::unmountedPoint(folder).isEmpty() || !QFileInfo(folder).isDir())
        return out;
    QStringList reserved;
    for (const Game &g : m_games) {
        if (const auto item = prefixCandidate(g.id, folder, reserved, false)) {
            if (!item->to.isEmpty())
                reserved.append(item->to);
            out.append(*item);
        }
    }
    return out;
}

QVariantList Library::prefixMoveCandidates() const
{
    const auto written = [this](const QString &path) {
        return path.isEmpty() ? QString() : m_store.writtenPath(path);
    };
    QVariantList out;
    for (const PrefixBatch::Item &item : prefixCandidates()) {
        const QString state = item.state == PrefixBatch::State::Move ? QStringLiteral("move")
            : item.state == PrefixBatch::State::Assign ? QStringLiteral("assign")
                                                       : QStringLiteral("blocked");
        out.append(QVariantMap{{QStringLiteral("id"), item.id},
                               {QStringLiteral("title"), item.title},
                               {QStringLiteral("from"), written(item.from)},
                               {QStringLiteral("to"), written(item.to)},
                               {QStringLiteral("state"), state},
                               {QStringLiteral("why"), item.why},
                               {QStringLiteral("madeHere"), item.madeHere},
                               {QStringLiteral("fromSteam"), item.fromSteam},
                               {QStringLiteral("needsSteam"), prefixNeedsSteam(item.id)},
                               {QStringLiteral("otherDrive"), item.otherDrive}});
    }
    return out;
}

void Library::moveSize(const QStringList &ids)
{
    // The running batch's bar is counted from the sizes it has.
    if (m_prefixBatch.running())
        return;
    QList<PrefixBatch::Item> items = prefixCandidates();
    items.removeIf([&ids](const PrefixBatch::Item &item) { return !ids.contains(item.id); });
    m_prefixBatch.measure(items);
}

double Library::prefixFolderFree() const
{
    const QString folder = m_store.defaultPrefixFolder();
    // The drive of the folders in it.
    return folder.isEmpty() ? -1.0 : double(m_prefixMove.freeSpace(folder + QStringLiteral("/prefix")));
}

QString Library::movePrefixes(const QStringList &ids)
{
    if (m_store.readOnly())
        return tr("Not saved: %1").arg(m_store.versionStatus().reason);
    if (movingPrefixes())
        return tr("Another prefix is being moved.");
    const QList<PrefixBatch::Item> candidates = prefixCandidates();
    QList<PrefixBatch::Item> items;
    for (const QString &id : ids) {
        const auto it = std::find_if(candidates.cbegin(), candidates.cend(),
                                     [&id](const PrefixBatch::Item &item) { return item.id == id; });
        if (it != candidates.cend())
            items.append(*it);
    }
    if (items.isEmpty())
        return tr("There's no prefix to move there.");

    PrefixBatch::Hooks hooks;
    hooks.check = [this](const QString &id) {
        const QString folder = m_store.defaultPrefixFolder();
        PrefixBatch::Item gone;
        gone.id = id;
        if (folder.isEmpty() || !GamePrefix::unmountedPoint(folder).isEmpty() || !QFileInfo(folder).isDir()) {
            gone.why = tr("The default folder isn't available.");
            gone.reason = tr("Folder unavailable");
            return gone;
        }
        if (const auto item = prefixCandidate(id, folder, {}, true))
            return *item;
        gone.why = tr("There's nothing to move any more.");
        gone.reason = tr("Nothing to move");
        return gone;
    };
    hooks.move = [this](const PrefixBatch::Item &item) {
        const QString options = m_store.snapshot().content.games.value(item.id).launchOptions;
        return startPrefixMove(item.id, item.to, options, true);
    };
    hooks.assign = [this](const PrefixBatch::Item &item) { return assignPrefix(item); };
    hooks.written = [this](const QString &path) { return m_store.writtenPath(path); };
    m_prefixBatch.start(items, hooks);
    return {};
}

QString Library::assignPrefix(const PrefixBatch::Item &item)
{
    const QString error =
        m_store.setGameValues(item.id, {{QStringLiteral("prefix_dir"), m_store.writtenPath(item.to)}});
    if (!error.isEmpty())
        return error;
    // As after a move: an Undo from before would point the game back at the old folder.
    m_store.notePrefixMoved(item.id);
    m_undo.clear();
    return {};
}

QString Library::copyPrefix(const QString &source, const QString &target)
{
    if (movingPrefixes())
        return tr("Another prefix is being moved.");
    const PrefixCheck::Result from = PrefixCheck::check(source, m_store.prefixContext());
    if (!from.ok())
        return from.problem;
    const PrefixCheck::Result to = PrefixCheck::check(target, m_store.prefixContext());
    if (!to.ok())
        return to.problem;
    if (to.content == PrefixCheck::Content::Prefix)
        return tr("Choose an empty folder or an existing prefix");
    PrefixMoveJob::Hooks hooks;
    hooks.commit = [folder = to.folder] {
        return PrefixCheck::linkForProton(folder, qEnvironmentVariable("USER"));
    };
    m_prefixMove.start(from.folder, to.folder, true, hooks);
    return {};
}
