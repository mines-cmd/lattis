// Library's side of a game's own prefix folder: what Properties and Settings ask while one is chosen,
// and the move or copy a Save starts.
#include "library.h"
#include "gameprefix.h"
#include "launchoptions.h"
#include "modmanagers.h"
#include "prefixcheck.h"

#include <QDir>
#include <QFileInfo>
#include <QUrl>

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
    const QString real = QFileInfo(a).canonicalFilePath();
    return real.isEmpty() ? QDir::cleanPath(a) == QDir::cleanPath(b) : real == QFileInfo(b).canonicalFilePath();
}

QVariantMap prefixMap(const PrefixCheck::Result &r, const LibraryStore &store)
{
    const bool existing = r.content == PrefixCheck::Content::Prefix;
    return {{QStringLiteral("folder"), r.folder.isEmpty() ? QString() : store.writtenPath(r.folder)},
            {QStringLiteral("problem"), r.problem},
            {QStringLiteral("warnings"), r.warnings},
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
    QStringList managers;
    for (const ModManager &manager : prefixManagers(id))
        managers.append(manager.name);
    return {{QStringLiteral("ask"), ask},
            {QStringLiteral("from"), from},
            {QStringLiteral("to"), to},
            {QStringLiteral("toSteam"), folder.isEmpty()},
            {QStringLiteral("sameDrive"), ask == QLatin1String("move") && m_prefixMove.sameDrive(from, to)},
            {QStringLiteral("managers"), managers}};
}

QString Library::movePrefix(const QString &id, const QString &folder, const QString &launchOptions)
{
    if (m_store.readOnly())
        return tr("Not saved: %1").arg(m_store.versionStatus().reason);
    if (m_prefixMove.running())
        return tr("Another prefix is being moved.");
    const QVariantMap question = prefixQuestion(id, folder, false);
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
    hooks.guard = [this, id] { return m_prefixGuard ? m_prefixGuard(id) : QString(); };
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
    m_prefixMove.start(question.value(QStringLiteral("from")).toString(), to, false, hooks);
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
