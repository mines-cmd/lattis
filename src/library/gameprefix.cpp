#include "gameprefix.h"
#include "gameid.h"
#include "launchoptions.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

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

// The `column`th field of each line of a mount table, with its octal escapes decoded.
QList<QStringList> mountTable(const char *variable, const QString &fallback)
{
    const QString named = qEnvironmentVariable(variable);
    QFile file(named.isEmpty() ? fallback : named);
    QList<QStringList> out;
    if (!file.open(QIODevice::ReadOnly))
        return out;
    const QList<QByteArray> lines = file.readAll().split('\n');
    for (const QByteArray &line : lines) {
        QStringList fields = QString::fromUtf8(line).simplified().split(u' ', Qt::SkipEmptyParts);
        if (fields.isEmpty() || fields.first().startsWith(u'#'))
            continue;
        for (QString &field : fields) {
            field.replace(QLatin1String("\\040"), QLatin1String(" "))
                .replace(QLatin1String("\\011"), QLatin1String("\t"))
                .replace(QLatin1String("\\134"), QLatin1String("\\"));
        }
        out.append(fields);
    }
    return out;
}

bool mounted(const QString &point)
{
    const QString canonical = QFileInfo(point).canonicalFilePath();
    // 0 = nothing there, 1 = only an automounter waiting, 2 = mounted.
    const auto state = [&] {
        int found = 0;
        const QList<QStringList> table = mountTable("LATTIS_MOUNTINFO", QStringLiteral("/proc/self/mountinfo"));
        for (const QStringList &fields : table) {
            const qsizetype dash = fields.indexOf(QLatin1String("-"));
            if (fields.size() < 5 || dash < 0 || (fields.at(4) != point && fields.at(4) != canonical))
                continue;
            found = std::max(found, fields.value(dash + 1) == QLatin1String("autofs") ? 1 : 2);
        }
        return found;
    };
    const int now = state();
    if (now != 1)
        return now == 2;
    QFileInfo(point + QStringLiteral("/.")).exists(); // asks the automounter for it
    return state() == 2;
}

// The path with the links in the part of it that exists followed.
QString followed(const QString &path)
{
    QString head = path;
    QString tail;
    while (head.size() > 1) {
        if (const QString real = QFileInfo(head).canonicalFilePath(); !real.isEmpty())
            return real + tail;
        const qsizetype slash = head.lastIndexOf(u'/');
        tail.prepend(head.mid(slash));
        head.truncate(std::max<qsizetype>(slash, 1));
    }
    return path;
}
}

Owner owner(const Game &game, const QString &home)
{
    Owner out{game.id, game.platform, game.shortcut, game.prefixDir};
    if (game.platform == kProtonPlatform && game.prefixDir.isEmpty())
        followOwnVariable(out, game.launchOptions, home);
    return out;
}

void followOwnVariable(Owner &owner, const QString &launchOptions, const QString &home)
{
    if (const auto folder = LaunchOptions::plainPrefix(launchOptions, home)) {
        owner.chosen = *folder;
        owner.ownVariable = true;
    }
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
        else if (!owner.ownVariable && owner.shortcut != 0 && !steamLibraries.isEmpty())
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

QString unmountedPoint(const QString &folder)
{
    if (folder.isEmpty())
        return {};
    const QString written = QDir::cleanPath(folder);
    const QString real = followed(written);
    const QList<QStringList> table = mountTable("LATTIS_FSTAB", QStringLiteral("/etc/fstab"));
    for (const QStringList &fields : table) {
        const QString point = QDir::cleanPath(fields.value(1));
        if (!point.startsWith(u'/') || point == u"/")
            continue;
        const auto holds = [&point](const QString &path) { return path == point || path.startsWith(point + u'/'); };
        if ((holds(written) || holds(real)) && !mounted(point))
            return point;
    }
    return {};
}

bool available(const QString &folder)
{
    if (!unmountedPoint(folder).isEmpty())
        return false;
    const QFileInfo info(folder);
    if (info.isDir())
        return true;
    return !info.exists() && !info.isSymLink() && QFileInfo(info.path()).isDir();
}

Lookup lookup(const QStringList &steamLibraries, const QString &home)
{
    return [steamLibraries, home](const Game &game) { return folder(owner(game, home), steamLibraries); };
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
