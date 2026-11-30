#include "gameprefix.h"
#include "gameid.h"

#include <QFileInfo>

namespace GamePrefix {
Owner owner(const Game &game)
{
    return {game.id, game.platform, game.shortcut};
}

QStringList folders(const Owner &owner, const QStringList &steamLibraries)
{
    const auto compatdata = [](const QString &steamapps, qint64 id) {
        return steamapps + QStringLiteral("/compatdata/%1").arg(id);
    };
    QStringList out;
    if (owner.platform == kProtonPlatform) {
        // Steam keeps a shortcut's prefix in its first library only.
        if (owner.shortcut != 0 && !steamLibraries.isEmpty())
            out.append(compatdata(steamLibraries.first(), owner.shortcut));
    } else if (owner.platform.isEmpty() || owner.platform == kSteamPlatform) {
        if (const qint64 appId = GameId::steamAppId(owner.id); appId > 0) {
            for (const QString &steamapps : steamLibraries)
                out.append(compatdata(steamapps, appId));
        }
    }
    return out;
}

QString folder(const Owner &owner, const QStringList &steamLibraries)
{
    return folders(owner, steamLibraries).value(0);
}

Lookup lookup(const QStringList &steamLibraries)
{
    return [steamLibraries](const Game &game) { return folder(owner(game), steamLibraries); };
}

Layout layout(const QString &folder)
{
    const QFileInfo pfx(folder + QStringLiteral("/pfx"));
    const bool realPfx = !pfx.isSymLink() && pfx.isDir();
    if (folder.isEmpty() || realPfx || !QFileInfo(folder + QStringLiteral("/drive_c")).isDir())
        return Layout::Steam;
    return pfx.isSymLink() ? Layout::Umu : Layout::Wine;
}

QString winePrefix(const QString &folder)
{
    if (folder.isEmpty())
        return {};
    return layout(folder) == Layout::Steam ? folder + QStringLiteral("/pfx") : folder;
}

QString driveC(const QString &folder)
{
    return folder.isEmpty() ? QString() : winePrefix(folder) + QStringLiteral("/drive_c");
}
}
