#include "romscan.h"
#include "gameid.h"
#include "emulators.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>
#include <functional>

namespace RomName {
namespace {
bool isHex(QChar c)
{
    return (c >= u'0' && c <= u'9') || (c >= u'a' && c <= u'f') || (c >= u'A' && c <= u'F');
}

QString withoutExtension(const QString &fileName)
{
    const qsizetype dot = fileName.lastIndexOf(u'.');
    return dot > 0 ? fileName.left(dot) : fileName;
}

// Separators left dangling once the groups are gone, as in `Hollow Knight - [v0]`.
bool isDangling(QChar c)
{
    return c == u'-' || c == u',' || c == u'+' || c.isSpace();
}

bool isHexWord(QStringView word)
{
    return word.size() == 16 && std::all_of(word.begin(), word.end(), isHex);
}

// A Switch title ID written without brackets, as scene-style names do
// (`MONSTER.HUNTER.0100770008DD8800.v262144.nsp`). Other bare hex words are left alone:
// they could be part of the name.
bool isBareTitleId(QStringView word)
{
    return isHexWord(word) && word.startsWith(u"01");
}

bool isReleaseNumber(QStringView word)
{
    return word.size() == 4 && std::all_of(word.begin(), word.end(), [](QChar c) { return c.isDigit(); })
        && word.toInt() < 4000;
}

bool isTrailingTag(const QString &word)
{
    static const QStringList kWords = {QStringLiteral("decrypted"), QStringLiteral("encrypted"),
                                       QStringLiteral("trimmed"),   QStringLiteral("usa"),
                                       QStringLiteral("eur"),       QStringLiteral("jpn"),
                                       QStringLiteral("pal"),       QStringLiteral("ntsc"),
                                       QStringLiteral("cia"),       QStringLiteral("3ds")};
    static const QRegularExpression kMulti(QStringLiteral("^multi([2-9]|1[0-3])$"));
    static const QRegularExpression kLanguages(QStringLiteral("^[a-z]{2}([,+][a-z]{2})+$"));
    const QString tag = QString(word).remove(u'-').toLower();
    return kWords.contains(tag) || kMulti.match(tag).hasMatch() || kLanguages.match(tag).hasMatch();
}

QList<QStringView> words(QStringView text)
{
    static const QString kSeparators = QStringLiteral("._-[](){}");
    QList<QStringView> out;
    qsizetype start = 0;
    for (qsizetype i = 0; i <= text.size(); ++i) {
        if (i == text.size() || text.at(i).isSpace() || kSeparators.contains(text.at(i))) {
            if (i > start)
                out.append(text.mid(start, i - start));
            start = i + 1;
        }
    }
    return out;
}

bool isVersion(QStringView word)
{
    return word.size() > 1 && word.at(0).toLower() == u'v'
        && std::all_of(word.begin() + 1, word.end(), [](QChar c) { return c.isDigit(); });
}

bool isDlcWord(QStringView word)
{
    return word.compare(u"dlc", Qt::CaseInsensitive) == 0 || word.compare(u"dlcs", Qt::CaseInsensitive) == 0;
}
}

QString titleId(const QString &fileName)
{
    for (qsizetype i = fileName.indexOf(u'['); i >= 0; i = fileName.indexOf(u'[', i + 1)) {
        if (i + 17 >= fileName.size() || fileName.at(i + 17) != u']')
            continue;
        const QStringView digits = QStringView(fileName).mid(i + 1, 16);
        if (isHexWord(digits))
            return digits.toString().toUpper();
    }
    const QString base = withoutExtension(fileName);
    for (const QStringView word : words(base)) {
        if (isBareTitleId(word))
            return word.toString().toUpper();
    }
    return {};
}

Kind kindOf(const QString &titleId)
{
    if (titleId.size() != 16 || !titleId.startsWith(QLatin1String("01")) || RomInfoReader::isSwitchBaseId(titleId))
        return Kind::Game;
    if (titleId.endsWith(QLatin1String("800")))
        return Kind::Update;
    return Kind::Dlc;
}

QString cleanTitle(const QString &fileName, const QString &platform)
{
    return cleanName(withoutExtension(fileName), platform);
}

QString cleanName(const QString &name, const QString &platform)
{
    const QString base = name.normalized(QString::NormalizationForm_C);

    // Scene-style names use dots for spaces; a name with spaces keeps its dots (`Bros.`).
    const bool dotsAreSpaces = !base.contains(u' ') && base.contains(u'.');
    QString out;
    out.reserve(base.size());
    for (qsizetype i = 0; i < base.size(); ++i) {
        const QChar c = base.at(i);
        const QChar close = c == u'[' ? u']' : c == u'(' ? u')' : c == u'{' ? u'}' : QChar();
        if (!close.isNull()) {
            const qsizetype end = base.indexOf(close, i + 1);
            if (end > i) {
                out += u' ';
                i = end;
                continue;
            }
        }
        out += c == u'_' || (dotsAreSpaces && c == u'.') ? QChar(u' ') : c;
    }

    QStringList kept;
    bool afterTitleId = false;
    for (const QString &word : out.split(u' ', Qt::SkipEmptyParts)) {
        if (isBareTitleId(word)) {
            afterTitleId = true;
            continue;
        }
        const bool version = word.size() > 1 && word.at(0) == u'v'
            && std::all_of(word.cbegin() + 1, word.cend(), [](QChar c) { return c.isDigit(); });
        if (afterTitleId && version)
            continue;
        kept.append(word);
    }
    // 3DS and DS scene sets number their releases (`0699 - Professor Layton…`). Other
    // platforms have real titles of that shape (`2064 - Read Only Memories`).
    if ((platform == QLatin1String("3ds") || platform == QLatin1String("nds")) && kept.size() > 2
        && kept.at(1) == QLatin1String("-") && isReleaseNumber(kept.at(0))) {
        kept.removeFirst();
        kept.removeFirst();
    }
    // Tags that tools append bare (`Uprising -decrypted`, `Heroes, The Multi5`). Only at the
    // end, so a title word like "Decrypted" earlier in the name stays.
    while (kept.size() > 1 && isTrailingTag(kept.last()))
        kept.removeLast();
    out = kept.join(u' ');
    qsizetype start = 0;
    qsizetype end = out.size();
    while (start < end && isDangling(out.at(start)))
        ++start;
    while (end > start && isDangling(out.at(end - 1)))
        --end;
    out = out.mid(start, end - start);
    if (out.isEmpty())
        return base.trimmed();

    // No-Intro files the article last (`Legend of Zelda, The - Tri Force Heroes`).
    static const QRegularExpression kArticle(QStringLiteral("^(.+?),\\s+(The|An|A)(\\s+-\\s+.*|\\s*)$"));
    if (const QRegularExpressionMatch m = kArticle.match(out); m.hasMatch())
        out = m.captured(2) + u' ' + m.captured(1) + m.captured(3);
    // Stores write a subtitle after a colon. Only the first separator: later ones may be part of the name.
    if (const qsizetype dash = out.indexOf(QLatin1String(" - ")); dash > 0)
        out.replace(dash, 3, QLatin1String(": "));
    return out;
}

namespace {
bool isApostrophe(QChar c)
{
    return c == u'\'' || c == u'’';
}

bool isWordChar(QChar c)
{
    return c.isLetterOrNumber() || c.isMark() || c.isSurrogate() || isApostrophe(c);
}

bool isRomanNumeral(const QString &word)
{
    static const QRegularExpression kRoman(QStringLiteral("^X{0,3}(IX|IV|V?I{0,3})$"),
                                           QRegularExpression::CaseInsensitiveOption);
    return !word.isEmpty() && kRoman.match(word).hasMatch();
}
}

QString fixCase(const QString &title)
{
    const bool hasLower = std::any_of(title.cbegin(), title.cend(), [](QChar c) { return c.isLower(); });
    const bool hasUpper = std::any_of(title.cbegin(), title.cend(), [](QChar c) { return c.isUpper(); });
    if (hasLower == hasUpper)
        return title;

    QString out;
    out.reserve(title.size());
    for (qsizetype i = 0; i < title.size();) {
        if (!isWordChar(title.at(i))) {
            out += title.at(i++);
            continue;
        }
        qsizetype end = i;
        while (end < title.size() && isWordChar(title.at(end)))
            ++end;
        const QString word = title.mid(i, end - i);
        i = end;
        // Words starting with a digit (`3D`, `2nd`) are left as they are.
        if (!word.at(0).isLetter())
            out += word;
        else if (isRomanNumeral(word))
            out += word.toUpper();
        else
            out += word.left(1).toUpper() + word.mid(1).toLower();
    }
    return out;
}

Info parse(const QString &fileName, const QString &platform)
{
    Info info;
    info.title = fixCase(cleanTitle(fileName, platform));
    info.titleId = titleId(fileName);
    info.kind = kindOf(info.titleId);
    return info;
}

void applyFileId(Info &info, const QString &fileName, const QString &fileId, const QString &platform)
{
    if (!info.titleId.isEmpty())
        return;
    info.titleId = fileId;
    // The high half of a Wii U title ID says what it is.
    if (platform == QLatin1String("wiiu")) {
        if (fileId.startsWith(QLatin1String("0005000E")))
            info.kind = Kind::Update;
        else if (fileId.startsWith(QLatin1String("0005000C")))
            info.kind = Kind::Dlc;
        return;
    }
    if (platform != QLatin1String("switch"))
        return;
    if (!fileId.isEmpty())
        info.kind = kindOf(fileId);
    else {
        const QString base = withoutExtension(fileName);
        const QList<QStringView> parts = words(base);
        if (std::any_of(parts.cbegin(), parts.cend(), isDlcWord))
            info.kind = Kind::Unsure;
    }
}

bool looksLikeDlc(const QString &fileName)
{
    // `Game + DLC` is the game with its DLC included.
    const QString base = withoutExtension(fileName);
    if (base.contains(u'+'))
        return false;
    QList<QStringView> parts = words(base);
    while (!parts.isEmpty() && isVersion(parts.last()))
        parts.removeLast();
    return !parts.isEmpty() && isDlcWord(parts.last());
}

Info parseFolder(const QString &folderName)
{
    Info info;
    info.title = fixCase(cleanName(folderName));
    return info;
}
}

namespace {
QString plural(int n, const char *one, const char *many)
{
    return QStringLiteral("%1 %2").arg(n).arg(QLatin1String(n == 1 ? one : many));
}

QList<RomFile> listRoms(const QString &folder, const QSet<QString> &extensions, const QSet<QString> &names)
{
    QList<RomFile> out;
    // Without QDir::Hidden, hidden files are skipped; without FollowSymlinks, symlinked
    // folders aren't entered. Hidden folders are checked by hand below.
    QDirIterator it(folder, QDir::Files | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    const qsizetype prefix = folder.size() + 1;
    const QStringList patterns(names.cbegin(), names.cend());
    while (it.hasNext()) {
        const QFileInfo info = it.nextFileInfo();
        const QString relative = info.filePath().mid(prefix);
        if (!extensions.contains(info.suffix().toLower()) && !Emulators::matchesFile(patterns, relative))
            continue;
        if (relative.startsWith(u'.') || relative.contains(QLatin1String("/.")))
            continue;
        out.append({relative, info.size()});
    }
    return out;
}

bool isFolderGame(const QString &path, const QSet<QString> &folderGameFiles)
{
    return path.contains(u'/') && Emulators::matchesFile({folderGameFiles.cbegin(), folderGameFiles.cend()}, path);
}

QString gameFolderOf(const QString &path, const QSet<QString> &folderGameFiles)
{
    return Emulators::gameFolder({folderGameFiles.cbegin(), folderGameFiles.cend()}, path);
}

// A folder game's file in an update folder: shadPS4 looks for a game's update next to it,
// in `<game>-UPDATE` or `<game>-patch`.
bool isFolderUpdate(const QString &path, const QSet<QString> &folderGameFiles)
{
    if (!isFolderGame(path, folderGameFiles))
        return false;
    const QString folder = QFileInfo(path).dir().dirName();
    return folder.endsWith(QLatin1String("-update"), Qt::CaseInsensitive)
        || folder.endsWith(QLatin1String("-patch"), Qt::CaseInsensitive);
}

RomName::Info infoOf(const QString &path, const QSet<QString> &folderGameFiles, const QString &platform)
{
    return isFolderGame(path, folderGameFiles)
        ? RomName::parseFolder(gameFolderOf(path, folderGameFiles).section(u'/', -1))
        : RomName::parse(QFileInfo(path).fileName(), platform);
}

// A Wii U dump can hold several programs in `code`, and is still one game.
void dropExtraPrograms(const QString &folder, QList<RomFile> *roms)
{
    QHash<QString, QStringList> byFolder;
    for (const RomFile &rom : std::as_const(*roms)) {
        if (Emulators::matchesFile({QStringLiteral("code/*.rpx")}, rom.path))
            byFolder[rom.path.section(u'/', 0, -2)].append(rom.path);
    }
    QSet<QString> extra;
    for (auto it = byFolder.begin(); it != byFolder.end(); ++it) {
        if (it->size() < 2)
            continue;
        it->sort();
        const QString named = RomInfoReader::wiiUProgram(folder + u'/' + it.key());
        QString keep = it->first();
        for (const QString &path : std::as_const(*it)) {
            if (path.section(u'/', -1).compare(named, Qt::CaseInsensitive) == 0)
                keep = path;
        }
        for (const QString &path : std::as_const(*it)) {
            if (path != keep)
                extra.insert(path);
        }
    }
    roms->removeIf([&](const RomFile &rom) { return extra.contains(rom.path); });
}
}

qint64 folderSize(const QString &folder)
{
    qint64 total = 0;
    QDirIterator it(folder, QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext())
        total += it.nextFileInfo().size();
    return total;
}

RomPick inspectRomPick(const QString &path, const QList<Platform> &platforms, const QList<EmulatorDef> &emulators)
{
    const QFileInfo file(path);
    const QString extension = file.suffix().toLower();

    RomPick out;
    QSet<QString> folderFiles;
    for (const Platform &platform : platforms) {
        for (const QString &id : platform.emulators) {
            const EmulatorDef *e = Emulators::find(emulators, id);
            if (!e)
                continue;
            const bool byName = Emulators::matchesFile(e->files, path);
            if (byName || (!extension.isEmpty() && e->extensionsFor(platform.id).contains(extension))) {
                out.platforms.append(platform.id);
                if (byName)
                    folderFiles.unite(QSet<QString>(e->files.cbegin(), e->files.cend()));
                break;
            }
        }
    }

    if (!folderFiles.isEmpty()) {
        // The game is the folder, named after the first folder up that isn't part of the
        // dump's layout (PS3_GAME/USRDIR) or a disc serial (CUSA00900, BLUS30443).
        static const QRegularExpression kLayout(QStringLiteral("^(code|USRDIR|PS3_GAME|[A-Z]{4}\\d{5}(-UPDATE|-patch)?)$"),
                                                QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression kUpdateSuffix(QStringLiteral("-(UPDATE|patch)$"),
                                                      QRegularExpression::CaseInsensitiveOption);
        const QStringList folders = file.path().split(u'/', Qt::SkipEmptyParts);
        qsizetype i = folders.size() - 1;
        while (i > 0 && kLayout.match(folders.at(i)).hasMatch())
            --i;
        out.info = RomName::parseFolder(i >= 0 ? QString(folders.at(i)).remove(kUpdateSuffix) : QString());
        const QString kWiiU = QStringLiteral("wiiu");
        if (out.platforms.contains(kWiiU)) {
            const RomInfo inside = RomInfoReader::readFolder(file.path() + QStringLiteral("/.."), kWiiU);
            if (!inside.title.isEmpty())
                out.info.title = RomName::fixCase(inside.title);
            RomName::applyFileId(out.info, file.fileName(), inside.titleId, kWiiU);
        }
        if (out.info.kind == RomName::Kind::Dlc)
            out.problem = QStringLiteral("This is DLC for %1; install it in the emulator").arg(out.info.title);
        else if (out.info.kind == RomName::Kind::Update || isFolderUpdate(path, folderFiles))
            out.problem =
                QStringLiteral("This is an update for %1; install it in the emulator").arg(out.info.title);
        return out;
    }

    out.info = RomName::parse(file.fileName(), out.platforms.size() == 1 ? out.platforms.first() : QString());
    const QString kSwitch = QStringLiteral("switch");
    if (out.platforms.contains(kSwitch))
        RomName::applyFileId(out.info, file.fileName(), RomInfoReader::read(path, kSwitch).titleId, kSwitch);
    if (out.info.kind == RomName::Kind::Update)
        out.problem = QStringLiteral("This is an update for %1; install it in the emulator").arg(out.info.title);
    else if (out.info.kind == RomName::Kind::Dlc)
        out.problem = QStringLiteral("This is DLC for %1; install it in the emulator").arg(out.info.title);
    return out;
}

RomIndexUpdate updateRomIndex(const QString &platform, const QList<RomEntry> &index, const QStringList &found,
                              QSet<QString> *taken, const QSet<QString> &folderGameFiles,
                              const QHash<QString, qint64> &sizes, const QHash<QString, RomInfo> &fromFiles,
                              const QSet<QString> &knownDlc, const QSet<QString> &ignored)
{
    RomIndexUpdate out;
    for (const RomEntry &e : index) {
        if (isFolderUpdate(e.path, folderGameFiles))
            ++out.dropped;
        else
            out.entries.append(e);
    }

    const QSet<QString> foundSet(found.cbegin(), found.cend());
    bool resized = false;
    QList<qsizetype> gone;
    for (qsizetype i = 0; i < out.entries.size(); ++i) {
        RomEntry &e = out.entries[i];
        if (!foundSet.contains(e.path)) {
            gone.append(i);
        } else if (const qint64 size = sizes.value(e.path); size > 0 && size != e.size) {
            e.size = size;
            resized = true;
        }
    }

    QSet<QString> indexed;
    for (const RomEntry &e : index)
        indexed.insert(e.path);
    struct NewFile
    {
        QString path;
        RomName::Info info;
        qint64 size = 0;
        bool matched = false;
        QString source;
    };
    QList<NewFile> newFiles;
    for (const QString &path : found) {
        if (indexed.contains(path))
            continue;
        NewFile file{path, infoOf(path, folderGameFiles, platform), sizes.value(path)};
        const RomInfo inside = fromFiles.value(path);
        if (!inside.title.isEmpty()) {
            file.info.title = RomName::fixCase(inside.title);
            file.source = inside.fromDatabase ? QStringLiteral("database") : QStringLiteral("file");
        }
        RomName::applyFileId(file.info, QFileInfo(path).fileName(), inside.titleId, platform);
        newFiles.append(file);
    }
    std::sort(newFiles.begin(), newFiles.end(), [](const NewFile &a, const NewFile &b) { return a.path < b.path; });
    newFiles.removeIf([&](const NewFile &f) {
        if (ignored.contains(f.path)) {
            ++out.ignored;
            return true;
        }
        if (f.info.kind == RomName::Kind::Update || isFolderUpdate(f.path, folderGameFiles)) {
            ++out.updates;
            return true;
        }
        if (f.info.kind == RomName::Kind::Dlc || knownDlc.contains(f.path)) {
            ++out.dlc;
            return true;
        }
        return false;
    });

    const auto takeOver = [&](qsizetype entry, NewFile &file) {
        RomEntry &e = out.entries[entry];
        e.path = file.path;
        if (file.size > 0)
            e.size = file.size;
        gone.removeOne(entry);
        file.matched = true;
        ++out.renamed;
    };

    for (NewFile &file : newFiles) {
        if (file.info.titleId.isEmpty())
            continue;
        const auto entry = std::find_if(gone.cbegin(), gone.cend(),
                                        [&](qsizetype i) { return out.entries.at(i).titleId == file.info.titleId; });
        if (entry != gone.cend())
            takeOver(*entry, file);
    }

    // Without a title ID, a new file takes over an entry whose file is gone when they share
    // a key and nothing else on either side does: a guess is never made.
    const auto matchBy = [&](const std::function<QString(const QString &path, qint64 size)> &key) {
        QHash<QString, QList<qsizetype>> goneByKey;
        for (const qsizetype i : std::as_const(gone)) {
            const RomEntry &e = out.entries.at(i);
            if (const QString k = key(e.path, e.size); !k.isEmpty())
                goneByKey[k].append(i);
        }
        QHash<QString, QList<qsizetype>> newByKey;
        for (qsizetype i = 0; i < newFiles.size(); ++i) {
            const NewFile &f = newFiles.at(i);
            if (const QString k = key(f.path, f.size); !f.matched && !k.isEmpty())
                newByKey[k].append(i);
        }
        for (auto it = newByKey.cbegin(); it != newByKey.cend(); ++it) {
            const QList<qsizetype> entries = goneByKey.value(it.key());
            if (it->size() != 1 || entries.size() != 1)
                continue;
            NewFile &file = newFiles[it->first()];
            const QString &titleId = out.entries.at(entries.first()).titleId;
            if (!titleId.isEmpty() && !file.info.titleId.isEmpty() && titleId != file.info.titleId)
                continue;
            takeOver(entries.first(), file);
        }
    };
    matchBy([&](const QString &path, qint64) { return infoOf(path, folderGameFiles, platform).title.toCaseFolded(); });
    matchBy([](const QString &path, qint64 size) {
        return size > 0 ? QStringLiteral("%1 %2").arg(size).arg(QFileInfo(path).suffix().toLower()) : QString();
    });

    for (const NewFile &file : std::as_const(newFiles)) {
        if (file.matched)
            continue;
        RomEntry entry;
        entry.path = file.path;
        entry.title = file.info.title;
        entry.titleId = file.info.titleId;
        entry.titleSource = file.source.isEmpty() ? QStringLiteral("filename") : file.source;
        entry.size = file.size;
        if (file.info.kind == RomName::Kind::Unsure) {
            out.unsure.append(entry);
            continue;
        }
        out.named += file.source == QLatin1String("file") ? 1 : 0;
        out.namedFromDatabase += file.source == QLatin1String("database") ? 1 : 0;
        entry.id = GameId::forTitle(platform, file.info.title, *taken);
        taken->insert(entry.id);
        out.entries.append(entry);
        out.addedIds.append(entry.id);
        ++out.added;
    }
    out.changed = out.added > 0 || out.renamed > 0 || out.dropped > 0 || resized;
    return out;
}

QList<RomNameJob> romNameJobs(const Platform &platform, const QList<EmulatorDef> &emulators,
                              const QList<RomEntry> &index, const QHash<QString, QString> &files,
                              const QSet<QString> &editedIds)
{
    QSet<QString> names;
    for (const QString &id : platform.emulators) {
        if (const EmulatorDef *e = Emulators::find(emulators, id))
            names.unite(QSet<QString>(e->files.cbegin(), e->files.cend()));
    }
    QList<RomNameJob> out;
    for (const RomEntry &e : index) {
        const QString folder = files.value(e.path);
        // Titles already read from a file or a database are read again: a later reader can name them better.
        if (editedIds.contains(e.id) || folder.isEmpty() || isFolderUpdate(e.path, names))
            continue;
        if (isFolderGame(e.path, names))
            out.append({e.path, folder + u'/' + gameFolderOf(e.path, names), true});
        else if (RomInfoReader::reads(platform.id, QFileInfo(e.path).suffix()))
            out.append({e.path, folder + u'/' + e.path, false});
    }
    return out;
}

// What a new or listed file says about itself, with the name database's answer where the file has no name.
// Updates and DLC are never looked up: a database lists base games.
static RomInfo readRom(RomDb &db, const QString &platform, const QString &source, bool folder)
{
    RomInfo info = folder ? RomInfoReader::readFolder(source, platform) : RomInfoReader::read(source, platform);
    if (info.title.isEmpty() && !folder) {
        const RomName::Info named = RomName::parse(QFileInfo(source).fileName(), platform);
        if (named.kind == RomName::Kind::Game)
            db.name(platform, named.titleId, &info);
    }
    return info;
}

QList<RomNameRead> readRomNames(const QString &platform, const QList<RomNameJob> &jobs, const RomDbOptions &romDb)
{
    RomDb db(romDb);
    QList<RomNameRead> out;
    for (const RomNameJob &job : jobs) {
        const RomInfo info = readRom(db, platform, job.source, job.folder);
        if (!info.title.isEmpty())
            out.append({job.path, info});
    }
    return out;
}

RomNamesUpdate applyRomNames(const QList<RomEntry> &index, const QList<RomNameRead> &reads)
{
    QHash<QString, RomInfo> byPath;
    for (const RomNameRead &r : reads)
        byPath.insert(r.path, r.info);
    RomNamesUpdate out;
    out.entries = index;
    for (RomEntry &e : out.entries) {
        const auto read = byPath.constFind(e.path);
        if (read == byPath.cend())
            continue;
        const RomEntry before = e;
        const QString title = RomName::fixCase(read->title);
        if (title != e.title) {
            e.title = title;
            ++out.renamed;
        }
        e.titleSource = read->fromDatabase ? QStringLiteral("database") : QStringLiteral("file");
        if (e.titleId.isEmpty())
            e.titleId = read->titleId;
        out.changed = out.changed || e != before;
    }
    return out;
}

QString missingRomFolderText(const QString &folder)
{
    return QStringLiteral("ROM folder %1 not found; its games show as \"ROM not found\"").arg(folder);
}

RomScanResult scanRomFolders(const QList<Platform> &platforms, const QList<EmulatorDef> &emulators,
                             const QMap<QString, QList<RomEntry>> &indexes, QSet<QString> taken,
                             const QString &dataDir, const QString &home, const QSet<QString> &claimed,
                             const RomDbOptions &romDbOptions, const QMap<QString, QStringList> &dlc,
                             const QMap<QString, QStringList> &ignoredPaths)
{
    RomScanResult out;
    RomDb romDb(romDbOptions);
    const auto stopped = [&] { return romDbOptions.cancelled && romDbOptions.cancelled(); };
    for (const Platform &platform : platforms) {
        if (stopped())
            break;
        if (platform.romFolders.isEmpty())
            continue;
        const QString at = QStringLiteral("library/platforms.toml:%1").arg(platform.line);

        QSet<QString> extensions;
        QSet<QString> names;
        for (const QString &id : platform.emulators) {
            if (const EmulatorDef *e = Emulators::find(emulators, id)) {
                const QStringList own = e->extensionsFor(platform.id);
                extensions.unite(QSet<QString>(own.cbegin(), own.cend()));
                names.unite(QSet<QString>(e->files.cbegin(), e->files.cend()));
            }
        }
        if (extensions.isEmpty() && names.isEmpty()) {
            QStringList candidates;
            for (const EmulatorDef &e : emulators) {
                if (e.platforms.contains(platform.id))
                    candidates.append(QStringLiteral("\"%1\"").arg(e.id));
            }
            out.warnings.append(QStringLiteral("%1: %2 has ROM folders but no emulators, so they aren't scanned%3")
                                    .arg(at, platform.name,
                                         candidates.isEmpty() ? QString()
                                                              : QStringLiteral("; add emulators = [%1]")
                                                                    .arg(candidates.join(QStringLiteral(", ")))));
            continue;
        }

        QHash<QString, QString> files;
        QStringList found;
        QHash<QString, qint64> sizes;
        QSet<QString> folders;
        int foldersScanned = 0;
        int notGames = 0;
        for (const QString &written : platform.romFolders) {
            const QString folder = resolveRomFolder(written, dataDir, home);
            if (folders.contains(folder)) {
                out.warnings.append(QStringLiteral("%1: ROM folder %2 is listed twice for %3").arg(at, written, platform.name));
                continue;
            }
            folders.insert(folder);
            if (!QFileInfo(folder).isDir()) {
                out.missingFolders[platform.id].append(written);
                out.warnings.append(QStringLiteral("%1: %2").arg(at, missingRomFolderText(written)));
                continue;
            }
            ++foldersScanned;
            QList<RomFile> roms = listRoms(folder, extensions, names);
            if (platform.id == QLatin1String("wiiu"))
                dropExtraPrograms(folder, &roms);
            for (const auto &[path, size] : std::as_const(roms)) {
                if (claimed.contains(folder + u'/' + path))
                    continue;
                if (romDb.isNotAGame(platform.id, path)) {
                    ++notGames;
                    continue;
                }
                if (files.contains(path)) {
                    out.warnings.append(QStringLiteral("%1: %2 is in two ROM folders of %3; using the one in %4")
                                            .arg(at, path, platform.name, files.value(path)));
                    continue;
                }
                files.insert(path, folder);
                found.append(path);
                sizes.insert(path, size);
            }
        }

        // A folder game's size is its whole folder's, which can be thousands of files: it's added
        // up once, when the index has none.
        const QList<RomEntry> index = indexes.value(platform.id);
        QHash<QString, qint64> known;
        for (const RomEntry &e : index)
            known.insert(e.path, e.size);
        for (const QString &path : std::as_const(found)) {
            if (isFolderGame(path, names) && !isFolderUpdate(path, names))
                sizes[path] = known.value(path) > 0 ? known.value(path)
                                                    : folderSize(files.value(path) + u'/' + gameFolderOf(path, names));
        }

        // Only files new to the index are opened: a rescan of a known library reads nothing.
        QSet<QString> indexed;
        for (const RomEntry &e : index)
            indexed.insert(e.path);
        const QStringList listed = dlc.value(platform.id);
        const QSet<QString> knownDlc(listed.cbegin(), listed.cend());
        const QStringList removed = ignoredPaths.value(platform.id);
        const QSet<QString> ignored(removed.cbegin(), removed.cend());
        QHash<QString, RomInfo> fromFiles;
        for (const QString &path : std::as_const(found)) {
            if (indexed.contains(path) || knownDlc.contains(path) || ignored.contains(path) || isFolderUpdate(path, names))
                continue;
            if (stopped())
                return out;
            const QString folder = files.value(path);
            const bool isFolder = isFolderGame(path, names);
            const RomInfo inside = readRom(romDb, platform.id,
                                           isFolder ? folder + u'/' + gameFolderOf(path, names) : folder + u'/' + path,
                                           isFolder);
            if (!inside.title.isEmpty() || !inside.titleId.isEmpty())
                fromFiles.insert(path, inside);
        }

        const RomIndexUpdate update = updateRomIndex(platform.id, index, found, &taken, names, sizes, fromFiles, knownDlc, ignored);
        if (update.changed)
            out.indexes.insert(platform.id, update.entries);
        if (!update.addedIds.isEmpty())
            out.added.insert(platform.id, update.addedIds);
        out.files.insert(platform.id, files);
        if (!update.unsure.isEmpty())
            out.unsure.insert(platform.id, update.unsure);

        int missing = 0;
        for (const RomEntry &e : update.entries)
            missing += files.contains(e.path) ? 0 : 1;
        QString line = QStringLiteral("%1: %2 in %3, %4 new, %5 renamed, %6 not found")
                           .arg(platform.id, plural(int(found.size()), "file", "files"),
                                plural(foldersScanned, "folder", "folders"))
                           .arg(update.added)
                           .arg(update.renamed)
                           .arg(missing);
        if (update.updates > 0 || update.dlc > 0)
            line += QStringLiteral("; skipped %1 and %2")
                        .arg(plural(update.updates, "update", "updates"), plural(update.dlc, "DLC file", "DLC files"));
        if (!update.unsure.isEmpty())
            line += QStringLiteral("; asking about %1").arg(plural(int(update.unsure.size()), "file", "files"));
        out.log.append(line);
        if (notGames > 0)
            out.log.append(QStringLiteral("%1: left out %2 that are not games (BIOS or device sets)")
                               .arg(platform.id, plural(notGames, "file", "files")));
        if (update.named > 0)
            out.log.append(QStringLiteral("%1: named %2 from their files")
                               .arg(platform.id, plural(update.named, "new game", "new games")));
        if (update.namedFromDatabase > 0)
            out.log.append(QStringLiteral("%1: named %2 from a name database")
                               .arg(platform.id, plural(update.namedFromDatabase, "new game", "new games")));
    }
    return out;
}
