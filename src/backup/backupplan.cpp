#include "backupplan.h"
#include "tomlsection.h"
#include "credentials.h"
#include "gamefile.h"
#include "paths.h"
#include "savesmanifest.h"
#include "suggestion.h"
#include "tomlpatch.h"
#include "problems.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include <toml++/toml.hpp>

#include <algorithm>

namespace BackupPlan {
namespace {
const QString kSection = QStringLiteral("backup");

const QStringList kRegenerated = {QStringLiteral("library/emulators.reference.toml"),
                                  QStringLiteral("themes/colors/reference.toml"),
                                  QStringLiteral("themes/styles/reference.toml")};

Place place(const QString &path)
{
    const QFileInfo info(path);
    return {path, info.exists() || info.isSymLink(), -1};
}

bool inside(const QString &path, const QString &folder)
{
    return path.startsWith(folder + u'/');
}

// A path that is itself a link is followed (a save folder moved to another drive); one inside the folder is not.
qint64 sizeOf(const QString &path, const Archive::Skip &skip = {}, const QString &relative = {}, bool top = true)
{
    const QFileInfo info(path);
    if ((!top && info.isSymLink()) || !info.exists())
        return 0;
    if (!info.isDir())
        return info.size();
    qint64 total = 0;
    const QFileInfoList entries =
        QDir(path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
    for (const QFileInfo &entry : entries) {
        const QString name = relative.isEmpty() ? entry.fileName() : relative + u'/' + entry.fileName();
        if (skip && skip(name))
            continue;
        total += sizeOf(entry.absoluteFilePath(), skip, name, false);
    }
    return total;
}

void measure(QList<Place> &places)
{
    for (Place &p : places)
        p.bytes = p.exists ? sizeOf(p.path) : 0;
}

qint64 sum(const QList<Place> &places)
{
    qint64 total = 0;
    for (const Place &p : places)
        total += qMax<qint64>(p.bytes, 0);
    return total;
}

QString list(const QStringList &items)
{
    QStringList quoted;
    for (const QString &item : items)
        quoted.append(tomlString(item));
    return u'[' + quoted.join(QStringLiteral(", ")) + u']';
}

QString timestamp(const QDateTime &created)
{
    return created.toOffsetFromUtc(created.offsetFromUtc()).toString(Qt::ISODate);
}

QString firstLine(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readLine()).trimmed();
}
}

Parsed<Settings> parseSettings(const QByteArray &bytes, const QString &displayPath)
{
    Parsed<Settings> out;
    toml::table root;
    if (!parseToml(bytes, displayPath, &root, &out.warnings))
        return out;
    out.ok = true;

    const toml::node *section = root.get("backup");
    if (!section)
        return out;
    const auto where = [&](const toml::node &node) {
        return tomlWhere(displayPath, node);
    };
    const toml::table *table = section->as_table();
    if (!table) {
        out.warnings.append(QStringLiteral("%1: backup must be a [backup] section").arg(where(*section)));
        return out;
    }

    const QStringList known = {QStringLiteral("credentials"), QStringLiteral("keys"), QStringLiteral("proton"),
                               QStringLiteral("ignored"), QStringLiteral("auto_folder"),
                               QStringLiteral("auto_keep"), QStringLiteral("auto_max_mb"),
                               QStringLiteral("schedule_library"), QStringLiteral("schedule_saves"),
                               QStringLiteral("schedule_folder"), QStringLiteral("schedule_keep")};
    bool *const values[] = {&out.value.credentials, &out.value.keys, &out.value.proton};
    for (auto &&[k, node] : *table) {
        const QString key = toQString(k.str());
        const qsizetype index = known.indexOf(key);
        if (index < 0) {
            out.warnings.append(QStringLiteral("%1: unknown key %2%3").arg(where(node), key, suggestion(key, known)));
        } else if (key == QLatin1String("ignored")) {
            const toml::array *array = node.as_array();
            bool ok = array;
            if (array) {
                for (const toml::node &item : *array) {
                    if (const auto *text = item.as_string())
                        out.value.ignored.append(toQString(text->get()));
                    else
                        ok = false;
                }
            }
            if (!ok)
                out.warnings.append(QStringLiteral("%1: ignored must be a list of strings").arg(where(node)));
        } else if (key == QLatin1String("auto_folder")) {
            if (const auto *text = node.as_string())
                out.value.autoFolder = toQString(text->get());
            else
                out.warnings.append(QStringLiteral("%1: auto_folder must be text").arg(where(node)));
        } else if (key == QLatin1String("schedule_library") || key == QLatin1String("schedule_saves")) {
            const auto *number = node.as_integer();
            if (number && number->get() >= 0 && number->get() <= Schedule::kMaxDays)
                (key == QLatin1String("schedule_library") ? out.value.schedule.libraryDays
                                                          : out.value.schedule.savesDays) = int(number->get());
            else
                out.warnings.append(QStringLiteral("%1: %2 must be a whole number of days from 1 to %3 (0 or absent is off); it counts as off")
                                        .arg(where(node), key)
                                        .arg(Schedule::kMaxDays));
        } else if (key == QLatin1String("schedule_folder")) {
            if (const auto *text = node.as_string())
                out.value.schedule.folder = toQString(text->get());
            else
                out.warnings.append(QStringLiteral("%1: schedule_folder must be text").arg(where(node)));
        } else if (key == QLatin1String("schedule_keep")) {
            const auto *number = node.as_integer();
            if (number && number->get() >= 1 && number->get() <= 1000000)
                out.value.schedule.keep = int(number->get());
            else
                out.warnings.append(QStringLiteral("%1: schedule_keep must be a whole number of at least 1").arg(where(node)));
        } else if (key == QLatin1String("auto_keep") || key == QLatin1String("auto_max_mb")) {
            const auto *number = node.as_integer();
            if (number && number->get() >= 1 && number->get() <= 1000000)
                (key == QLatin1String("auto_keep") ? out.value.autoKeep : out.value.autoMaxMb) = int(number->get());
            else
                out.warnings.append(QStringLiteral("%1: %2 must be a whole number of at least 1").arg(where(node), key));
        } else if (const auto *b = node.as_boolean()) {
            *values[index] = b->get();
        } else {
            out.warnings.append(QStringLiteral("%1: %2 must be true or false").arg(where(node), key));
        }
    }
    return out;
}

namespace {
bool patch(const QString &settingsFile, const QString &key, const QString &text, QString *error)
{
    if (!QFile::exists(settingsFile)) {
        if (text.isEmpty())
            return true;
        if (QFile file(settingsFile); !file.open(QIODevice::WriteOnly)) {
            *error = file.errorString();
            return false;
        }
    }
    return text.isEmpty() ? TomlPatch::removeValueInFile(settingsFile, kSection, key, error)
                          : TomlPatch::setValueInFile(settingsFile, kSection, key, text, error);
}

// Sets a key of the section, or removes it for an empty `text`; how it went goes to Problems.
bool saveValue(const QString &settingsFile, const QString &key, const QString &text, QString *error)
{
    QString failure;
    const bool ok = patch(settingsFile, key, text, &failure);
    Problems::saved(QStringLiteral("backup"), settingsFile, ok ? QString() : failure);
    if (error)
        *error = failure;
    return ok;
}
}

bool saveSetting(const QString &settingsFile, const QString &key, bool value, QString *error)
{
    return saveValue(settingsFile, key, value ? QString() : QStringLiteral("false"), error);
}

bool saveAutoFolder(const QString &settingsFile, const QString &folder, QString *error)
{
    const QString trimmed = folder.trimmed();
    return saveValue(settingsFile, QStringLiteral("auto_folder"), trimmed.isEmpty() ? QString() : tomlString(trimmed), error);
}

bool saveAutoKeep(const QString &settingsFile, int keep, QString *error)
{
    return saveValue(settingsFile, QStringLiteral("auto_keep"), keep == 5 ? QString() : QString::number(keep), error);
}

bool saveScheduleDays(const QString &settingsFile, const QString &kind, int days, QString *error)
{
    return saveValue(settingsFile, QStringLiteral("schedule_") + kind, days > 0 ? QString::number(days) : QString(), error);
}

bool saveScheduleFolder(const QString &settingsFile, const QString &folder, QString *error)
{
    const QString trimmed = folder.trimmed();
    return saveValue(settingsFile, QStringLiteral("schedule_folder"), trimmed.isEmpty() ? QString() : tomlString(trimmed), error);
}

bool saveScheduleKeep(const QString &settingsFile, int keep, QString *error)
{
    return saveValue(settingsFile, QStringLiteral("schedule_keep"),
                     keep == Schedule::kDefaultKeep ? QString() : QString::number(keep), error);
}

bool saveIgnored(const QString &settingsFile, const QStringList &ignored, QString *error)
{
    return saveValue(settingsFile, QStringLiteral("ignored"), ignored.isEmpty() ? QString() : list(ignored), error);
}

QString fileName(const QString &kind, const QDate &date)
{
    return QStringLiteral("lattis-%1-%2.tar.zst").arg(kind, date.toString(Qt::ISODate));
}

QStringList LibraryPlan::excluded() const
{
    QStringList out = kRegenerated;
    const QDir dir(dataDir);
    for (const Place &rom : roms)
        out.append(dir.relativeFilePath(rom.path));
    if (!credentials)
        out.append(dir.relativeFilePath(credentialsFile.path));
    out.sort();
    out.removeDuplicates();
    return out;
}

Archive::Skip LibraryPlan::skip() const
{
    const QStringList list = excluded();
    const QSet<QString> set(list.cbegin(), list.cend());
    return [set](const QString &relative) { return set.contains(relative); };
}

qint64 LibraryPlan::bytes() const
{
    if (dataBytes < 0)
        return -1;
    return dataBytes + (credentials ? qMax<qint64>(credentialsFile.bytes, 0) : 0);
}

LibraryPlan planLibrary(const Sources &sources, const Settings &settings)
{
    LibraryPlan plan;
    plan.dataDir = QDir::cleanPath(QFileInfo(sources.dataDir).absoluteFilePath());
    plan.games = int(sources.games.size());
    plan.library = sources.library;
    plan.credentials = settings.credentials;
    plan.credentialsFile = place(CredentialsFile::path(plan.dataDir));

    QStringList folders;
    for (const Platform &platform : sources.platforms) {
        for (const QString &folder : platform.romFolders) {
            const QString path = resolveRomFolder(folder, plan.dataDir, sources.home);
            if (inside(path, plan.dataDir) && !folders.contains(path))
                folders.append(path);
        }
    }
    folders.sort();
    const auto underFolder = [&](const QString &path) {
        return std::any_of(folders.cbegin(), folders.cend(), [&](const QString &f) { return inside(path, f); });
    };
    for (const QString &folder : std::as_const(folders)) {
        if (!underFolder(folder))
            plan.roms.append(place(folder));
    }
    QStringList files;
    for (const Game &game : sources.games) {
        const QString rom = QDir::cleanPath(game.romPath);
        if (game.rom && !rom.isEmpty() && inside(rom, plan.dataDir) && !underFolder(rom) && !files.contains(rom))
            files.append(rom);
    }
    files.sort();
    for (const QString &file : std::as_const(files))
        plan.roms.append(place(file));
    return plan;
}

void measure(LibraryPlan &plan)
{
    LibraryPlan without = plan;
    without.credentials = false;
    plan.dataBytes = sizeOf(plan.dataDir, without.skip());
    plan.credentialsFile.bytes = plan.credentialsFile.exists ? sizeOf(plan.credentialsFile.path) : 0;
    measure(plan.roms);
}

qint64 EmulatorPart::bytes(bool withKeys) const
{
    if (!measured)
        return -1;
    qint64 total = takeSaves ? sum(saves) : 0;
    if (withKeys && takeKeys)
        total += sum(keys);
    if (takeSaves) {
        for (const BesideRom::GameSaves &game : besideRoms) {
            for (const BesideRom::SaveFile &file : game.files)
                total += file.size;
        }
    }
    return total;
}

bool EmulatorPart::takesAnything(bool withKeys) const
{
    const auto found = [](const QList<Place> &places) {
        return std::any_of(places.cbegin(), places.cend(), [](const Place &p) { return p.exists; });
    };
    return (takeSaves && (found(saves) || !besideRoms.isEmpty())) || (withKeys && takeKeys && found(keys));
}

qint64 GamePart::bytes() const
{
    if (!measured)
        return -1;
    return tooBig ? 0 : sum(places);
}

qint64 SavesPlan::bytes() const
{
    if (!measured)
        return -1;
    qint64 total = 0;
    for (const EmulatorPart &part : emulators)
        total += part.bytes(keys);
    if (proton) {
        for (const ProtonPart &part : protonGames)
            total += part.take && !part.superseded ? part.saves.bytes : 0;
    }
    for (const GamePart &part : savedGames)
        total += part.take ? part.bytes() : 0;
    return total;
}

SavesPlan planSaves(const Sources &sources, const Settings &settings)
{
    SavesPlan plan;
    plan.home = sources.home;
    plan.library = sources.library;
    plan.platforms = sources.platforms;
    plan.games = sources.games;
    plan.definitions = sources.emulators;
    plan.findGames = sources.saveGames;
    plan.savesEnv = sources.savesEnv;
    plan.manifestDir = sources.manifestDir;

    QSet<QString> configured;
    for (const Platform &platform : sources.platforms) {
        for (const QString &id : platform.emulators)
            configured.insert(id);
    }
    for (const Game &game : sources.games) {
        if (!game.emulator.isEmpty())
            configured.insert(game.emulator);
    }

    for (const EmulatorDef &def : sources.emulators) {
        if (!configured.contains(def.id))
            continue;
        EmulatorPart part;
        part.id = def.id;
        part.name = def.name.isEmpty() ? def.id : def.name;
        part.besideRomSaves = !def.savesBesideRom.isEmpty();
        const EmulatorInstall install = sources.installs.value(def.id);
        part.describe = install.describe(sources.home);
        if (!install.found()) {
            part.skipped = EmulatorPart::Skipped::NotInstalled;
        } else {
            part.install = install.installType();
            for (const QString &path : Emulators::installPaths(def.saves, install, sources.home))
                part.saves.append(place(path));
            for (const QString &path : Emulators::installPaths(def.keys, install, sources.home))
                part.keys.append(place(path));
            if (part.saves.isEmpty() && !part.besideRomSaves)
                part.skipped = EmulatorPart::Skipped::NoSaves;
        }
        plan.emulators.append(part);
    }

    const QStringList installDirs = ProtonSaves::installDirs(sources.games);
    for (const Game &game : sources.games) {
        if (game.platform != kProtonPlatform)
            continue;
        ProtonPart part;
        part.gameId = game.id;
        part.title = game.title;
        part.saves = ProtonSaves::locate(game, sources.prefixOf(game), installDirs);
        if (!part.saves.prefix.isEmpty())
            part.proton = firstLine(part.saves.prefix + QStringLiteral("/version"));
        plan.protonGames.append(part);
    }
    applyChoices(plan, settings);
    return plan;
}

void applyChoices(SavesPlan &plan, const Settings &settings)
{
    plan.keys = settings.keys;
    plan.proton = settings.proton;
    plan.ignored = settings.ignored;
    plan.maxBytes = qint64(settings.autoMaxMb) << 20;
    const QSet<QString> ignored(settings.ignored.cbegin(), settings.ignored.cend());
    for (EmulatorPart &part : plan.emulators) {
        part.takeSaves = !ignored.contains(QStringLiteral("saves:") + part.id);
        part.takeKeys = !ignored.contains(QStringLiteral("keys:") + part.id);
    }
    for (ProtonPart &part : plan.protonGames)
        part.take = !ignored.contains(QStringLiteral("proton:") + part.gameId);
    for (GamePart &part : plan.savedGames)
        part.take = !ignored.contains(QStringLiteral("game:") + part.gameId);
}

namespace {
// What a restore would accept back (`checkSavePath`): inside the home or a game's prefix, no "..".
bool restorable(const QString &path, const QString &home, const QStringList &prefixes)
{
    if (!QDir::isAbsolutePath(path) || path.split(u'/').contains(QLatin1String("..")))
        return false;
    const auto inside = [&](const QString &root) { return !root.isEmpty() && path.startsWith(root + u'/'); };
    return inside(home) || std::any_of(prefixes.cbegin(), prefixes.cend(), inside);
}

void findSavedGames(SavesPlan &plan)
{
    plan.savedGames.clear();
    plan.hasManifest = false;
    if (plan.findGames.isEmpty())
        return;
    // Own save paths need no manifest, so a missing one only means fewer games are found.
    SavesIndex index;
    if (std::optional<SavesIndex> loaded = SavesManifest::loadIndex(plan.manifestDir))
        index = std::move(*loaded);
    plan.hasManifest = !index.games.isEmpty();
    const SavesFinder::Matcher matcher(index);
    const QSet<QString> ignored(plan.ignored.cbegin(), plan.ignored.cend());
    for (const GameQueries &game : std::as_const(plan.findGames)) {
        const SavesFinder::Found found = SavesFinder::find(matcher, game.copies, plan.savesEnv);
        if (found.paths.isEmpty())
            continue;
        GamePart part;
        part.gameId = game.id;
        part.title = game.title;
        part.matched = found.matched;
        part.match = found.match;
        QStringList prefixes;
        for (const SavesFinder::Query &copy : game.copies)
            prefixes.append(copy.prefix);
        for (const QString &path : found.paths) {
            if (restorable(path, plan.savesEnv.home, prefixes)) {
                Place found = place(path);
                found.inPrefix = SavesFinder::prefixFolderOf(game.copies, path);
                part.places.append(found);
            } else
                qCInfo(lcBackup).noquote() << path << "is outside the home and the game's prefix; not backed up";
        }
        if (part.places.isEmpty())
            continue;
        measure(part.places);
        part.tooBig = sum(part.places) > plan.maxBytes;
        part.take = !ignored.contains(QStringLiteral("game:") + part.gameId);
        part.measured = true;
        plan.savedGames.append(part);
        for (const SavesFinder::Query &copy : game.copies) {
            for (ProtonPart &proton : plan.protonGames) {
                if (proton.gameId == copy.id)
                    proton.superseded = true;
            }
        }
    }
}

}

void measure(SavesPlan &plan)
{
    QSet<QString> taken;
    for (EmulatorPart &part : plan.emulators) {
        measure(part.saves);
        measure(part.keys);
        part.besideRoms.clear();
        if (const EmulatorDef *def = Emulators::find(plan.definitions, part.id)) {
            for (const BesideRom::GameSaves &game : BesideRom::find(*def, plan.platforms, plan.games)) {
                if (!taken.contains(game.gameId)) {
                    taken.insert(game.gameId);
                    part.besideRoms.append(game);
                }
            }
        }
        part.measured = true;
    }
    findSavedGames(plan);
    for (ProtonPart &part : plan.protonGames) {
        if (!part.superseded)
            ProtonSaves::addFiles(part.saves);
        part.measured = true;
    }
    plan.measured = true;
}

SaveBackupsPlan planSaveBackups(const SavesBackupIndex::Listing &listing, const QString &libraryId)
{
    SaveBackupsPlan plan;
    plan.folder = listing.folder;
    plan.libraryId = libraryId;
    for (const SavesBackupIndex::Key &key : listing.keys) {
        if (key.archives.isEmpty())
            continue;
        SaveKey out;
        out.key = key.key;
        out.title = key.title;
        out.stranger = key.kind == SavesBackupIndex::Key::Kind::Stranger;
        for (const SavesBackupIndex::Archive &archive : key.archives) {
            const bool named = !archive.name.isEmpty();
            qint64 bytes = archive.size;
            if (named)
                bytes += qMax<qint64>(QFileInfo(archive.path + QStringLiteral(".name")).size(), 0);
            out.archives.append({archive.path, QFileInfo(archive.path).fileName(), named, bytes});
        }
        plan.keys.append(out);
    }
    return plan;
}

namespace {
QList<SaveArchive> chosen(const SaveKey &key, const SaveBackupsOptions &options)
{
    if (!options.newestOnly)
        return key.archives;
    QList<SaveArchive> out;
    for (qsizetype i = 0; i < key.archives.size(); ++i) {
        if (i == 0 || key.archives.at(i).named)
            out.append(key.archives.at(i));
    }
    return out;
}
}

QList<SaveKey> SaveBackupsPlan::picked() const
{
    QList<SaveKey> out;
    for (const SaveKey &key : keys) {
        if (key.stranger && !options.strangers)
            continue;
        SaveKey kept = key;
        kept.archives = chosen(key, options);
        out.append(kept);
    }
    return out;
}

SaveBackupsFigures SaveBackupsPlan::figures(const SaveBackupsOptions &options) const
{
    SaveBackupsFigures out;
    for (const SaveKey &key : keys) {
        if (key.stranger && !options.strangers)
            continue;
        ++out.games;
        const QList<SaveArchive> archives = chosen(key, options);
        for (qsizetype i = 0; i < archives.size(); ++i) {
            ++out.backups;
            out.bytes += archives.at(i).bytes;
            if (options.newestOnly && archives.at(i).file != key.archives.first().file)
                ++out.named;
        }
    }
    return out;
}

QByteArray manifest(const SaveBackupsPlan &plan, const QDateTime &created, const QString &appVersion)
{
    const SaveBackupsFigures total = plan.figures(plan.options);
    QString out = QStringLiteral(
        "# A Lattis save backups export: the automatic backups of each game's saves, as they are in\n"
        "# the backup folder. Restore it with Import in the app, or by hand: tar --zstd -xf <this\n"
        "# file>, then copy each <key>/ folder into the backup folder.\n");
    out += QStringLiteral("kind = \"save-backups\"\n");
    out += QStringLiteral("format = %1\n").arg(kSaveBackupsFormat);
    out += QStringLiteral("app_version = %1\n").arg(tomlString(appVersion));
    if (!plan.libraryId.isEmpty())
        out += QStringLiteral("library_id = %1\n").arg(tomlString(plan.libraryId));
    out += QStringLiteral("created = %1\n").arg(timestamp(created));
    out += QStringLiteral("newest_only = %1\n").arg(plan.options.newestOnly ? QStringLiteral("true") : QStringLiteral("false"));
    out += QStringLiteral("backups = %1\n").arg(total.backups);
    out += QStringLiteral("bytes = %1\n").arg(total.bytes);
    for (const SaveKey &key : plan.picked()) {
        QStringList files;
        qint64 bytes = 0;
        for (const SaveArchive &archive : key.archives) {
            files.append(archive.file);
            if (archive.named)
                files.append(archive.file + QStringLiteral(".name"));
            bytes += archive.bytes;
        }
        out += QStringLiteral("\n[[key]]\nid = %1\ntitle = %2\nbackups = %3\nbytes = %4\nfiles = %5\n")
                   .arg(tomlString(key.key), tomlString(key.title))
                   .arg(key.archives.size())
                   .arg(bytes)
                   .arg(list(files));
    }
    return out.toUtf8();
}

QByteArray manifest(const LibraryPlan &plan, const QDateTime &created, const QString &appVersion)
{
    QString out = QStringLiteral(
        "# A Lattis library backup: games, art, themes and settings. Restore it with\n"
        "# Import in the app, or by hand: tar --zstd -xf <this file>, then copy data/ to\n"
        "# ~/.local/share/lattis/.\n");
    out += QStringLiteral("kind = \"library\"\n");
    out += QStringLiteral("format = %1\n").arg(kLibraryFormat);
    out += QStringLiteral("app_version = %1\n").arg(tomlString(appVersion));
    out += QStringLiteral("library_version = %1\n").arg(plan.library.version);
    if (!plan.library.id.isEmpty())
        out += QStringLiteral("library_id = %1\n").arg(tomlString(plan.library.id));
    out += QStringLiteral("created = %1\n").arg(timestamp(created));
    out += QStringLiteral("games = %1\n").arg(plan.games);
    if (plan.bytes() >= 0)
        out += QStringLiteral("bytes = %1\n").arg(plan.bytes());
    out += QStringLiteral("credentials = %1\n")
               .arg(plan.credentials && plan.credentialsFile.exists ? QStringLiteral("true") : QStringLiteral("false"));
    return out.toUtf8();
}

QByteArray manifest(const SavesPlan &plan, const QDateTime &created, const QString &appVersion)
{
    const auto boolean = [](bool b) { return b ? QStringLiteral("true") : QStringLiteral("false"); };
    const auto paths = [&](const QList<Place> &places) {
        QStringList out;
        for (const Place &p : places)
            out.append(Paths::tilde(p.path, plan.home));
        return out;
    };

    QString out = QStringLiteral(
        "# A Lattis saves backup. Restore it with Import in the app, or by hand:\n"
        "# tar --zstd -xf <this file>, then copy each emulators/<id>/saves/<n>/ to the n-th\n"
        "# folder listed below, each proton/<game>/ over that game's prefix folder (Steam's\n"
        "# compatdata/<shortcut>/, or the one chosen in its Properties), and each\n"
        "# games/<game>/files/<n>/ to the place its [[saved.path]] says it came from.\n");
    out += QStringLiteral("kind = \"saves\"\n");
    out += QStringLiteral("format = %1\n").arg(kFormat);
    out += QStringLiteral("app_version = %1\n").arg(tomlString(appVersion));
    if (!plan.library.id.isEmpty())
        out += QStringLiteral("library_id = %1   # the library it was made with\n").arg(tomlString(plan.library.id));
    out += QStringLiteral("created = %1\n").arg(timestamp(created));
    out += QStringLiteral("keys = %1\n").arg(boolean(plan.keys));
    out += QStringLiteral("proton = %1\n").arg(boolean(plan.proton));

    for (const EmulatorPart &part : plan.emulators) {
        if (!part.takesAnything(plan.keys))
            continue;
        out += QStringLiteral("\n[[emulator]]\nid = %1\nname = %2\n").arg(tomlString(part.id), tomlString(part.name));
        if (!part.install.isEmpty())
            out += QStringLiteral("install = %1\n").arg(tomlString(part.install));
        if (part.takeSaves && !part.saves.isEmpty())
            out += QStringLiteral("saves = %1   # where they came from\n").arg(list(paths(part.saves)));
        if (plan.keys && part.takeKeys && !part.keys.isEmpty())
            out += QStringLiteral("keys = %1\n").arg(list(paths(part.keys)));
        if (part.takeSaves && !part.besideRoms.isEmpty()) {
            QStringList ids;
            for (const BesideRom::GameSaves &game : part.besideRoms)
                ids.append(game.gameId);
            out += QStringLiteral("beside_roms = %1   # games whose ROMs had saves next to them\n").arg(list(ids));
        }
        if (part.measured)
            out += QStringLiteral("bytes = %1\n").arg(part.bytes(plan.keys));
    }

    if (plan.proton) {
        for (const ProtonPart &part : plan.protonGames) {
            if (!part.take || part.superseded || part.saves.skipped != ProtonSaves::Skipped::No)
                continue;
            out += QStringLiteral("\n[[game]]\nid = %1\ntitle = %2\n").arg(tomlString(part.gameId), tomlString(part.title));
            out += QStringLiteral("shortcut = %1   # its prefix's folder when it was backed up\n").arg(part.saves.shortcut);
            if (!part.proton.isEmpty())
                out += QStringLiteral("proton = %1   # the prefix's version file\n").arg(tomlString(part.proton));
            if (part.measured)
                out += QStringLiteral("bytes = %1\n").arg(part.saves.bytes);
        }
    }

    for (const GamePart &part : plan.savedGames) {
        if (!part.taken())
            continue;
        out += QStringLiteral("\n[[saved]]\nid = %1\ntitle = %2\n").arg(tomlString(part.gameId), tomlString(part.title));
        if (!part.matched.isEmpty())
            out += QStringLiteral("matched = %1   # the game in the Ludusavi manifest\n").arg(tomlString(part.matched));
        if (part.measured)
            out += QStringLiteral("bytes = %1\n").arg(part.bytes());
        for (qsizetype n = 0; n < part.places.size(); ++n) {
            const Place &p = part.places.at(n);
            if (!p.exists)
                continue;
            const QFileInfo info(p.path);
            out += QStringLiteral("\n[[saved.path]]\nn = %1\nfrom = %2\ntype = %3\n")
                       .arg(n)
                       .arg(tomlString(Paths::tilde(p.path, plan.home)),
                            tomlString(info.isDir() ? QStringLiteral("folder") : QStringLiteral("file")));
            if (!p.inPrefix.isEmpty())
                out += QStringLiteral("in_prefix = %1\n").arg(tomlString(Paths::tilde(p.inPrefix, plan.home)));
        }
    }
    return out.toUtf8();
}
}
