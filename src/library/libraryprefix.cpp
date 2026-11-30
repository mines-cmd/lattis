// Library's side of a game's own prefix folder: what Properties and Settings ask while one is chosen,
// the move or copy a Save starts, and who else uses a prefix.
#include "library.h"
#include "gameprefix.h"
#include "heroicsaves.h"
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
    QString named = LaunchOptions::prefixIn(launchOptions);
    for (const QString &variable : {QStringLiteral("$HOME/"), QStringLiteral("${HOME}/")}) {
        if (named.startsWith(variable))
            named = home + u'/' + named.mid(variable.size());
    }
    const QString path = GamePrefix::customFolder(named, home);
    return !path.isEmpty() && sameFolder(path, folder);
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
    return {{QStringLiteral("path"), path},
            {QStringLiteral("there"), !path.isEmpty() && QFileInfo(path).isDir()},
            {QStringLiteral("available"), available},
            {QStringLiteral("warnings"), warnings}};
}

QVariantMap Library::prefixFolderState(const QString &folder) const
{
    const QString path = GamePrefix::customFolder(folder, m_store.installLocations().home);
    const bool there = !path.isEmpty() && QFileInfo(path).isDir();
    return {{QStringLiteral("path"), path},
            {QStringLiteral("there"), there},
            {QStringLiteral("warning"),
             there ? PrefixCheck::driveWarning(path, m_store.prefixContext(), true) : QString()}};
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
        if ((prefix && sameFolder(prefix->path, folder))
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
    if (!QFileInfo(folder).isDir())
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
        // What of the library's could be inside a prefix besides the programs uninstallPlaces() lists.
        for (const ModManager &manager : s.content.modManagers) {
            if (QFileInfo(manager.exe).isAbsolute() || manager.exe.startsWith(u'~'))
                places.otherGames.append({manager.name, GamePrefix::customFolder(manager.exe, home)});
        }
        for (auto it = s.heroic.installed.cbegin(); it != s.heroic.installed.cend(); ++it) {
            if (it.key() != id && !it->installDir.isEmpty())
                places.otherGames.append({title(it.key()), it->installDir});
        }
        for (auto it = s.romGameFiles.cbegin(); it != s.romGameFiles.cend(); ++it) {
            if (it.key() != id)
                places.otherGames.append({title(it.key()), it->path});
        }
        places.ownPrefix = folder;
    }
    if (QString why = Uninstall::refusal(folder, places); !why.isEmpty()) {
        why[0] = why.at(0).toLower();
        return why;
    }
    return chosen ? PrefixCheck::removalRefusal(folder) : QString();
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

QVariantMap Library::prefixQuestion(const QString &id, const QString &folder, bool becomesPrefix) const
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
            {QStringLiteral("managers"), managers}};
}

QString Library::movePrefix(const QString &id, const QString &folder, const QString &launchOptions)
{
    if (m_store.readOnly())
        return tr("Not saved: %1").arg(m_store.versionStatus().reason);
    if (m_prefixMove.running())
        return tr("Another prefix is being moved.");
    const QVariantMap question = prefixQuestion(id, folder, false);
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
        return sharedRefusal();
    if (question.value(QStringLiteral("ask")).toString() != QLatin1String("move"))
        return tr("There's no prefix to move there.");
    const GameFile game = m_store.snapshot().content.games.value(id);
    QString to = question.value(QStringLiteral("to")).toString();
    if (!folder.isEmpty()) {
        if (LaunchOptions::setsPrefix(launchOptions))
            return tr("Remove STEAM_COMPAT_DATA_PATH from the launch options first");
        const PrefixCheck::Result r = PrefixCheck::check(folder, m_store.prefixContext());
        if (!r.ok())
            return r.problem;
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
    hooks.guard = [this, id, sharedRefusal] {
        if (const QString why = sharedRefusal(); !why.isEmpty())
            return why;
        return m_prefixGuard ? m_prefixGuard(id) : QString();
    };
    hooks.commit = [this, id, values] {
        const QString error = m_store.setGameValues(id, values);
        // An older Undo would point the game back at a folder that's gone.
        if (error.isEmpty()) {
            m_store.notePrefixMoved(id);
            m_undo.clear();
        }
        return error;
    };
    hooks.trash = m_trash;
    m_prefixMove.start(from, to, false, hooks);
    return {};
}

QString Library::copyPrefix(const QString &source, const QString &target)
{
    if (m_prefixMove.running())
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
