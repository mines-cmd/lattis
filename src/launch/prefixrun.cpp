#include "prefixrun.h"
#include "gameid.h"
#include "paths.h"

#include <QCoreApplication>
#include <QFileInfo>

#include <algorithm>

namespace PrefixRun {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("PrefixRun", text);
}

Target failed(Target target, Problem problem, const QString &text)
{
    target.problem = problem;
    target.problemText = text;
    return target;
}

// The build the prefix was last set up with, as a name; nullopt when the game runs without Proton.
std::optional<QString> protonName(const Game &game, const GameFile &file, const SteamState &steam)
{
    if (game.platform == kProtonPlatform && file.runWith == Umu::kRunWith)
        return file.proton; // empty = umu's own
    // A Steam game's is what Steam has, not the file's, which may still be waiting for Steam to close.
    const bool proton = game.platform == kProtonPlatform;
    QString name = proton ? file.proton : QString();
    const qint64 appId = proton ? file.shortcut : GameId::steamAppId(game.id);
    if (name.isEmpty() && appId > 0)
        name = steam.compatTools.value(appId);
    if (name.isEmpty())
        name = steam.compatTools.value(0);
    return name.isEmpty() ? std::nullopt : std::optional(name);
}

bool made(const QString &folder)
{
    return QFileInfo(GamePrefix::driveC(folder)).isDir();
}
}

bool offered(const Game &game)
{
    return game.platform == kProtonPlatform || (game.platform == kSteamPlatform && GameId::steamAppId(game.id) > 0);
}

bool listed(const Game &game, const SteamState &steam)
{
    if (!offered(game))
        return false;
    if (game.platform != kSteamPlatform)
        return true;
    // Not Steam's default (app 0): it stands for native Linux games too.
    if (steam.compatTools.contains(GameId::steamAppId(game.id)))
        return true;
    const QStringList folders = GamePrefix::folders({game.id, kSteamPlatform, 0}, steam.libraries);
    return std::any_of(folders.cbegin(), folders.cend(), made);
}

Target target(const Game &game, const GameFile &file, const SteamState &steam, const QList<Umu::Version> &versions,
              const QString &home)
{
    Target out{game.id};
    if (!offered(game))
        return failed(out, Problem::NotOffered, tr("%1 has no prefix to run programs in").arg(game.title));
    const std::optional<QString> proton = protonName(game, file, steam);
    if (!proton) {
        return failed(out, Problem::NoProton,
                      tr("%1 has no Proton version in Steam, so it has no prefix to run programs in").arg(game.title));
    }

    GamePrefix::Owner owner{game.id, game.platform, quint32(file.shortcut)};
    if (game.platform == kProtonPlatform) {
        owner.chosen = GamePrefix::customFolder(file.prefixDir, home);
        if (file.prefixDir.isEmpty())
            GamePrefix::followOwnVariable(owner, file.launchOptions, home);
        if (owner.ownVariable && owner.chosen.isEmpty()) {
            return failed(out, Problem::UnknownPrefix,
                          tr("%1's launch options set its prefix in a way Lattis can't follow").arg(game.title));
        }
    }
    // A Steam game's may be in any library.
    const QStringList folders = GamePrefix::folders(owner, steam.libraries);
    out.prefixFolder = folders.value(0);
    for (const QString &folder : folders) {
        if (made(folder)) {
            out.prefixFolder = folder;
            break;
        }
    }
    if (!owner.chosen.isEmpty() && !GamePrefix::available(owner.chosen)) {
        return failed(out, Problem::UnavailablePrefix,
                      tr("%1's prefix folder isn't available: %2").arg(game.title, Paths::tilde(owner.chosen, home)));
    }
    // Proton doesn't create a prefix for runinprefix: it fails and leaves half of one behind.
    if (out.prefixFolder.isEmpty() || !made(out.prefixFolder)) {
        return failed(out, Problem::MissingPrefix,
                      tr("Run %1 once first, so Proton creates its prefix").arg(game.title));
    }
    out.layout = GamePrefix::layout(out.prefixFolder);

    QString problem;
    out.protonPath = Umu::protonPath(*proton, versions, &problem);
    if (out.protonPath.isEmpty())
        return failed(out, Problem::MissingProton, problem);

    const LaunchOptions::Parts options = LaunchOptions::parse(file.launchOptions);
    if (!options.problem.isEmpty()) {
        return failed(out, Problem::BadOptions,
                      tr("Can't run a program for %1: %2").arg(game.title, options.problem));
    }
    out.options.env = options.env;
    return out;
}

Umu::Command command(const Target &target, const QString &umuRun, const QString &program, const QString &verb)
{
    if (!target.ok()) {
        Umu::Command out;
        out.problem = target.problemText;
        return out;
    }
    return Umu::build(
        {umuRun, program, QString(), target.prefixFolder, target.protonPath, target.options, target.gameId, verb});
}
}
