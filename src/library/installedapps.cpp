#include "installedapps.h"

#include "flatpakid.h"
#include "libraryfiles.h"
#include "managericon.h"
#include "paths.h"
#include "romscan.h"

#include <QCollator>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

namespace InstalledApps {
namespace {

constexpr qint64 kMaxEntry = 1 << 16;

// flatpakDirs name each installation's `app` folder; its menu entries and icons are beside it.
QString exportsOf(const QString &appsDir)
{
    return QFileInfo(appsDir).path() + QStringLiteral("/exports");
}

QStringList iconDirsOf(const InstallLocations &where)
{
    QStringList dirs;
    for (const QString &apps : where.flatpakDirs)
        dirs << exportsOf(apps) + QStringLiteral("/share/icons");
    dirs += where.iconDirs;
    dirs.removeDuplicates();
    return dirs;
}

bool readEntry(const QString &path, ManagerIcon::Entry *entry)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
        return false;
    *entry = ManagerIcon::parseDesktop(file.read(kMaxEntry));
    return true;
}

bool isGame(const ManagerIcon::Entry &entry)
{
    return entry.categories.contains(QLatin1String("Game")) && !entry.categories.contains(QLatin1String("Emulator"));
}

bool isLattis(const QString &appId)
{
    return appId.section(u'.', -1).compare(QLatin1String("lattis"), Qt::CaseInsensitive) == 0;
}

App fromFlatpakEntry(const QString &appId, const ManagerIcon::Entry &entry, const QStringList &icons)
{
    App app;
    app.kind = App::Kind::Flatpak;
    app.id = appId;
    app.title = entry.name.isEmpty() ? appId.section(u'.', -1) : entry.name;
    app.icon = ManagerIcon::resolveIcon(entry.icon, icons);
    app.game = isGame(entry);
    return app;
}

// The program an Exec line runs, past `env` and its assignments.
QString programOf(const ManagerIcon::Entry &entry, const QStringList &pathDirs)
{
    for (const QString &token : entry.exec) {
        if (token == QLatin1String("env") || token.endsWith(QLatin1String("/env")) || token.startsWith(u'-')
            || (token.contains(u'=') && !token.startsWith(u'/')))
            continue;
        if (QDir::isAbsolutePath(token))
            return QDir::cleanPath(token);
        for (const QString &dir : pathDirs) {
            const QString found = dir + u'/' + token;
            if (QFileInfo(found).isFile())
                return QDir::cleanPath(found);
        }
        return {};
    }
    return {};
}

bool claimedByEmulator(const QString &path, const QList<EmulatorDef> &emulators, const QString &home)
{
    const QString name = QFileInfo(path).fileName();
    const QString canonical = QFileInfo(path).canonicalFilePath();
    return std::any_of(emulators.cbegin(), emulators.cend(), [&](const EmulatorDef &e) {
        if (!e.path.isEmpty() && QFileInfo(Paths::expandHome(e.path, home)).canonicalFilePath() == canonical)
            return true;
        return !e.appimage.isEmpty() && QDir::match(e.appimage.split(u';', Qt::SkipEmptyParts), name);
    });
}

bool isOwnAppImage(const QString &path, const QString &title, const QString &ownAppImage)
{
    static const QRegularExpression named(QStringLiteral("^lattis([-_. ].*)?$"),
                                          QRegularExpression::CaseInsensitiveOption);
    return title.compare(QLatin1String("Lattis"), Qt::CaseInsensitive) == 0
        || named.match(QFileInfo(path).completeBaseName()).hasMatch()
        || (!ownAppImage.isEmpty()
            && QFileInfo(path).canonicalFilePath() == QFileInfo(ownAppImage).canonicalFilePath());
}

void addFlatpaks(QList<App> &out, const InstallLocations &where, const QStringList &icons)
{
    const QSet<QString> installed = Emulators::installedFlatpaks(where.flatpakDirs);
    QSet<QString> seen;
    for (const QString &apps : where.flatpakDirs) {
        const QDir dir(exportsOf(apps) + QStringLiteral("/share/applications"));
        for (const QString &file : dir.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
            // An app's extra entries (org.videolan.VLC-opencda) are not installed apps themselves.
            const QString appId = file.chopped(8);
            if (seen.contains(appId) || !installed.contains(appId) || !Flatpak::validAppId(appId) || isLattis(appId))
                continue;
            ManagerIcon::Entry entry;
            if (!readEntry(dir.filePath(file), &entry))
                continue;
            seen.insert(appId);
            if (!entry.noDisplay)
                out.append(fromFlatpakEntry(appId, entry, icons));
        }
    }
}

void addAppImages(QList<App> &out, const InstallLocations &where, const QList<EmulatorDef> &emulators,
                  const QStringList &icons, const QString &ownAppImage)
{
    QSet<QString> seen;
    const auto add = [&](const QString &path, const ManagerIcon::Entry *entry) {
        const QString canonical = QFileInfo(path).canonicalFilePath();
        if (canonical.isEmpty() || seen.contains(canonical)
            || linuxProgramKind(path) != LinuxProgramKind::AppImage)
            return;
        seen.insert(canonical);
        App app;
        app.kind = App::Kind::AppImage;
        app.id = path;
        app.title = entry && !entry->name.isEmpty() ? entry->name : appImageTitle(QFileInfo(path).fileName());
        if (isOwnAppImage(path, app.title, ownAppImage))
            return;
        if (entry)
            app.icon = ManagerIcon::resolveIcon(entry->icon, icons);
        app.game = (!entry || isGame(*entry)) && !claimedByEmulator(path, emulators, where.home);
        out.append(app);
    };

    for (const QString &dirPath : where.menuDirs) {
        const QDir dir(dirPath);
        for (const QString &file : dir.entryList({QStringLiteral("*.desktop")}, QDir::Files)) {
            ManagerIcon::Entry entry;
            if (!readEntry(dir.filePath(file), &entry) || entry.noDisplay)
                continue;
            if (const QString program = programOf(entry, where.pathDirs); !program.isEmpty())
                add(program, &entry);
        }
    }
    for (const QString &dirPath : where.applicationsDirs) {
        const QDir dir(dirPath);
        for (const QString &file : dir.entryList(QDir::Files))
            add(dir.filePath(file), nullptr);
    }
}
}

QList<App> list(const InstallLocations &where, const QList<EmulatorDef> &emulators, const QString &ownAppImage)
{
    QList<App> out;
    const QStringList icons = iconDirsOf(where);
    addFlatpaks(out, where, icons);
    addAppImages(out, where, emulators, icons, ownAppImage);

    QCollator collator;
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);
    std::stable_sort(out.begin(), out.end(), [&](const App &a, const App &b) {
        return collator.compare(a.title, b.title) < 0;
    });
    return out;
}

App flatpak(const QString &appId, const InstallLocations &where)
{
    if (!Flatpak::validAppId(appId) || !Emulators::installedFlatpaks(where.flatpakDirs).contains(appId))
        return {};
    for (const QString &apps : where.flatpakDirs) {
        ManagerIcon::Entry entry;
        if (readEntry(exportsOf(apps) + QStringLiteral("/share/applications/") + appId + QStringLiteral(".desktop"),
                      &entry))
            return fromFlatpakEntry(appId, entry, iconDirsOf(where));
    }
    return {};
}

QString exportedLauncherId(const QString &path, const QStringList &flatpakDirs)
{
    const QFileInfo info(path);
    const QString appId = info.fileName();
    if (!Flatpak::validAppId(appId) || !info.exists())
        return {};
    const QString folder = QFileInfo(info.absolutePath()).canonicalFilePath();
    const QString target = info.canonicalFilePath();
    for (const QString &apps : flatpakDirs) {
        const QString exported = QFileInfo(exportsOf(apps) + QStringLiteral("/bin")).canonicalFilePath();
        if (!exported.isEmpty() && folder == exported)
            return appId;
        // The file the export links to, as a file dialog that follows links hands it over.
        const QString app = QFileInfo(apps + u'/' + appId).canonicalFilePath();
        if (!app.isEmpty() && target.startsWith(app + u'/')
            && target.endsWith(QStringLiteral("/export/bin/") + appId))
            return appId;
    }
    return {};
}

QString appImageTitle(const QString &fileName)
{
    QString base = fileName;
    if (base.endsWith(QLatin1String(".appimage"), Qt::CaseInsensitive))
        base.chop(9);
    // Names read Name-1.2.3-x86_64: the title ends at the first part that says which build it is.
    static const QRegularExpression build(
        QStringLiteral("[-_ .](v?\\d+(\\.\\d+)+|v\\d+|x86[-_]64|x64|amd64|i[3-6]86|aarch64|arm64|armhf|linux|glibc|"
                       "nightly|continuous|latest)(?=$|[-_ .+])"),
        QRegularExpression::CaseInsensitiveOption);
    if (const QRegularExpressionMatch m = build.match(base); m.hasMatch() && m.capturedStart() > 0)
        base.truncate(m.capturedStart());
    base.replace(u'-', u' ').replace(u'_', u' ');
    const QString title = RomName::fixCase(base.simplified());
    return title.isEmpty() ? fileName : title;
}
}
