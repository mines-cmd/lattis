#include "installerfind.h"
#include "gameprefix.h"
#include "wininstaller.h"
#include "namematch.h"
#include "winlnk.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace InstallerFind {
namespace {
constexpr auto kDirFilter = QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks | QDir::Hidden;

bool excludedFolder(const QString &relative)
{
    static const QRegularExpression skipped(
        QStringLiteral(R"(^(windows|programdata/(package cache|microsoft)|program files( \(x86\))?/)"
                       R"((common files|internet explorer|windows [^/]*|microsoft[^/]*|steam|wine[^/]*))"
                       R"(|users/[^/]+/appdata/(local/(temp|microsoft)|roaming/microsoft))$)"),
        QRegularExpression::CaseInsensitiveOption);
    return skipped.match(relative).hasMatch();
}

// Redistributables are left in the game's own folders, whatever their file is called.
bool inRedistFolder(const QString &exe, const QString &base)
{
    static const QRegularExpression redist(QStringLiteral("redist|^directx$"), QRegularExpression::CaseInsensitiveOption);
    const QStringList parts = QDir(base).relativeFilePath(QFileInfo(exe).absolutePath()).split(u'/', Qt::SkipEmptyParts);
    return std::any_of(parts.cbegin(), parts.cend(), [&](const QString &p) { return redist.match(p).hasMatch(); });
}

void walk(const QString &folder, const QString &relative, bool prune, QSet<QString> &out)
{
    const QDir dir(folder);
    for (const QFileInfo &file : dir.entryInfoList(QDir::Files | QDir::NoSymLinks | QDir::Hidden)) {
        if (file.suffix().compare(u"exe"_s, Qt::CaseInsensitive) == 0)
            out.insert(file.absoluteFilePath());
    }
    for (const QFileInfo &sub : dir.entryInfoList(kDirFilter)) {
        const QString next = relative.isEmpty() ? sub.fileName() : relative + u'/' + sub.fileName();
        if (!prune || !excludedFolder(next))
            walk(sub.absoluteFilePath(), next, prune, out);
    }
}

double nameScore(const QString &title, const QString &name)
{
    const QString a = NameMatch::compactKey(title);
    const QString b = NameMatch::compactKey(name);
    if (a.isEmpty() || b.isEmpty())
        return 0;
    if (std::min(a.size(), b.size()) >= 3 && (a.contains(b) || b.contains(a)))
        return std::max(0.9, NameMatch::similarity(a, b));
    return NameMatch::similarity(a, b);
}

QStringList shortcutFiles(const QString &driveC, const QString &installFolder)
{
    QStringList out;
    const auto addTree = [&](const QString &folder) {
        QDirIterator it(folder, {u"*.lnk"_s}, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext())
            out.append(it.next());
    };
    const auto addFolder = [&](const QString &folder) {
        for (const QFileInfo &f : QDir(folder).entryInfoList({u"*.lnk"_s}, QDir::Files | QDir::Hidden, QDir::Name))
            out.append(f.absoluteFilePath());
    };
    addTree(driveC + u"/ProgramData/Microsoft/Windows/Start Menu"_s);
    const QDir users(driveC + u"/users"_s);
    for (const QString &user : users.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QString home = users.filePath(user);
        addTree(home + u"/AppData/Roaming/Microsoft/Windows/Start Menu"_s);
        addFolder(home + u"/Desktop"_s);
    }
    if (!installFolder.isEmpty())
        addFolder(installFolder);
    return out;
}

bool aboutSomethingElse(const QString &shortcutName)
{
    static const QRegularExpression other(
        QStringLiteral("manual|walkthrough|readme|uninstall|documentation|support|website|guide|changelog|eula|licen[sc]e"),
        QRegularExpression::CaseInsensitiveOption);
    return other.match(shortcutName).hasMatch();
}

QString shortcutTitle(QString name)
{
    name.chop(4);
    static const QRegularExpression verb(QStringLiteral("^(launch|play|run|start)\\s+"), QRegularExpression::CaseInsensitiveOption);
    return name.remove(verb);
}
}

bool excludedName(const QString &fileName)
{
    static const QRegularExpression excluded(
        QStringLiteral("^(unins|uninstall|vcredist|dxsetup|dxwebsetup)|redist|crash"),
        QRegularExpression::CaseInsensitiveOption);
    const QString name = QFileInfo(fileName).fileName();
    return excluded.match(name).hasMatch() || WinInstaller::nameLooksLikeInstaller(name);
}

QString hostPath(const QString &driveC, const QString &windowsPath)
{
    QString path = windowsPath;
    path.replace(u'\\', u'/');
    if (path.size() < 2 || path[1] != u':')
        return {};
    const QChar letter = path[0].toLower();
    QString current;
    if (letter == u'c')
        current = driveC;
    else if (letter == u'z')
        current = u"/"_s;
    else
        current = QFileInfo(QFileInfo(driveC).absolutePath() + u"/dosdevices/"_s + letter + u':').canonicalFilePath();
    if (current.isEmpty())
        return {};
    for (const QString &part : path.mid(2).split(u'/', Qt::SkipEmptyParts)) {
        if (part == u".")
            continue;
        if (part == u"..") {
            current = QFileInfo(current).absolutePath();
            continue;
        }
        const QString direct = QDir(current).filePath(part);
        if (QFileInfo::exists(direct)) {
            current = direct;
            continue;
        }
        const QStringList names = QDir(current).entryList(QDir::AllEntries | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System);
        const auto it = std::find_if(names.cbegin(), names.cend(),
                                     [&](const QString &n) { return n.compare(part, Qt::CaseInsensitive) == 0; });
        if (it == names.cend())
            return {};
        current = QDir(current).filePath(*it);
    }
    return QDir::cleanPath(current);
}

QSet<QString> listPrograms(const QString &prefixFolder, const QString &installFolder)
{
    QSet<QString> out;
    const QString driveC = GamePrefix::driveC(prefixFolder);
    if (QFileInfo(driveC).isDir())
        walk(driveC, {}, true, out);
    if (!installFolder.isEmpty() && QFileInfo(installFolder).isDir()
        && !QDir::cleanPath(installFolder).startsWith(QDir::cleanPath(driveC) + u'/'))
        walk(installFolder, {}, false, out);
    return out;
}

QList<Candidate> candidates(const QString &prefixFolder, const QString &installFolder, const QString &title,
                            const QSet<QString> &before)
{
    const QString driveC = GamePrefix::driveC(prefixFolder);
    const QString windowsFolder = hostPath(driveC, u"C:\\windows"_s);
    QList<Candidate> fromShortcuts;
    QSet<QString> seen;

    const auto keep = [&](const QString &exe) {
        const QFileInfo info(exe);
        return info.isFile() && info.suffix().compare(u"exe"_s, Qt::CaseInsensitive) == 0 && !excludedName(exe)
            && !(!windowsFolder.isEmpty() && exe.startsWith(windowsFolder + u'/'));
    };

    for (const QString &lnk : shortcutFiles(driveC, installFolder)) {
        const WinLnk::Link link = WinLnk::read(lnk);
        if (!link.valid())
            continue;
        const QString exe = hostPath(driveC, link.target);
        if (exe.isEmpty() || !keep(exe))
            continue;
        Candidate c;
        c.exe = exe;
        c.shortcut = true;
        c.arguments = link.arguments;
        c.size = QFileInfo(exe).size();
        if (!link.workingDir.isEmpty()) {
            const QString dir = hostPath(driveC, link.workingDir);
            if (!dir.isEmpty() && QFileInfo(dir).isDir())
                c.startDir = dir;
        }
        const QString name = QFileInfo(lnk).fileName();
        c.score = std::max(nameScore(title, shortcutTitle(name)), nameScore(title, QFileInfo(exe).completeBaseName()));
        if (aboutSomethingElse(name))
            c.score *= 0.1;
        fromShortcuts.append(c);
    }
    std::sort(fromShortcuts.begin(), fromShortcuts.end(), [](const Candidate &a, const Candidate &b) {
        return a.score != b.score ? a.score > b.score : a.exe < b.exe;
    });
    // Several shortcuts may point at one program: the best-named one decides.
    QList<Candidate> unique;
    for (const Candidate &c : std::as_const(fromShortcuts)) {
        if (!seen.contains(c.exe))
            unique.append(c);
        seen.insert(c.exe);
    }
    fromShortcuts = unique;

    QList<Candidate> added;
    for (const QString &exe : listPrograms(prefixFolder, installFolder)) {
        if (before.contains(exe) || seen.contains(exe) || !keep(exe))
            continue;
        const bool inInstall = !installFolder.isEmpty() && exe.startsWith(QDir::cleanPath(installFolder) + u'/');
        if (inRedistFolder(exe, inInstall ? installFolder : driveC))
            continue;
        const QFileInfo info(exe);
        Candidate c;
        c.exe = exe;
        c.size = info.size();
        // A folder named like the game says less than a program named like it.
        c.score = std::max(nameScore(title, info.completeBaseName()), 0.5 * nameScore(title, info.dir().dirName()));
        added.append(c);
    }
    std::sort(added.begin(), added.end(), [](const Candidate &a, const Candidate &b) {
        if (a.score != b.score)
            return a.score > b.score;
        return a.size != b.size ? a.size > b.size : a.exe < b.exe;
    });
    return fromShortcuts + added;
}

QString installDirFor(const QString &exe, const QString &gameFolder, const QString &prefixFolder)
{
    const QString program = QDir::cleanPath(exe);
    const QString own = QFileInfo(program).absolutePath();
    if (const QString folder = QDir::cleanPath(gameFolder); !gameFolder.isEmpty() && program.startsWith(folder + u'/'))
        return folder;
    const QString driveC = QDir::cleanPath(GamePrefix::driveC(prefixFolder));
    if (!program.startsWith(driveC + u'/'))
        return own;
    const QStringList parts = program.mid(driveC.size() + 1).split(u'/', Qt::SkipEmptyParts);
    static const QStringList containers = {u"program files"_s, u"program files (x86)"_s, u"gog games"_s, u"games"_s};
    const qsizetype at = parts.size() > 2 && containers.contains(parts.at(0).toLower()) ? 1 : 0;
    // A program straight in drive_c, or in a container, has no folder of its own to take.
    if (parts.size() < at + 2)
        return own;
    return driveC + u'/' + parts.mid(0, at + 1).join(u'/');
}
}
