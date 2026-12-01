#include "prefixcheck.h"
#include "paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTemporaryDir>

namespace PrefixCheck {
namespace {
const QString kCommand = QStringLiteral("%command%");

QString tr(const char *text)
{
    return QCoreApplication::translate("PrefixCheck", text);
}

bool present(const QString &path)
{
    const QFileInfo info(path);
    return info.exists() || info.isSymLink();
}

QString parentOf(const QString &path)
{
    return QFileInfo(path).path();
}

QString nearestExisting(QString path)
{
    while (!present(path) && path != parentOf(path))
        path = parentOf(path);
    return path;
}

bool within(const QString &path, const QString &folder)
{
    return path == folder || path.startsWith(folder.endsWith(u'/') ? folder : folder + u'/');
}

QString pickedPrefix(QString folder)
{
    if (QFileInfo(folder).fileName() == QLatin1String("drive_c") && isPrefix(parentOf(folder)))
        folder = parentOf(folder);
    if (QFileInfo(folder).fileName() == QLatin1String("pfx") && isPrefix(parentOf(folder)))
        folder = parentOf(folder);
    return folder;
}

bool is32Bit(const QString &folder)
{
    QFile registry(GamePrefix::winePrefix(folder) + QStringLiteral("/system.reg"));
    return registry.open(QIODevice::ReadOnly) && registry.read(4096).contains("\n#arch=win32");
}

// What Wine needs of a drive, tried on it: links, ":" in names, and files that are the user's own.
QString tryDrive(const QString &folder, const Context &context)
{
    QTemporaryDir probe(folder + QStringLiteral("/.lattis-check-XXXXXX"));
    if (!probe.isValid())
        return tr("Lattis can't write there.");
    if (QFileInfo(probe.path()).ownerId() != context.user) {
        return tr("Files made there aren't owned by you, so Wine would refuse the prefix. Check how the drive "
                  "is mounted.");
    }
    if (context.noLinks
        || ::symlink("target", QFile::encodeName(probe.filePath(QStringLiteral("link"))).constData()) != 0) {
        return tr("That drive has no symbolic links (FAT and exFAT drives don't), so a prefix can't work there.");
    }
    QFile colon(probe.filePath(QStringLiteral("c:")));
    if (context.noColons || !colon.open(QIODevice::WriteOnly) || !QFileInfo::exists(colon.fileName()))
        return tr("That drive doesn't allow “:” in file names, which a prefix needs.");
    return {};
}

// A Proton version as a prefix's `version` file or a Proton's script has it: Valve's "9.0-200" or
// "GE-Proton10-4". Builds of one release don't make it newer.
struct Release
{
    bool ge = false;
    int major = -1;
    int minor = 0;
};

Release releaseOf(const QString &version)
{
    static const QRegularExpression pattern(QStringLiteral("^(?:GE-Proton(\\d+)-(\\d+)|(\\d+)\\.(\\d+))"));
    const QRegularExpressionMatch m = pattern.match(version);
    if (!m.hasMatch())
        return {};
    const bool ge = !m.captured(1).isEmpty();
    return {ge, m.captured(ge ? 1 : 3).toInt(), m.captured(ge ? 2 : 4).toInt()};
}

struct Entry
{
    QLatin1String name;
    bool folder = false;
    bool wineOnly = false;
};

constexpr Entry kProtonEntries[] = {
    {QLatin1String("config_info")},
    {QLatin1String("pfx.lock")},
    {QLatin1String("tracked_files")},
    // GE-Proton's list of the upscaler DLLs it added.
    {QLatin1String("upscaler_files")},
    {QLatin1String("version")},
    {QLatin1String(".update-timestamp"), false, true},
    {QLatin1String("creation_sync_guard"), false, true},
    {QLatin1String("dosdevices"), true, true},
    {QLatin1String("drive_c"), true, true},
    // umu adds these two beside pfx in the Steam layout too.
    {QLatin1String("gstreamer-1.0"), true},
    {QLatin1String("installed_games"), false, true},
    {QLatin1String("shadercache"), true},
    {QLatin1String("system.reg"), false, true},
    {QLatin1String("system.reg.old"), false, true},
    {QLatin1String("user.reg"), false, true},
    {QLatin1String("userdef.reg"), false, true},
    {QLatin1String("winetricks.log"), false, true},
};

// A link counts as neither: only pfx may be one, to the folder itself.
bool isProtons(const QFileInfo &entry, bool selfLinked)
{
    const QString name = entry.fileName();
    if (name == QLatin1String("pfx"))
        return selfLinked ? entry.isSymLink() : !entry.isSymLink() && entry.isDir();
    for (const Entry &known : kProtonEntries) {
        if (name == known.name) {
            return (selfLinked || !known.wineOnly) && !entry.isSymLink()
                && (known.folder ? entry.isDir() : entry.isFile());
        }
    }
    return false;
}

Result checkFolder(const QString &written, const Context &context, bool keepsPrefixes)
{
    Result r;
    const auto refused = [&r](const QString &why) {
        r.problem = why;
        return r;
    };
    const auto shown = [&](const QString &path) { return Paths::tilde(path, context.home); };
    if (written.contains(u'\n') || written.contains(u'\r') || written.contains(kCommand))
        return refused(tr("A prefix folder's path can't contain %command% or a line break."));
    r.folder = GamePrefix::customFolder(written, context.home);
    if (r.folder.isEmpty())
        return refused(tr("Give the folder's full path, or one starting with ~/"));
    if (!keepsPrefixes)
        r.folder = pickedPrefix(r.folder);
    if (const QString point = GamePrefix::unmountedPoint(r.folder); !point.isEmpty())
        return refused(tr("%1 isn't mounted (it's listed in /etc/fstab). Mount it first.").arg(shown(point)));
    const QFileInfo info(r.folder);
    if (present(r.folder) && !info.isDir())
        return refused(tr("%1 isn't a folder.").arg(shown(r.folder)));

    const QString there = resolved(r.folder);
    const QString steams =
        tr("That's one of Steam's own folders. To use Steam's folder, reset the prefix instead.");
    if (!context.steamRoot.isEmpty() && within(there, resolved(context.steamRoot)))
        return refused(steams);
    for (const QString &steamapps : context.steamLibraries) {
        const QString apps = resolved(steamapps);
        if (there == parentOf(apps) || within(there, apps))
            return refused(steams);
    }
    if (!context.dataDir.isEmpty()) {
        const QString data = resolved(context.dataDir);
        if (within(there, data))
            return refused(tr("That's inside Lattis's data folder. Choose a folder outside it."));
        if (!keepsPrefixes && within(data, there))
            return refused(tr("That folder holds Lattis's data folder. Choose another one."));
    }
    for (QString up = parentOf(there); up != parentOf(up); up = parentOf(up)) {
        if (isPrefix(up))
            return refused(tr("That folder is inside another prefix: %1").arg(shown(pickedPrefix(up))));
    }

    if (info.isDir()) {
        if (!info.isReadable() || !info.isExecutable())
            return refused(tr("Lattis can't read that folder."));
        r.content = Content::Empty;
        if (keepsPrefixes) {
            if (isPrefix(r.folder))
                return refused(tr("That folder is a prefix itself. Choose the folder to keep prefixes in."));
        } else if (!QDir(r.folder).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot)) {
            if (!isPrefix(r.folder))
                return refused(tr("Choose an empty folder or an existing prefix"));
            r.content = Content::Prefix;
            r.layout = GamePrefix::layout(r.folder);
        }
        const QString wine = r.content == Content::Prefix ? GamePrefix::winePrefix(r.folder) : r.folder;
        if (info.ownerId() != context.user || QFileInfo(wine).ownerId() != context.user)
            return refused(tr("That folder belongs to another user."));
        if (r.content == Content::Prefix && is32Bit(r.folder))
            return refused(tr("That's a 32-bit prefix. Proton needs a 64-bit one."));
    }

    const QString drive = nearestExisting(r.folder);
    if (!QFileInfo(drive).isDir())
        return refused(tr("%1 isn't a folder.").arg(shown(drive)));
    if (const QString why = tryDrive(drive, context); !why.isEmpty())
        return refused(why);

    if (const QString warning = driveWarning(drive, context, keepsPrefixes); !warning.isEmpty())
        r.warnings.append(warning);
    if (r.content == Content::Prefix && !context.protonVersion.isEmpty()) {
        QFile file(r.folder + QStringLiteral("/version"));
        const QString last =
            file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readLine(256)).trimmed() : QString();
        if (!last.isEmpty() && last != context.protonVersion) {
            r.warnings.append(versionWarning(last, context));
            r.versionWarned = true;
        }
    }
    return r;
}
}

QString resolved(const QString &path)
{
    const QString clean = QDir::cleanPath(path);
    const QString existing = nearestExisting(clean);
    const QString canonical = QFileInfo(existing).canonicalFilePath();
    return canonical.isEmpty() ? clean : QDir::cleanPath(canonical + u'/' + clean.mid(existing.size()));
}

bool within(const QString &path, const QString &folder)
{
    const QString there = resolved(folder);
    const QString inner = resolved(path);
    return inner == there || inner.startsWith(there + u'/');
}

QString versionWarning(const QString &last, const Context &context)
{
    const Release was = releaseOf(last);
    const Release now = releaseOf(context.protonVersion);
    if (was.major >= 0 && now.major >= 0 && was.ge == now.ge
        && std::pair(was.major, was.minor) > std::pair(now.major, now.minor)) {
        const QString shown = was.ge ? last : QStringLiteral("%1.%2").arg(was.major).arg(was.minor);
        return tr("This prefix was last used with a newer Proton (%1) than %2. Running it rewrites it, and the "
                  "game may not start.")
            .arg(shown, context.protonName);
    }
    const QString shown = was.major >= 0 && !was.ge ? QStringLiteral("Proton ") + last : last;
    return tr("This prefix was last used with %1. Running it with %2 rewrites it.").arg(shown, context.protonName);
}

QString removalRefusal(const QString &folder)
{
    const QFileInfo info(folder);
    // Unlisted, a folder would look as if nothing else were in it.
    if (!info.isDir() || !info.isReadable() || !info.isExecutable())
        return tr("Lattis can't read it");
    if (!QFileInfo(folder + QStringLiteral("/pfx/drive_c")).isDir())
        return tr("there's no pfx/drive_c in it");
    const QFileInfo pfx(folder + QStringLiteral("/pfx"));
    const bool selfLinked = pfx.isSymLink() && pfx.canonicalFilePath() == info.canonicalFilePath();
    const QFileInfoList entries = QDir(folder).entryInfoList(
        QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDir::Name);
    QStringList others;
    for (const QFileInfo &entry : entries) {
        if (!isProtons(entry, selfLinked))
            others.append(entry.fileName());
    }
    if (others.isEmpty())
        return {};
    if (others.size() == 1)
        return tr("it holds “%1”, which Proton didn't put there").arg(others.first());
    return QCoreApplication::translate("PrefixCheck", "it holds “%1” and %n other thing(s) Proton didn't put there",
                                       nullptr, int(others.size() - 1))
        .arg(others.first());
}

Result check(const QString &written, const Context &context)
{
    return checkFolder(written, context, false);
}

Result checkParent(const QString &written, const Context &context)
{
    return checkFolder(written, context, true);
}

QString driveWarning(const QString &folder, const Context &context, bool keepsPrefixes)
{
    const QString drive = nearestExisting(folder);
    const QByteArray type = context.fileSystem ? context.fileSystem(drive) : QStorageInfo(drive).fileSystemType();
    // ntfs-3g mounts show as fuseblk.
    if (!type.startsWith("ntfs") && type != "fuseblk")
        return {};
    return keepsPrefixes ? tr("This drive is NTFS. Prefixes work there only as long as it stays mounted this way; "
                              "a Linux file system is safer.")
                         : tr("This drive is NTFS. The prefix works there only as long as it stays mounted this "
                              "way; a Linux file system is safer.");
}

QString userToLink(const QString &folder, const QString &systemUser)
{
    const QString driveC = GamePrefix::driveC(folder);
    if (present(driveC + QStringLiteral("/users/steamuser")))
        return {};
    const QString name = GamePrefix::user(driveC, systemUser);
    return GamePrefix::users(driveC).contains(name) ? name : QString();
}

bool isPrefix(const QString &folder)
{
    switch (GamePrefix::layout(folder)) {
    case GamePrefix::Layout::Steam:
        return QFileInfo(folder + QStringLiteral("/pfx/drive_c")).isDir();
    case GamePrefix::Layout::Umu:
        return QFileInfo(folder + QStringLiteral("/pfx")).canonicalFilePath() == QFileInfo(folder).canonicalFilePath();
    case GamePrefix::Layout::Wine:
        return true;
    }
    return false;
}

QString create(const QString &folder, QStringList *made)
{
    QStringList missing;
    for (QString path = folder; !present(path) && path != parentOf(path); path = parentOf(path))
        missing.prepend(path);
    QStringList done;
    for (const QString &path : std::as_const(missing)) {
        if (!QDir().mkdir(path)) {
            removeCreated(done);
            return tr("Can't create %1").arg(path);
        }
        done.append(path);
    }
    if (!QFileInfo(folder).isDir())
        return tr("%1 isn't a folder").arg(folder);
    if (made)
        *made = done;
    return {};
}

void removeCreated(const QStringList &made)
{
    for (auto it = made.crbegin(); it != made.crend(); ++it)
        QDir().rmdir(*it);
}

QString linkForProton(const QString &folder, const QString &systemUser)
{
    if (GamePrefix::layout(folder) != GamePrefix::Layout::Wine)
        return {};
    const auto link = [](const char *target, const QString &at) {
        return ::symlink(target, QFile::encodeName(at).constData()) == 0;
    };
    const QString driveC = GamePrefix::driveC(folder);
    const QString steamUser = driveC + QStringLiteral("/users/steamuser");
    bool linkedUser = false;
    if (const QString name = userToLink(folder, systemUser); !name.isEmpty()) {
        if (!link(QFile::encodeName(name).constData(), steamUser))
            return tr("Can't link %1 to the prefix's user folder").arg(steamUser);
        linkedUser = true;
    }
    const QString pfx = folder + QStringLiteral("/pfx");
    if (!link(".", pfx)) {
        if (linkedUser)
            QFile::remove(steamUser);
        return tr("Can't create the link %1").arg(pfx);
    }
    return {};
}

QString folderName(const QString &title)
{
    QString name = title;
    name.remove(kCommand);
    for (QChar &c : name) {
        if (c.category() == QChar::Other_Control || QStringView(u"/\\:*?\"<>|").contains(c))
            c = u' ';
    }
    name = name.simplified();
    const auto trimmed = [](QChar c) { return c == u'.' || c == u' '; };
    while (!name.isEmpty() && trimmed(name.front()))
        name.remove(0, 1);
    // A file name holds 255 bytes; this leaves room for a number after it.
    while (name.toUtf8().size() > 200)
        name.chop(name.back().isLowSurrogate() ? 2 : 1);
    while (!name.isEmpty() && trimmed(name.back()))
        name.chop(1);
    return name;
}

QString freeFolder(const QString &parent, const QString &name, const QStringList &used)
{
    const QString first = QDir::cleanPath(parent + u'/' + name);
    QString folder = first;
    for (int n = 2; present(folder) || used.contains(folder); ++n)
        folder = first + u'-' + QString::number(n);
    return folder;
}
}
