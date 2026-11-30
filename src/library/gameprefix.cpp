#include "gameprefix.h"
#include "gameid.h"
#include "paths.h"

#include <QDir>
#include <QFileInfo>

namespace GamePrefix {
namespace {
const QString kSteamUser = QStringLiteral("steamuser");

// The sibling users/<name> links to, or the name itself.
QString realUser(const QString &usersFolder, const QString &name)
{
    const QFileInfo info(usersFolder + u'/' + name);
    if (!info.isSymLink())
        return name;
    const QFileInfo target(info.canonicalFilePath());
    return !target.filePath().isEmpty() && target.path() == QFileInfo(usersFolder).canonicalFilePath()
        ? target.fileName()
        : name;
}
}

Owner owner(const Game &game)
{
    return {game.id, game.platform, game.shortcut, game.prefixDir};
}

QString customFolder(const QString &written, const QString &home)
{
    const QString path = Paths::expandHome(written, home);
    return path.startsWith(u'/') ? QDir::cleanPath(path) : QString();
}

QStringList folders(const Owner &owner, const QStringList &steamLibraries)
{
    const auto compatdata = [](const QString &steamapps, qint64 id) {
        return steamapps + QStringLiteral("/compatdata/%1").arg(id);
    };
    QStringList out;
    if (owner.platform == kProtonPlatform) {
        if (!owner.chosen.isEmpty())
            out.append(owner.chosen);
        // Steam keeps a shortcut's prefix in its first library only.
        else if (owner.shortcut != 0 && !steamLibraries.isEmpty())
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

bool available(const QString &folder)
{
    const QFileInfo info(folder);
    if (info.isDir())
        return true;
    return !info.exists() && !info.isSymLink() && QFileInfo(info.path()).isDir();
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

QStringList users(const QString &driveC)
{
    const QString folder = driveC + QStringLiteral("/users");
    const QStringList entries =
        QDir(folder).entryList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
    QStringList out;
    for (const QString &name : entries) {
        if (name.compare(QLatin1String("Public"), Qt::CaseInsensitive) == 0)
            continue;
        const QString real = realUser(folder, name);
        if (!out.contains(real))
            out.append(real);
    }
    if (const qsizetype at = out.indexOf(kSteamUser); at > 0)
        out.move(at, 0);
    return out;
}

QString user(const QString &driveC, const QString &systemUser)
{
    const QString folder = driveC + QStringLiteral("/users");
    if (QFileInfo(folder + u'/' + kSteamUser).isDir())
        return realUser(folder, kSteamUser);
    const QStringList there = users(driveC);
    if (there.contains(systemUser))
        return systemUser;
    return there.isEmpty() ? kSteamUser : there.first();
}

QString userFor(const QString &driveC, const QString &name, const QString &systemUser)
{
    if (name.compare(QLatin1String("Public"), Qt::CaseInsensitive) == 0)
        return name;
    const QString folder = driveC + QStringLiteral("/users");
    return QFileInfo(folder + u'/' + name).isDir() ? realUser(folder, name) : user(driveC, systemUser);
}

QString realPath(const QString &winePrefix, const QString &path)
{
    if (winePrefix.isEmpty())
        return path;
    const QString root = QDir::cleanPath(winePrefix);
    QString out = path;
    const QString pfx = root + QStringLiteral("/pfx");
    if (out.startsWith(pfx + u'/') && QFileInfo(pfx).isSymLink()
        && QFileInfo(pfx).canonicalFilePath() == QFileInfo(root).canonicalFilePath())
        out = root + out.mid(pfx.size());
    const QString usersFolder = root + QStringLiteral("/drive_c/users");
    if (!out.startsWith(usersFolder + u'/'))
        return out;
    const qsizetype start = usersFolder.size() + 1;
    qsizetype end = out.indexOf(u'/', start);
    if (end < 0)
        end = out.size();
    return usersFolder + u'/' + realUser(usersFolder, out.mid(start, end - start)) + out.mid(end);
}
}
