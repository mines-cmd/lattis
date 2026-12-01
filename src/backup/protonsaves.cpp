#include "protonsaves.h"
#include "libraryfiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace ProtonSaves {
namespace {
const QString kPfx = QStringLiteral("pfx/");
const QString kDrive = QStringLiteral("drive_c/");
const QString kUsers = QStringLiteral("drive_c/users/");

QString tr(const char *text)
{
    return QCoreApplication::translate("ProtonSaves", text);
}

// A folder that holds more than a game, so it can't be left out as one: the prefix, its drive and
// Windows folders, a user's folders.
bool tooBroadForAGame(const QString &root, const QString &relative)
{
    if (!relative.startsWith(root + kDrive))
        return relative == QLatin1String("pfx") || relative == root + QStringLiteral("drive_c");
    const QString inDrive = relative.mid(root.size() + kDrive.size()).toLower();
    if (inDrive == QLatin1String("windows") || inDrive.startsWith(QLatin1String("windows/")))
        return true;
    static const QStringList shared{QStringLiteral("users"), QStringLiteral("program files"),
                                    QStringLiteral("program files (x86)"), QStringLiteral("programdata")};
    if (shared.contains(inDrive))
        return true;
    if (!inDrive.startsWith(QLatin1String("users/")))
        return false;
    static const QStringList inUser{
        QString(), QStringLiteral("documents"), QStringLiteral("documents/my games"), QStringLiteral("desktop"),
        QStringLiteral("downloads"), QStringLiteral("saved games"), QStringLiteral("appdata"),
        QStringLiteral("appdata/local"), QStringLiteral("appdata/locallow"), QStringLiteral("appdata/roaming")};
    return inUser.contains(inDrive.section(u'/', 2));
}

bool isInside(const QString &relative, const QStringList &folders)
{
    return std::any_of(folders.cbegin(), folders.cend(), [&](const QString &folder) {
        return relative == folder || relative.startsWith(folder + u'/');
    });
}

bool hasFiles(const QString &folder)
{
    return QDirIterator(folder, QDir::Files | QDir::System | QDir::Hidden, QDirIterator::Subdirectories).hasNext();
}

void walk(const Prefix &prefix, const QString &relative,
          const std::function<bool(const QString &, const QFileInfo &, Entry)> &visit)
{
    const QDir dir(relative.isEmpty() ? prefix.path : prefix.path + u'/' + relative);
    const QFileInfoList entries =
        dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
    for (const QFileInfo &info : entries) {
        const QString path = relative.isEmpty() ? info.fileName() : relative + u'/' + info.fileName();
        const bool link = info.isSymLink();
        const bool folder = !link && info.isDir();
        const Entry kind = classify(prefix, path, folder, link ? info.readSymLink() : QString());
        if (visit(path, info, kind) && folder)
            walk(prefix, path, visit);
    }
}

void noteLeftOut(const Prefix &prefix, const QString &relative, const QFileInfo &info, QList<LeftOut> &out)
{
    if (prefix.gameFolders.contains(relative)) {
        out.append({LeftOut::Why::Game, relative});
    } else if (info.isSymLink() && info.isDir() && relative.startsWith(prefix.root + kUsers)) {
        const QString inside = QFileInfo(prefix.path).canonicalFilePath() + u'/';
        if (!(info.canonicalFilePath() + u'/').startsWith(inside))
            out.append({LeftOut::Why::LinkedOut, relative});
    }
}

void noteOldDrive(const Prefix &prefix, QList<LeftOut> &out)
{
    const QFileInfo drive(prefix.path + QStringLiteral("/drive_c"));
    if (!prefix.root.isEmpty() && !drive.isSymLink() && drive.isDir())
        out.append({LeftOut::Why::OldDriveC, QStringLiteral("drive_c")});
}
}

QStringList installDirs(const QList<Game> &games)
{
    QStringList out;
    for (const Game &game : games) {
        if (game.platform != kProtonPlatform)
            continue;
        if (!game.installDir.isEmpty())
            out.append(game.installDir);
        else if (!game.exe.isEmpty())
            out.append(QFileInfo(game.exe).absolutePath());
    }
    return out;
}

std::optional<Prefix> Prefix::read(const QString &path, const QStringList &installDirs)
{
    QFile tracked(path + QStringLiteral("/tracked_files"));
    if (path.isEmpty() || !tracked.open(QIODevice::ReadOnly))
        return std::nullopt;
    Prefix prefix;
    prefix.path = path;
    if (GamePrefix::layout(path) == GamePrefix::Layout::Steam)
        prefix.root = kPfx;
    const QString wine = GamePrefix::winePrefix(path);
    const auto add = [&](const QString &entry) {
        prefix.protonFiles.insert(prefix.root + entry);
        // Listed under steamuser, found under the folder that name links to.
        if (entry.startsWith(kUsers))
            prefix.protonFiles.insert(prefix.root + GamePrefix::realPath(wine, wine + u'/' + entry).mid(wine.size() + 1));
    };
    // Paths relative to the Wine prefix, a folder's ending in /; only files and links are Proton's,
    // the folders hold the game's files too (drive_c/users/…).
    for (const QByteArray &line : tracked.readAll().split('\n')) {
        const QString entry = QString::fromUtf8(line).trimmed();
        if (!entry.isEmpty() && !entry.endsWith(u'/'))
            add(entry);
    }
    // GE-Proton's upscaler DLLs (FSR4's is 66 MB), which tracked_files doesn't list:
    // {"fsr4_files": {"drive_c/windows/system32/amdxcffx64.dll": {…}}}.
    QFile upscaler(path + QStringLiteral("/upscaler_files"));
    if (upscaler.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(upscaler.readAll()).object();
        for (const QJsonValue &group : root) {
            for (const QString &file : group.toObject().keys())
                add(file);
        }
    }
    const QString canonical = QFileInfo(path).canonicalFilePath() + u'/';
    for (const QString &dir : installDirs) {
        const QString real = QFileInfo(dir).canonicalFilePath();
        if (!real.startsWith(canonical))
            continue;
        const QString relative = real.mid(canonical.size());
        if (!tooBroadForAGame(prefix.root, relative))
            prefix.gameFolders.append(relative);
    }
    return prefix;
}

Entry classify(const Prefix &prefix, const QString &relative, bool isFolder, const QString &linkTarget)
{
    if (isInside(relative, prefix.gameFolders))
        return Entry::Proton;
    const bool flat = prefix.root.isEmpty();
    const auto under = [&](QLatin1String folder) {
        return relative == folder || relative.startsWith(folder + u'/');
    };
    const bool inWine = flat ? under(QLatin1String("drive_c")) || under(QLatin1String("dosdevices"))
                                   || relative == QLatin1String("creation_sync_guard")
                                   || (!relative.contains(u'/')
                                       && (relative.endsWith(QLatin1String(".reg"))
                                           || relative.endsWith(QLatin1String(".reg.old"))))
                             : relative.startsWith(prefix.root);
    // At the top of the prefix folder, the prefix and what says which Proton made it are the game's;
    // the rest is Proton's bookkeeping (tracked_files, upscaler_files, gstreamer-1.0/…).
    if (!inWine) {
        if (relative == QLatin1String("version") || relative == QLatin1String("config_info")
            || (!flat && relative == QLatin1String("pfx")))
            return Entry::Save;
        return relative == QLatin1String("pfx.lock") ? Entry::Drop : Entry::Proton;
    }

    const QString inPfx = relative.mid(prefix.root.size());
    // The drive links (z: → /) and the guard Proton makes the prefix under.
    if (inPfx == QLatin1String("dosdevices") || inPfx.startsWith(QLatin1String("dosdevices/"))
        || inPfx == QLatin1String("creation_sync_guard"))
        return Entry::Proton;
    const bool topOfPfx = !inPfx.contains(u'/');
    if (topOfPfx && inPfx.endsWith(QLatin1String(".reg.old")))
        return Entry::Drop;
    static const QRegularExpression temp(QStringLiteral("^drive_c/users/[^/]+/AppData/Local/Temp(/|$)"));
    if (temp.match(inPfx).hasMatch())
        return Entry::Drop;
    // A user folder that is a link (steamuser → the Linux user's, or the other way) is how the prefix
    // is set up, so a restore keeps the current prefix's.
    if (!linkTarget.isEmpty() && inPfx.startsWith(kUsers) && inPfx.indexOf(u'/', kUsers.size()) < 0)
        return Entry::Proton;
    if (isFolder)
        return Entry::Save;

    // Games save settings, and sometimes progress, in the registry, though Proton lists it.
    if (topOfPfx && inPfx.endsWith(QLatin1String(".reg")))
        return Entry::Save;
    if (prefix.protonFiles.contains(relative))
        return Entry::Proton;
    // Links out of the prefix are Proton's (fonts and DLLs in its own folder); the ones
    // inside it (My Documents → ./Documents) are the prefix's.
    if (!linkTarget.isEmpty()) {
        if (QDir::isAbsolutePath(linkTarget))
            return Entry::Proton;
        const QString resolved = QDir::cleanPath(QFileInfo(relative).path() + u'/' + linkTarget);
        if (resolved == QLatin1String("..") || resolved.startsWith(QLatin1String("../")))
            return Entry::Proton;
    }
    return Entry::Save;
}

Archive::Skip skip(const Prefix &prefix)
{
    return [prefix](const QString &relative) {
        const QFileInfo info(prefix.path + u'/' + relative);
        const bool link = info.isSymLink();
        return classify(prefix, relative, !link && info.isDir(), link ? info.readSymLink() : QString()) != Entry::Save;
    };
}

QStringList carryOver(const Prefix &prefix)
{
    QStringList out;
    walk(prefix, {}, [&](const QString &path, const QFileInfo &, Entry kind) {
        if (kind == Entry::Proton)
            out.append(path);
        return kind == Entry::Save;
    });
    out.sort();
    return out;
}

QString adapt(const QString &staging, const Prefix &current, const QString &systemUser)
{
    const auto move = [](const QString &from, const QString &to) {
        return QDir().rename(from, to) ? QString() : tr("Can't move %1 to %2").arg(from, to);
    };
    const auto entries = [](const QString &folder) {
        return QDir(folder).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    };
    const QString pfx = staging + QStringLiteral("/pfx");
    const bool backedUpSteam = !QFileInfo(pfx).isSymLink() && QFileInfo(pfx).isDir();
    if (current.root.isEmpty() && backedUpSteam) {
        for (const QString &name : entries(pfx)) {
            if (const QString error = move(pfx + u'/' + name, staging + u'/' + name); !error.isEmpty())
                return error;
        }
        if (!QDir().rmdir(pfx))
            return tr("Can't remove %1").arg(pfx);
    } else if (!current.root.isEmpty() && !backedUpSteam && QFileInfo(staging + QStringLiteral("/drive_c")).isDir()) {
        QStringList names = entries(staging);
        names.removeAll(QStringLiteral("version"));
        names.removeAll(QStringLiteral("config_info"));
        if (!QDir().mkdir(pfx))
            return tr("Can't create %1").arg(pfx);
        for (const QString &name : std::as_const(names)) {
            if (const QString error = move(staging + u'/' + name, pfx + u'/' + name); !error.isEmpty())
                return error;
        }
    }

    const QString users = staging + u'/' + current.root + QStringLiteral("drive_c/users");
    const QString currentDrive = GamePrefix::driveC(current.path);
    for (const QString &name : entries(users)) {
        const QFileInfo info(users + u'/' + name);
        if (info.isSymLink() || !info.isDir())
            continue;
        const QString to = GamePrefix::userFor(currentDrive, name, systemUser);
        const QFileInfo taken(users + u'/' + to);
        // With both users in the backup, the second stays under its own name.
        if (to == name || taken.exists() || taken.isSymLink())
            continue;
        if (const QString error = move(info.filePath(), taken.filePath()); !error.isEmpty())
            return error;
    }

    // Where the current prefix has a link out (Documents → the home) and the backup only empty
    // folders, the link is kept.
    for (const QString &relative : carryOver(current)) {
        const QFileInfo now(current.path + u'/' + relative);
        const QFileInfo staged(staging + u'/' + relative);
        if (relative.startsWith(current.root + kUsers) && now.isSymLink() && !staged.isSymLink() && staged.isDir()
            && !hasFiles(staged.filePath()))
            Archive::removeTree(staged.filePath());
    }
    return {};
}

QList<LeftOut> leftOut(const Prefix &prefix)
{
    QList<LeftOut> out;
    walk(prefix, {}, [&](const QString &path, const QFileInfo &info, Entry kind) {
        if (kind == Entry::Proton)
            noteLeftOut(prefix, path, info, out);
        return kind == Entry::Save;
    });
    noteOldDrive(prefix, out);
    return out;
}

QString leftOutText(const QList<LeftOut> &left)
{
    const auto paths = [&](LeftOut::Why why) {
        QStringList out;
        for (const LeftOut &one : left) {
            if (one.why == why)
                out.append(one.path);
        }
        return out.join(QStringLiteral(", "));
    };
    QStringList lines;
    if (const QString games = paths(LeftOut::Why::Game); !games.isEmpty())
        lines.append(tr("Not included: a game's own files, in %1.").arg(games));
    if (const QString links = paths(LeftOut::Why::LinkedOut); !links.isEmpty())
        lines.append(tr("Not included: what is behind links that lead outside the prefix (%1).").arg(links));
    if (!paths(LeftOut::Why::OldDriveC).isEmpty())
        lines.append(tr("Not included: the drive_c beside pfx, which Proton doesn't use."));
    return lines.join(u'\n');
}

QString notCoveredText(Skipped skipped)
{
    if (skipped == Skipped::NotRun)
        return tr("Its Wine prefix isn't covered until Proton has run it.");
    if (skipped == Skipped::Unlisted)
        return tr("Its Wine prefix isn't covered: its Proton doesn't list its own files.");
    if (skipped == Skipped::Unfilled)
        return tr("Its Wine prefix isn't covered until the game has been launched once.");
    if (skipped == Skipped::OwnVariable)
        return tr("Its Wine prefix isn't covered: Lattis can't tell which folder its launch options' "
                  "STEAM_COMPAT_DATA_PATH leads to.");
    return {};
}

GameSaves locate(const Game &game, const QString &folder, const QStringList &installDirs)
{
    GameSaves saves;
    saves.gameId = game.id;
    saves.shortcut = game.shortcut;
    saves.installDirs = installDirs;
    if (folder.isEmpty() || !QFileInfo(folder).isDir()) {
        saves.skipped = game.installed && !game.uninstalled ? Skipped::NeverLaunched : Skipped::Uninstalled;
        if (folder.isEmpty() && saves.skipped == Skipped::NeverLaunched) {
            const GamePrefix::Owner owner = GamePrefix::owner(game);
            if (owner.ownVariable && owner.chosen.isEmpty())
                saves.skipped = Skipped::OwnVariable;
        }
        return saves;
    }
    saves.prefix = folder;
    if (QFileInfo::exists(folder + QStringLiteral("/tracked_files")))
        return saves;
    if (!QFileInfo(GamePrefix::driveC(folder)).isDir())
        saves.skipped = game.installed && !game.uninstalled ? Skipped::Unfilled : Skipped::Uninstalled;
    else
        saves.skipped = GamePrefix::layout(folder) == GamePrefix::Layout::Wine ? Skipped::NotRun : Skipped::Unlisted;
    return saves;
}

void addFiles(GameSaves &saves)
{
    saves.files.clear();
    saves.leftOut.clear();
    saves.bytes = 0;
    if (saves.skipped != Skipped::No)
        return;
    const std::optional<Prefix> prefix = Prefix::read(saves.prefix, saves.installDirs);
    if (!prefix) {
        saves.skipped = Skipped::Unlisted;
        return;
    }
    walk(*prefix, {}, [&](const QString &relative, const QFileInfo &info, Entry kind) {
        if (kind == Entry::Proton)
            noteLeftOut(*prefix, relative, info, saves.leftOut);
        if (kind != Entry::Save)
            return false;
        if (info.isSymLink() || !info.isDir()) {
            const qint64 size = info.isSymLink() ? 0 : info.size();
            saves.files.append({relative, size});
            saves.bytes += size;
        }
        return true;
    });
    noteOldDrive(*prefix, saves.leftOut);
    std::sort(saves.files.begin(), saves.files.end(),
              [](const SaveFile &a, const SaveFile &b) { return a.path < b.path; });
}

QList<GameSaves> find(const QList<Game> &games, const GamePrefix::Lookup &prefixOf)
{
    QList<GameSaves> out;
    const QStringList dirs = installDirs(games);
    for (const Game &game : games) {
        if (game.platform != kProtonPlatform)
            continue;
        GameSaves saves = locate(game, prefixOf(game), dirs);
        addFiles(saves);
        out.append(saves);
    }
    return out;
}
}
