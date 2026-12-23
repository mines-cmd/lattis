#include "restore.h"
#include "runlogged.h"
#include "tomlsection.h"
#include "backup.h"
#include "credentials.h"
#include "gameid.h"
#include "libraryversion.h"
#include "paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <QtConcurrent/QtConcurrentRun>

#include <toml++/toml.hpp>

#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <memory>

namespace Restore {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("Restore", text);
}

const QString kManifest = QStringLiteral("manifest.toml");

QString string(const toml::table &table, const char *key)
{
    const auto *value = table.get_as<std::string>(key);
    return value ? QString::fromStdString(value->get()) : QString();
}

qint64 integer(const toml::table &table, const char *key, qint64 fallback)
{
    const auto *value = table.get_as<int64_t>(key);
    return value ? value->get() : fallback;
}

bool boolean(const toml::table &table, const char *key)
{
    const auto *value = table.get_as<bool>(key);
    return value && value->get();
}

QStringList strings(const toml::table &table, const char *key)
{
    QStringList out;
    if (const toml::array *array = table.get_as<toml::array>(key)) {
        for (const toml::node &item : *array) {
            if (const auto *s = item.as_string())
                out.append(QString::fromStdString(s->get()));
        }
    }
    return out;
}

QDateTime dateTime(const toml::table &table, const char *key)
{
    const auto *value = table.get_as<toml::date_time>(key);
    if (!value)
        return {};
    const toml::date_time &dt = value->get();
    const QDate date(dt.date.year, dt.date.month, dt.date.day);
    const QTime time(dt.time.hour, dt.time.minute, dt.time.second);
    return dt.offset ? QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(dt.offset->minutes * 60))
                     : QDateTime(date, time);
}

// The [[path]] array of a game-saves manifest, or [[saved.path]] of a saved game in a saves one.
QList<Manifest::SavePath> savePathsOf(const toml::table &table)
{
    QList<Manifest::SavePath> out;
    if (const toml::array *paths = table.get_as<toml::array>("path")) {
        for (const toml::node &node : *paths) {
            const toml::table *t = node.as_table();
            if (!t || string(*t, "from").isEmpty())
                continue;
            out.append({int(integer(*t, "n", -1)), string(*t, "from"), string(*t, "type") != QLatin1String("file"),
                        boolean(*t, "prefix"), string(*t, "in_prefix")});
        }
    }
    return out;
}

// A key or a file name from a manifest, which becomes a path in the backup folder: one component, nothing hidden.
bool plainName(const QString &name)
{
    return !name.isEmpty() && !name.startsWith(u'.') && !name.contains(u'/') && !name.contains(QChar(0));
}

bool present(const QString &path)
{
    struct stat st;
    return ::lstat(QFile::encodeName(path).constData(), &st) == 0;
}

QString linkOnTheWay(const QString &root, const QString &relative)
{
    QString path = root;
    const QStringList parts = relative.split(u'/', Qt::SkipEmptyParts);
    for (qsizetype i = 0; i + 1 < parts.size(); ++i) {
        path += u'/' + parts[i];
        if (QFileInfo(path).isSymLink())
            return path;
    }
    return {};
}

// A link to a folder is followed: the saves go where it leads.
QString followed(const QString &path)
{
    const QFileInfo info(path);
    return info.isSymLink() && info.isDir() ? info.canonicalFilePath() : path;
}

QString errnoText()
{
    return QString::fromLocal8Bit(std::strerror(errno));
}

bool rename(const QString &from, const QString &to, QString *error)
{
    const QByteArray a = QFile::encodeName(from);
    const QByteArray b = QFile::encodeName(to);
    int result = ::renameat2(AT_FDCWD, a.constData(), AT_FDCWD, b.constData(), RENAME_NOREPLACE);
    if (result != 0 && (errno == EINVAL || errno == ENOSYS)) {
        // A filesystem without RENAME_NOREPLACE.
        if (present(to)) {
            errno = EEXIST;
        } else {
            result = ::rename(a.constData(), b.constData());
        }
    }
    if (result != 0) {
        *error = tr("Can't move %1 to %2: %3").arg(from, to, errnoText());
        return false;
    }
    return true;
}

bool makePath(const QString &folder, QStringList &created)
{
    QStringList missing;
    for (QString path = QDir::cleanPath(folder); !present(path); path = QFileInfo(path).path()) {
        missing.prepend(path);
        if (path == QFileInfo(path).path())
            break;
    }
    for (const QString &path : std::as_const(missing)) {
        if (!QDir().mkdir(path))
            return false;
        created.append(path);
    }
    return true;
}

bool copyMissing(const QString &from, const QString &to, const std::atomic_bool *cancel, QString *error)
{
    if (cancel && cancel->load()) {
        *error = tr("Cancelled");
        return false;
    }
    const QFileInfo info(from);
    if (info.isSymLink()) {
        if (present(to))
            return true;
        QByteArray target(4096, Qt::Uninitialized);
        const ssize_t length = ::readlink(QFile::encodeName(from).constData(), target.data(), target.size());
        if (length < 0 || length >= target.size()
            || ::symlink(target.left(length).constData(), QFile::encodeName(to).constData()) != 0) {
            *error = tr("Can't copy %1: %2").arg(from, errnoText());
            return false;
        }
        return true;
    }
    if (info.isDir()) {
        if (!present(to) && !QDir().mkdir(to)) {
            *error = tr("Can't create %1").arg(to);
            return false;
        }
        const QStringList names =
            QDir(from).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);
        for (const QString &name : names) {
            if (!copyMissing(from + u'/' + name, to + u'/' + name, cancel, error))
                return false;
        }
        return true;
    }
    if (present(to) || !info.isFile())
        return true;
    if (!QFile::copy(from, to)) {
        *error = tr("Can't copy %1 to %2").arg(from, to);
        return false;
    }
    return true;
}

// Where a path a backup found `inside` a prefix folder (starting with /) is in the one at `prefix`:
// the two may differ in layout (pfx/drive_c or drive_c) and in the user folder's name.
QString movedInto(const QString &prefix, const QString &inside, const QString &systemUser, bool *remapped)
{
    static const QRegularExpression inWine(
        QStringLiteral("^(?:/pfx(?=/|$)|(?=/drive_c(?:/|$))|(?=/[^/]+\\.reg$))(.*)$"));
    const QRegularExpressionMatch match = inWine.match(inside);
    if (!match.hasMatch())
        return prefix + inside;
    QString rest = match.captured(1);
    static const QRegularExpression user(QStringLiteral("^/drive_c/users/([^/]+)"));
    if (const QRegularExpressionMatch found = user.match(rest); found.hasMatch()) {
        const QString name = found.captured(1);
        const QString to = GamePrefix::userFor(GamePrefix::driveC(prefix), name, systemUser);
        if (to != name) {
            *remapped = true;
            rest.replace(found.capturedStart(1), name.size(), to);
        }
    }
    return GamePrefix::winePrefix(prefix) + rest;
}

QString libraryRelative(const QString &dataDir, const QString &path)
{
    return QDir(dataDir).relativeFilePath(path);
}
}

Opened parseManifest(const QByteArray &text, const QString &display)
{
    Opened out;
    const QString notABackup = tr("%1 isn't a Lattis backup.").arg(display);
    toml::table root;
    try {
        root = toml::parse(std::string_view(text.constData(), size_t(text.size())));
    } catch (const toml::parse_error &e) {
        qCInfo(lcBackup).noquote() << display << "manifest.toml:" << e.source().begin.line << toQString(e.description());
        out.error = notABackup;
        return out;
    }

    Manifest m;
    m.kind = string(root, "kind");
    m.format = int(integer(root, "format", 0));
    if ((m.kind != Backup::kLibrary && m.kind != Backup::kSaves && m.kind != Backup::kGameSaves
         && m.kind != Backup::kSaveBackups)
        || m.format < 1) {
        out.error = notABackup;
        return out;
    }
    m.appVersion = string(root, "app_version");
    if (m.format > BackupPlan::kFormat) {
        out.error = tr("%1 was made by a newer version of Lattis (%2). Update the app to import it.")
                        .arg(display, m.appVersion);
        return out;
    }
    m.libraryId = string(root, "library_id");
    m.created = dateTime(root, "created");

    if (m.kind == Backup::kLibrary) {
        m.libraryVersion = int(integer(root, "library_version", 1));
        m.games = int(integer(root, "games", -1));
        m.bytes = integer(root, "bytes", -1);
        m.credentials = boolean(root, "credentials");
        if (m.libraryVersion > LibraryVersion::kCurrent)
            out.warning = tr("Its library is from a newer version of Lattis (%1): it opens read-only until "
                             "you update the app.")
                              .arg(m.appVersion);
    } else if (m.kind == Backup::kSaveBackups) {
        m.bytes = integer(root, "bytes", -1);
        if (const toml::array *keys = root.get_as<toml::array>("key")) {
            for (const toml::node &node : *keys) {
                const toml::table *t = node.as_table();
                if (!t || !plainName(string(*t, "id")))
                    continue;
                Manifest::SavedKey key{string(*t, "id"), string(*t, "title"), int(integer(*t, "backups", 0)),
                                       integer(*t, "bytes", -1), {}};
                for (const QString &file : strings(*t, "files")) {
                    if (plainName(file) && (file.endsWith(QLatin1String(".tar.zst"))
                                            || file.endsWith(QLatin1String(".tar.zst.name"))))
                        key.files.append(file);
                }
                m.savedKeys.append(key);
            }
        }
    } else if (m.kind == Backup::kGameSaves) {
        m.gameId = string(root, "game");
        m.gameTitle = string(root, "title");
        m.matched = string(root, "matched");
        m.bytes = integer(root, "bytes", -1);
        m.savePaths = savePathsOf(root);
        if (m.gameId.isEmpty() || m.savePaths.isEmpty()) {
            out.error = notABackup;
            return out;
        }
    } else {
        m.keys = boolean(root, "keys");
        m.proton = boolean(root, "proton");
        if (const toml::array *emulators = root.get_as<toml::array>("emulator")) {
            for (const toml::node &node : *emulators) {
                const toml::table *t = node.as_table();
                if (!t || string(*t, "id").isEmpty())
                    continue;
                m.emulators.append({string(*t, "id"), string(*t, "name"), string(*t, "install"),
                                    strings(*t, "saves"), strings(*t, "keys"), strings(*t, "beside_roms"),
                                    integer(*t, "bytes", -1)});
            }
        }
        if (const toml::array *games = root.get_as<toml::array>("game")) {
            for (const toml::node &node : *games) {
                const toml::table *t = node.as_table();
                if (!t || string(*t, "id").isEmpty())
                    continue;
                m.protonGames.append({string(*t, "id"), string(*t, "title"), quint32(integer(*t, "shortcut", 0)),
                                      string(*t, "proton"), integer(*t, "bytes", -1)});
            }
        }
        if (const toml::array *saved = root.get_as<toml::array>("saved")) {
            for (const toml::node &node : *saved) {
                const toml::table *t = node.as_table();
                if (!t || string(*t, "id").isEmpty())
                    continue;
                const QList<Manifest::SavePath> paths = savePathsOf(*t);
                if (paths.isEmpty())
                    continue;
                m.savedGames.append({string(*t, "id"), string(*t, "title"), string(*t, "matched"),
                                     integer(*t, "bytes", -1), paths});
            }
        }
    }
    out.manifest = m;
    return out;
}

Opened open(const QString &archive)
{
    QString error;
    const std::optional<QByteArray> text = Archive::readFirst(archive, kManifest, &error);
    if (!text) {
        Opened out;
        out.error = error;
        return out;
    }
    return parseManifest(*text, QFileInfo(archive).fileName());
}

bool Part::restorable() const
{
    return problem.isEmpty()
           && std::any_of(targets.cbegin(), targets.cend(), [](const Target &t) { return t.problem.isEmpty(); });
}

QString checkSavePath(const QString &from, const QString &home, const QStringList &roots, QString *absolute)
{
    QString path = from;
    if (!home.isEmpty() && path == QLatin1String("~"))
        path = home;
    else if (!home.isEmpty() && path.startsWith(QLatin1String("~/")))
        path = home + path.mid(1);
    if (path.isEmpty() || !QDir::isAbsolutePath(path))
        return tr("%1 isn't a full path").arg(from);
    if (path.split(u'/').contains(QLatin1String("..")))
        return tr("%1 goes up with \"..\"").arg(from);
    path = QDir::cleanPath(path);
    *absolute = path;

    // The home only holds what's inside it; a root is the place itself or inside it.
    const auto within = [](const QString &p, const QString &root, bool itself) {
        return (itself && p == root) || p.startsWith(root + u'/');
    };
    const auto allowed = [&](const QString &p, bool canonical) {
        const auto resolve = [&](const QString &root) {
            return canonical ? QFileInfo(root).canonicalFilePath() : QDir::cleanPath(root);
        };
        if (!home.isEmpty() && within(p, resolve(home), canonical))
            return true;
        return std::any_of(roots.cbegin(), roots.cend(), [&](const QString &root) {
            const QString resolved = resolve(root);
            return !resolved.isEmpty() && within(p, resolved, true);
        });
    };
    if (!allowed(path, false))
        return tr("%1 isn't inside your home folder").arg(from);

    // A link on the way may lead out of it.
    // The place itself is moved aside, not followed, so a link there doesn't count.
    QString ancestor = path;
    if (QFileInfo(ancestor).isSymLink())
        ancestor = QFileInfo(ancestor).path();
    while (ancestor != QLatin1String("/") && !QFileInfo::exists(ancestor))
        ancestor = QFileInfo(ancestor).path();
    const QString real = QFileInfo(ancestor).canonicalFilePath();
    if (real.isEmpty() || !allowed(real, true))
        return tr("%1 leads out of your home folder through a link").arg(from);
    return {};
}

qint64 Plan::bytes() const
{
    // An emulator's bytes are for all its parts; each counts once.
    qint64 total = 0;
    QSet<QString> counted;
    for (const Part &part : parts) {
        if (!part.checked || part.bytes < 0 || counted.contains(part.id))
            continue;
        counted.insert(part.id);
        total += part.bytes;
    }
    return total;
}

Plan plan(const QString &archive, const Manifest &manifest, const BackupPlan::Sources &now)
{
    Plan p;
    p.archive = archive;
    p.manifest = manifest;
    p.sameLibrary = !manifest.libraryId.isEmpty() && manifest.libraryId == now.library.id;
    p.dataDir = QDir::cleanPath(QFileInfo(now.dataDir).absoluteFilePath());
    p.games = int(now.games.size());
    p.user = now.savesEnv.user;
    const QStringList installDirs = ProtonSaves::installDirs(now.games);
    const auto tilde = [&](const QString &path) { return Paths::tilde(path, now.home); };
    const auto findGame = [&](const QString &id) -> const Game * {
        const auto it = std::find_if(now.games.cbegin(), now.games.cend(), [&](const Game &g) { return g.id == id; });
        return it == now.games.cend() ? nullptr : &*it;
    };
    const QString notInLibrary = tr("Not in your library; restore the library first");

    if (manifest.kind == Backup::kLibrary) {
        Part part;
        part.kind = Part::Kind::Library;
        part.name = tr("Library");
        part.bytes = manifest.bytes;
        part.targets.append({QStringLiteral("data"), tilde(p.dataDir), {}, p.dataDir, present(p.dataDir), {}});
        p.parts.append(part);

        const BackupPlan::LibraryPlan current = BackupPlan::planLibrary(now, {});
        for (const BackupPlan::Place &rom : current.roms) {
            if (rom.exists)
                p.carriedOver.append(libraryRelative(p.dataDir, rom.path));
        }
        if (!manifest.credentials && current.credentialsFile.exists)
            p.carriedOver.append(libraryRelative(p.dataDir, current.credentialsFile.path));
    }

    // One game's saves: a game-saves archive holds files/<n>, a saves one games/<id>/files/<n>.
    const auto gameSaves = [&](const QString &id, const QString &title, qint64 bytes,
                               const QList<Manifest::SavePath> &saves, const QString &sourceFolder) {
        const Game *game = findGame(id);
        Part part;
        part.kind = Part::Kind::GameSaves;
        part.id = id;
        part.name = game ? game->title : title.isEmpty() ? id : title;
        part.bytes = bytes;
        // The prefix the game has now, wherever the backed up one was.
        const QString prefix = game ? now.prefixOf(*game) : QString();
        const QStringList roots = prefix.isEmpty() ? QStringList() : QStringList{prefix};
        const auto expand = [&](const QString &path) {
            return path.startsWith(QLatin1String("~/")) ? now.home + path.mid(1) : path;
        };
        // Older backups don't record the prefix: theirs were all in Steam's compatdata.
        static const QRegularExpression inCompatdata(QStringLiteral("^.*/compatdata/\\d+(/pfx(?:/.*)?)$"));
        QList<qsizetype> moved; // targets whose user folder changed
        for (const Manifest::SavePath &saved : saves) {
            bool remapped = false;
            Target t;
            t.source = QStringLiteral("%1/%2").arg(sourceFolder).arg(saved.n);
            t.gameId = id;
            t.label = saved.from;
            t.wholePrefix = saved.prefix;
            if (saved.prefix)
                t.installDirs = installDirs;
            QString from = saved.from;
            const QString expanded = expand(from);
            const QString recorded = expand(saved.inPrefix);
            if (saved.prefix) {
                if (!recorded.isEmpty() && expanded == recorded && !prefix.isEmpty())
                    from = prefix;
            } else {
                QString inside; // from the prefix folder, starting with /
                if (!recorded.isEmpty() && expanded.startsWith(recorded + u'/'))
                    inside = expanded.mid(recorded.size());
                else
                    inside = inCompatdata.match(expanded).captured(1);
                if (!inside.isEmpty()) {
                    if (!game) {
                        t.problem = notInLibrary;
                    } else if (prefix.isEmpty()) {
                        t.problem = tr("%1 isn't a Steam or Proton game in your library now").arg(part.name);
                    } else {
                        from = movedInto(prefix, inside, now.savesEnv.user, &remapped);
                        if (!QFileInfo(GamePrefix::driveC(prefix)).isDir())
                            t.problem = tr("Launch %1 once first; its saves stay in the backup").arg(part.name);
                    }
                }
            }
            if (t.problem.isEmpty()) {
                QString absolute;
                t.problem = checkSavePath(from, now.home, roots, &absolute);
                if (t.problem.isEmpty()) {
                    t.path = absolute;
                    t.label = tilde(absolute);
                    t.exists = present(absolute);
                    if (saved.prefix && !ProtonSaves::Prefix::read(absolute))
                        t.problem = tr("Launch %1 once first; its saves stay in the backup").arg(part.name);
                }
            }
            if (remapped)
                moved.append(part.targets.size());
            part.targets.append(t);
        }
        // Two user folders of a backup can map to one here; the one that moved stays behind.
        for (const qsizetype i : std::as_const(moved)) {
            Target &t = part.targets[i];
            const bool clash = t.problem.isEmpty()
                && std::any_of(part.targets.cbegin(), part.targets.cend(), [&](const Target &other) {
                       return &other != &t && other.problem.isEmpty()
                              && (other.path == t.path || other.path.startsWith(t.path + u'/')
                                  || t.path.startsWith(other.path + u'/'));
                   });
            if (clash)
                t.problem = tr("Another of its saves goes to %1; this one stays in the backup").arg(t.label);
        }
        p.parts.append(part);
    };

    if (manifest.kind == Backup::kSaveBackups) {
        p.saveBackupsFolder = now.saveBackupsFolder;
        int backups = 0;
        int missing = 0;
        Part part;
        part.kind = Part::Kind::SaveBackups;
        part.id = QStringLiteral("save-backups");
        part.bytes = manifest.bytes;
        for (const Manifest::SavedKey &key : manifest.savedKeys) {
            for (const QString &file : key.files) {
                if (!file.endsWith(QLatin1String(".tar.zst")))
                    continue;
                ++backups;
                Target t;
                t.source = key.id + u'/' + file;
                t.label = t.source;
                t.gameId = key.id;
                if (!now.saveBackupsFolder.isEmpty()) {
                    t.path = QDir(now.saveBackupsFolder).filePath(t.source);
                    t.exists = present(t.path);
                    missing += t.exists ? 0 : 1;
                }
                part.targets.append(t);
            }
        }
        part.name = QCoreApplication::translate("Restore", "Save backups: %n backup(s) of %1 games", nullptr, backups)
                        .arg(manifest.savedKeys.size());
        if (now.saveBackupsFolder.isEmpty())
            part.problem = tr("There is no folder for save backups here yet.");
        else if (missing == 0 && backups > 0)
            part.problem = tr("All of them are in your backup folder already.");
        else if (backups == 0)
            part.problem = tr("This file holds no backups.");
        p.parts.append(part);
    }

    if (manifest.kind == Backup::kGameSaves)
        gameSaves(manifest.gameId, manifest.gameTitle, manifest.bytes, manifest.savePaths, QStringLiteral("files"));

    for (const Manifest::SavedGame &g : manifest.savedGames)
        gameSaves(g.id, g.title, g.bytes, g.paths, QStringLiteral("games/%1/files").arg(g.id));

    for (const Manifest::Emulator &e : manifest.emulators) {
        const EmulatorDef *def = Emulators::find(now.emulators, e.id);
        const EmulatorInstall install = now.installs.value(e.id);
        const QString name = e.name.isEmpty() ? e.id : e.name;

        const auto places = [&](Part::Kind kind, const QStringList &was) {
            const bool saves = kind == Part::Kind::Saves;
            Part part;
            part.kind = kind;
            part.id = e.id;
            part.name = name;
            part.backedUp = e.install;
            part.bytes = e.bytes;
            QStringList current;
            if (!def) {
                part.problem = tr("%1 isn't set up in the launcher now").arg(name);
            } else if (!install.found()) {
                part.problem = saves ? tr("Install %1 first; its saves stay in the backup").arg(name)
                                     : tr("Install %1 first; its keys stay in the backup").arg(name);
            } else {
                part.install = install.installType();
                current = Emulators::installPaths(saves ? def->saves : def->keys, install, now.home);
                if (current.isEmpty())
                    part.problem = saves ? tr("%1 doesn't say where it keeps its saves").arg(name)
                                         : tr("%1 doesn't say where it keeps its keys").arg(name);
            }
            for (qsizetype i = 0; i < was.size(); ++i) {
                Target t;
                t.source = Backup::placeName(e.id, saves ? QStringLiteral("saves") : QStringLiteral("keys"), int(i + 1));
                t.label = was.at(i);
                if (part.problem.isEmpty() && i < current.size()) {
                    t.label = tilde(current.at(i));
                    t.path = followed(current.at(i));
                    t.exists = present(t.path);
                } else if (part.problem.isEmpty()) {
                    t.problem = saves ? tr("%1 lists fewer save folders now").arg(name)
                                      : tr("%1 lists fewer key folders now").arg(name);
                }
                part.targets.append(t);
            }
            p.parts.append(part);
        };
        if (!e.saves.isEmpty())
            places(Part::Kind::Saves, e.saves);
        if (manifest.keys && !e.keys.isEmpty())
            places(Part::Kind::Keys, e.keys);

        if (!e.besideRoms.isEmpty()) {
            Part part;
            part.kind = Part::Kind::BesideRoms;
            part.id = e.id;
            part.name = name;
            part.bytes = e.bytes;
            for (const QString &gameId : e.besideRoms) {
                Target t;
                t.source = QStringLiteral("emulators/%1/beside-roms/%2").arg(e.id, gameId);
                t.gameId = gameId;
                t.label = gameId;
                if (const Game *game = findGame(gameId)) {
                    t.label = game->title;
                    if (game->rom && !game->romPath.isEmpty() && QFileInfo(game->romPath).isFile())
                        t.path = game->romPath;
                    else
                        t.problem = tr("Its ROM isn't found");
                } else {
                    t.problem = notInLibrary;
                }
                part.targets.append(t);
            }
            p.parts.append(part);
        }
    }

    for (const Manifest::ProtonGame &g : manifest.protonGames) {
        Part part;
        part.kind = Part::Kind::Proton;
        part.id = g.id;
        part.name = g.title.isEmpty() ? g.id : g.title;
        part.bytes = g.bytes;
        Target t;
        t.source = QStringLiteral("proton/") + g.id;
        t.gameId = g.id;
        t.label = part.name;
        const Game *game = findGame(g.id);
        if (!game) {
            part.problem = notInLibrary;
        } else if (game->platform != kProtonPlatform) {
            part.problem = tr("Not a Proton game in your library now");
        } else {
            part.name = t.label = game->title;
            const ProtonSaves::GameSaves located = ProtonSaves::locate(*game, now.prefixOf(*game));
            t.installDirs = installDirs;
            if (located.skipped == ProtonSaves::Skipped::NotRun) {
                part.problem = tr("Proton hasn't run its Wine prefix; launch %1 once first").arg(game->title);
            } else if (located.skipped == ProtonSaves::Skipped::Unlisted) {
                part.problem = tr("Its Proton doesn't list its own files");
            } else if (located.skipped == ProtonSaves::Skipped::OwnVariable) {
                part.problem = tr("Lattis can't tell which folder its launch options' STEAM_COMPAT_DATA_PATH leads to");
            } else if (located.skipped != ProtonSaves::Skipped::No) {
                part.problem = tr("Launch %1 once first; its saves stay in the backup").arg(game->title);
            } else {
                t.path = located.prefix;
                t.exists = true;
            }
        }
        part.targets.append(t);
        p.parts.append(part);
    }

    for (Part &part : p.parts)
        part.checked = part.restorable();
    return p;
}

namespace {
struct Step
{
    Part::Kind kind;
    Target target;
    QString staging;
    QString aside;
    Archive::Seen seen = Archive::Seen::Nothing;
};

QString importName(const QString &stamp)
{
    return QStringLiteral(".import-") + stamp;
}

QString asideName(const QString &stamp)
{
    return QStringLiteral(".before-import-") + stamp;
}

void place(Step &step, const QString &stamp)
{
    const QString &path = step.target.path;
    switch (step.kind) {
    case Part::Kind::BesideRoms: {
        const QFileInfo rom(path);
        step.staging = rom.absolutePath() + u'/' + rom.completeBaseName() + importName(stamp);
        step.aside.clear();
        break;
    }
    default:
        step.staging = path + importName(stamp);
        step.aside = path + asideName(stamp);
        break;
    }
}

struct Undo
{
    QList<std::pair<QString, QString>> moves;
    QStringList staging;
    QStringList created;

    bool move(const QString &from, const QString &to, QString *error)
    {
        if (!rename(from, to, error))
            return false;
        moves.append({from, to});
        return true;
    }

    void run()
    {
        for (auto it = moves.crbegin(); it != moves.crend(); ++it) {
            QString error;
            if (!rename(it->second, it->first, &error))
                qCWarning(lcBackup).noquote() << "Couldn't undo the import:" << error;
        }
        moves.clear();
        for (const QString &folder : std::as_const(staging)) {
            if (present(folder))
                Archive::removeTree(folder);
        }
        for (auto it = created.crbegin(); it != created.crend(); ++it)
            QDir().rmdir(*it);
    }
};
}

namespace {
// Adds the archives the folder doesn't have: nothing in it is replaced or removed.
Result applySaveBackups(const Plan &plan, const QDate &date, const Archive::Control &control)
{
    Result result;
    const QString folder = plan.saveBackupsFolder;
    QHash<QString, QSet<QString>> wanted; // key -> files to take, the archives and their names
    QHash<QString, QStringList> archives; // key -> its missing archives
    for (const Part &part : plan.parts) {
        if (!part.checked || !part.restorable())
            continue;
        for (const Target &target : part.targets) {
            if (!target.problem.isEmpty())
                continue;
            if (present(target.path)) {
                ++result.skipped;
                continue;
            }
            const QString key = target.source.section(u'/', 0, 0);
            const QString file = target.source.section(u'/', 1);
            wanted[key].insert(file);
            wanted[key].insert(file + QStringLiteral(".name"));
            archives[key].append(file);
        }
    }
    if (archives.isEmpty())
        return result;

    QStringList allowed = {kManifest};
    for (const Manifest::SavedKey &key : plan.manifest.savedKeys)
        allowed.append(key.id);

    QString stamp;
    for (int n = 1; stamp.isEmpty(); ++n) {
        const QString candidate =
            n == 1 ? date.toString(Qt::ISODate) : QStringLiteral("%1-%2").arg(date.toString(Qt::ISODate)).arg(n);
        if (!present(folder + u'/' + importName(candidate)))
            stamp = candidate;
    }
    // Hidden, so a listing of the folder doesn't take it for a key.
    const QString staging = folder + u'/' + importName(stamp);

    QStringList moved;
    QStringList created;
    const auto fail = [&](const QString &error) {
        for (const QString &path : std::as_const(moved))
            QFile::remove(path);
        for (auto it = created.crbegin(); it != created.crend(); ++it)
            QDir().rmdir(*it);
        Archive::removeTree(staging);
        result.error = error;
        result.restored = 0;
        qCInfo(lcBackup).noquote() << "Import from" << plan.archive << "failed:" << error;
        return result;
    };

    QList<Archive::Destination> destinations;
    for (auto it = archives.cbegin(); it != archives.cend(); ++it) {
        const QSet<QString> files = wanted.value(it.key());
        destinations.append({it.key(), staging + u'/' + it.key(), false,
                             [files](const QString &relative) { return files.contains(relative); }});
    }
    QString error;
    if (!makePath(staging, created))
        return fail(tr("Can't create %1").arg(staging));
    if (!Archive::extract(plan.archive, destinations, allowed, &error, control))
        return fail(error);
    if (control.cancel && control.cancel->load())
        return fail(tr("Cancelled"));

    for (auto it = archives.cbegin(); it != archives.cend(); ++it) {
        const QString into = folder + u'/' + it.key();
        if (!present(into)) {
            if (!QDir().mkdir(into))
                return fail(tr("Can't create %1").arg(into));
            created.append(into);
        }
        for (const QString &file : it.value()) {
            const QString from = staging + u'/' + it.key() + u'/' + file;
            if (!present(from))
                continue;
            for (const QString &name : {file, file + QStringLiteral(".name")}) {
                const QString source = staging + u'/' + it.key() + u'/' + name;
                const QString to = into + u'/' + name;
                if (!present(source) || present(to))
                    continue;
                if (!rename(source, to, &error))
                    return fail(error);
                moved.append(to);
            }
            ++result.restored;
        }
    }
    Archive::removeTree(staging);
    qCInfo(lcBackup).noquote() << "Imported" << result.restored << "save backups from" << plan.archive;
    return result;
}
}

Result apply(const Plan &plan, const QDate &date, const Archive::Control &control)
{
    if (plan.manifest.kind == Backup::kSaveBackups)
        return applySaveBackups(plan, date, control);
    Result result;
    QList<Step> steps;
    for (const Part &part : plan.parts) {
        if (!part.checked || !part.restorable())
            continue;
        for (const Target &target : part.targets) {
            if (target.problem.isEmpty())
                steps.append({part.kind, target, {}, {}, Archive::Seen::Nothing});
        }
    }
    if (steps.isEmpty())
        return result;

    QString stamp;
    for (int n = 1; stamp.isEmpty(); ++n) {
        const QString candidate =
            n == 1 ? date.toString(Qt::ISODate) : QStringLiteral("%1-%2").arg(date.toString(Qt::ISODate)).arg(n);
        bool free = true;
        for (Step &step : steps) {
            place(step, candidate);
            free = free && !present(step.staging) && (step.aside.isEmpty() || !present(step.aside));
        }
        if (free)
            stamp = candidate;
    }

    Undo undo;
    const auto fail = [&](const QString &error) {
        undo.run();
        result.error = error;
        result.movedAside.clear();
        result.restored = 0;
        qCInfo(lcBackup).noquote() << "Import from" << plan.archive << "failed:" << error;
        return result;
    };

    QList<Archive::Destination> destinations;
    for (const Step &step : std::as_const(steps)) {
        if (!makePath(QFileInfo(step.staging).path(), undo.created))
            return fail(tr("Can't create %1").arg(QFileInfo(step.staging).path()));
        // The library's links are the user's, wherever they lead; saves' stay inside their part.
        destinations.append({step.target.source, step.staging, step.kind == Part::Kind::Library});
    }
    const QStringList allowed = plan.manifest.kind == Backup::kLibrary
                                    ? QStringList{kManifest, QStringLiteral("data")}
                                : plan.manifest.kind == Backup::kGameSaves
                                    ? QStringList{kManifest, QStringLiteral("files")}
                                    : QStringList{kManifest, QStringLiteral("emulators"), QStringLiteral("proton"),
                                                  QStringLiteral("games")};
    QString error;
    QHash<QString, Archive::Seen> seen;
    if (!Archive::extract(plan.archive, destinations, allowed, &error, control, &seen))
        return fail(error);
    for (const Step &step : std::as_const(steps))
        undo.staging.append(step.staging);

    for (Step &step : steps) {
        step.seen = seen.value(step.target.source);
        if (step.seen == Archive::Seen::Nothing)
            continue;
        if (step.kind == Part::Kind::Proton || step.target.wholePrefix) {
            const std::optional<ProtonSaves::Prefix> prefix =
                ProtonSaves::Prefix::read(step.target.path, step.target.installDirs);
            if (!prefix)
                return fail(tr("%1 doesn't list Proton's files now").arg(step.target.path));
            if (error = ProtonSaves::adapt(step.staging, *prefix, plan.user); !error.isEmpty())
                return fail(error);
            for (const QString &relative : ProtonSaves::carryOver(*prefix)) {
                const QString to = step.staging + u'/' + relative;
                if (!QDir().mkpath(QFileInfo(to).path()))
                    return fail(tr("Can't create %1").arg(QFileInfo(to).path()));
                if (!copyMissing(prefix->path + u'/' + relative, to, control.cancel, &error))
                    return fail(error);
            }
        } else if (step.kind == Part::Kind::Library) {
            const QString credentials = libraryRelative(plan.dataDir, CredentialsFile::path(plan.dataDir));
            if (plan.carriedOver.contains(credentials)
                && !copyMissing(plan.dataDir + u'/' + credentials, step.staging + u'/' + credentials, nullptr, &error))
                return fail(error);
        } else if ((step.kind == Part::Kind::Saves || step.kind == Part::Kind::Keys || step.kind == Part::Kind::GameSaves)
                   && step.seen == Archive::Seen::Entries
                   && QDir(step.staging).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)
                              .size() != 1) {
            return fail(tr("%1 doesn't hold a single file for %2").arg(plan.archive, step.target.label));
        }
    }
    if (control.cancel && control.cancel->load())
        return fail(tr("Cancelled"));

    QStringList movedAside;
    QStringList leftovers;
    for (const Step &step : std::as_const(steps)) {
        const QString &path = step.target.path;
        switch (step.kind) {
        case Part::Kind::Library:
            if (step.seen == Archive::Seen::Nothing)
                break;
            // The ROMs kept in the data dir go into the restored one, unless it has something
            // there (credentials.toml is there already, copied).
            for (const QString &relative : plan.carriedOver) {
                const QString from = path + u'/' + relative;
                const QString to = step.staging + u'/' + relative;
                if (!present(from) || present(to))
                    continue;
                // Never through a link the restored library has on the way (it may lead out of
                // it): those stay in the moved-aside one.
                if (const QString link = linkOnTheWay(step.staging, relative); !link.isEmpty()) {
                    qCInfo(lcBackup).noquote() << "Left" << from << "in the old library:" << link << "is a link";
                    continue;
                }
                if (!QDir().mkpath(QFileInfo(to).path()))
                    return fail(tr("Can't create %1").arg(QFileInfo(to).path()));
                if (!undo.move(from, to, &error))
                    return fail(error);
            }
            [[fallthrough]];
        case Part::Kind::Saves:
        case Part::Kind::Keys:
        case Part::Kind::GameSaves: {
            if (step.seen == Archive::Seen::Nothing) {
                leftovers.append(step.staging);
                break;
            }
            if (present(path)) {
                if (!undo.move(path, step.aside, &error))
                    return fail(error);
                movedAside.append(step.aside);
            }
            if (step.seen == Archive::Seen::Entries && step.kind != Part::Kind::Library) {
                const QString name = QDir(step.staging)
                                         .entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System)
                                         .constFirst();
                if (!undo.move(step.staging + u'/' + name, path, &error))
                    return fail(error);
                leftovers.append(step.staging);
            } else if (!undo.move(step.staging, path, &error)) {
                return fail(error);
            }
            ++result.restored;
            break;
        }
        case Part::Kind::BesideRoms: {
            const QStringList names =
                QDir(step.staging).entryList(QDir::Files | QDir::Hidden | QDir::System, QDir::Name);
            for (const QString &name : names) {
                const QString to = BesideRom::restorePath(path, name);
                if (to.isEmpty())
                    continue;
                if (present(to)) {
                    const QString aside = to + asideName(stamp);
                    if (!undo.move(to, aside, &error))
                        return fail(error);
                    movedAside.append(aside);
                }
                if (!undo.move(step.staging + u'/' + name, to, &error))
                    return fail(error);
            }
            leftovers.append(step.staging);
            if (!names.isEmpty())
                ++result.restored;
            break;
        }
        case Part::Kind::SaveBackups:
            break;
        case Part::Kind::Proton:
            if (step.seen == Archive::Seen::Nothing) {
                leftovers.append(step.staging);
                break;
            }
            if (!undo.move(path, step.aside, &error) || !undo.move(step.staging, path, &error))
                return fail(error);
            movedAside.append(step.aside);
            ++result.restored;
            break;
        }
    }

    for (const QString &folder : std::as_const(leftovers)) {
        if (present(folder))
            Archive::removeTree(folder);
    }
    for (auto it = undo.created.crbegin(); it != undo.created.crend(); ++it)
        QDir().rmdir(*it);
    result.movedAside = movedAside;
    qCInfo(lcBackup).noquote() << "Imported" << result.restored << "parts from" << plan.archive;
    return result;
}
}

RestoreJob::RestoreJob(std::function<QStringList()> runningGames, QObject *parent)
    : QObject(parent)
    , m_runningGames(std::move(runningGames))
{
    connect(&m_watcher, &QFutureWatcher<Restore::Result>::finished, this, &RestoreJob::onFinished);
}

RestoreJob::~RestoreJob()
{
    m_cancel = true;
    m_watcher.waitForFinished();
}

QString RestoreJob::start(const Restore::Plan &plan)
{
    if (running())
        return tr("An import is running already.");
    // Archives only go into a folder no game writes to.
    if (const QString why = plan.manifest.kind == Backup::kSaveBackups
                                ? QString()
                                : Backup::gamesRunning(m_runningGames ? m_runningGames() : QStringList());
        !why.isEmpty())
        return why;
    m_cancel = false;
    m_bytes = 0;
    m_total = plan.bytes();
    m_result = {};

    auto timer = std::make_shared<QElapsedTimer>();
    Archive::Control control;
    control.cancel = &m_cancel;
    control.progress = [this, timer](qint64 bytes) {
        if (timer->isValid() && timer->elapsed() < 100)
            return;
        timer->start();
        QMetaObject::invokeMethod(this, [this, bytes] {
            m_bytes = bytes;
            emit progressChanged();
        }, Qt::QueuedConnection);
    };
    const QDate date = QDate::currentDate();
    m_watcher.setFuture(runLogged([plan, date, control] { return Restore::apply(plan, date, control); }));
    emit runningChanged();
    emit progressChanged();
    return {};
}

void RestoreJob::cancel()
{
    m_cancel = true;
}

void RestoreJob::onFinished()
{
    m_result = m_watcher.result();
    if (m_result.error.isEmpty())
        m_bytes = m_total;
    emit runningChanged();
    emit progressChanged();
    emit finished(m_result.error);
}
