#include "uninstall.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QStorageInfo>

namespace Uninstall {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("Uninstall", text);
}

QString real(const QString &path)
{
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

bool below(const QString &path, const QString &folder)
{
    return folder == u'/' ? path != folder : path.startsWith(folder + u'/');
}
}

QString holder(const QString &folder, const Places &places)
{
    const QString f = real(folder);
    for (const auto &[title, path] : places.otherGames) {
        if (const QString p = real(path); p == f || below(p, f))
            return title;
    }
    return {};
}

QString refusal(const QString &folder, const Places &places)
{
    if (folder.isEmpty())
        return tr("It has no folder");
    if (QFileInfo(folder).isSymLink())
        return tr("It's a link to another folder");
    const QString f = real(folder);
    const QString home = real(places.home);
    if (f == u'/')
        return tr("That's the root folder");
    if (f == home)
        return tr("That's your home folder");
    for (const QString &dir : places.userDirs) {
        if (!dir.isEmpty() && real(dir) != home && f == real(dir))
            return tr("That's your %1 folder").arg(QFileInfo(f).fileName());
    }
    if (const QString data = real(places.dataDir); f == data || below(data, f))
        return tr("It holds the launcher's library");
    for (const QString &dir : places.flatpakDirs) {
        if (!QFileInfo(dir).isDir())
            continue;
        const QString flatpak = real(dir);
        // exports/ on its own too, should it lead elsewhere.
        const QString exports = real(dir + QStringLiteral("/exports"));
        if (f == flatpak || below(f, flatpak) || f == exports || below(f, exports))
            return tr("It's one of Flatpak's own folders");
        if (below(flatpak, f))
            return tr("It holds Flatpak's apps");
    }

    QStringList libraries;
    for (const QString &l : places.steamLibraries)
        libraries.append(real(l));
    const QString steamRoot = places.steamRoot.isEmpty() ? QString() : real(places.steamRoot);
    if (!steamRoot.isEmpty() && !libraries.contains(steamRoot))
        libraries.append(steamRoot);
    bool inLibrary = false;
    for (const QString &library : std::as_const(libraries)) {
        if (f == library || below(library, f))
            return library == steamRoot ? tr("It holds Steam") : tr("It holds a Steam library");
        if (!below(f, library))
            continue;
        // A game's or a prefix's folder in steamapps/ (common/<game>, compatdata/<id>); Steam's
        // own folders beside it only in a library of the user's.
        const QStringList parts = QDir(library).relativeFilePath(f).split(u'/');
        if (parts.first() == QLatin1String("steamapps") ? parts.size() < 3 : library == steamRoot)
            return tr("It's one of Steam's own folders");
        inLibrary = true;
    }

    if (const QString title = holder(folder, places); !title.isEmpty())
        return tr("It holds %1's files too").arg(title);
    if (!inLibrary && !below(f, home) && (places.ownPrefix.isEmpty() || f != real(places.ownPrefix)))
        return tr("It's outside your home folder and Steam's libraries");
    return {};
}

bool systemTrash(const QString &path, QString *error)
{
    // LATTIS_NO_TRASH stands in for a drive without a trash, which a scratch folder can't be on.
    if (qEnvironmentVariableIsSet("LATTIS_NO_TRASH")) {
        *error = tr("There's no trash there");
        return false;
    }
    QFile file(path);
    if (file.moveToTrash())
        return true;
    *error = file.errorString();
    return false;
}

bool systemCanTrash(const QString &path)
{
    const QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
        return true;
    if (qEnvironmentVariableIsSet("LATTIS_NO_TRASH"))
        return false;
    // The trash in the data folder's file system takes anything there; on another one it needs a trash folder at
    // that file system's root, which Qt makes when it can write there.
    QString anchor = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    while (!anchor.isEmpty() && !QFileInfo::exists(anchor) && anchor != u'/')
        anchor = QFileInfo(anchor).absolutePath();
    const QStorageInfo mount(info.absolutePath());
    if (!mount.isValid())
        return false;
    return mount == QStorageInfo(anchor) || QFileInfo(mount.rootPath()).isWritable();
}

Removal remove(const QString &folder, bool permanent, const Trash &trash)
{
    const QFileInfo info(folder);
    if (!info.exists() && !info.isSymLink())
        return {};
    if (!QFileInfo(info.absolutePath()).isWritable())
        return {tr("%1 can't be moved: its parent folder is read-only").arg(folder)};
    QString why;
    if (trash(folder, &why))
        return {};
    if (!permanent)
        return {why, true};
    if (info.isFile() || info.isSymLink() ? !QFile::remove(folder) : !QDir(folder).removeRecursively())
        return {tr("Could not delete all of %1").arg(folder)};
    return {};
}
}
