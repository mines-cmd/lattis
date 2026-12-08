#include "umu.h"
#include "prefixcheck.h"

#include <QCollator>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>

namespace Umu {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("Umu", text);
}
}

QString gameIdFor(const QString &id)
{
    const QByteArray hash = QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Md5).toHex();
    return QStringLiteral("umu-lattis") + QString::fromLatin1(hash.left(8));
}

QString find(const QString &path)
{
    return QStandardPaths::findExecutable(QStringLiteral("umu-run"), path.split(u':', Qt::SkipEmptyParts));
}

QString missingText()
{
    return tr("umu-launcher isn't installed: umu-run isn't on your PATH. Install the umu-launcher package from your "
              "distribution or from github.com/Open-Wine-Components/umu-launcher, then try again.");
}

QList<Version> versions(const SteamState &steam, const QString &home, const QStringList &systemToolDirs)
{
    QList<Version> out;
    QSet<QString> seen;
    const auto add = [&](const QString &name, const QString &displayName, const QString &path) {
        if (seen.contains(name) || !QFileInfo(path).isDir())
            return;
        seen.insert(name);
        out.append({name, displayName, path});
    };
    const bool steamclient = QFileInfo::exists(home + QStringLiteral("/.steam/sdk64/steamclient.so"));
    if (steam.install.found()) {
        for (const CompatTool &tool : steam.tools()) {
            const bool valve = std::any_of(steam.manifests.cbegin(), steam.manifests.cend(), [&](const SteamManifest &m) {
                return SteamScan::valveToolName(m.app.appId, m.app.name) == tool.name;
            });
            if (valve && !steamclient)
                continue;
            if (const QStringList folders = SteamScan::toolFolders(steam, tool.name); !folders.isEmpty())
                add(tool.name, tool.displayName, folders.first());
        }
    }
    QList<SteamScan::ToolFolder> own = SteamScan::toolsIn(
        QStringList{home + QStringLiteral("/.local/share/Steam/compatibilitytools.d")} + systemToolDirs);
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(own.begin(), own.end(), [&](const SteamScan::ToolFolder &a, const SteamScan::ToolFolder &b) {
        return collator.compare(a.tool.displayName, b.tool.displayName) > 0;
    });
    for (const SteamScan::ToolFolder &t : std::as_const(own))
        add(t.tool.name, t.tool.displayName, t.folder);
    out.append({kLatest, tr("umu's Proton (latest)"), kLatest});
    return out;
}

QString protonPath(const QString &name, const QList<Version> &versions, QString *problem)
{
    if (name.isEmpty() || name == kLatest)
        return kLatest;
    const auto it = std::find_if(versions.cbegin(), versions.cend(), [&](const Version &v) { return v.name == name; });
    if (it != versions.cend())
        return it->path;
    if (QDir::isAbsolutePath(name) && QFileInfo(name).isDir())
        return QDir::cleanPath(name);
    if (problem)
        *problem = tr("The Proton version “%1” isn't there to run with umu-launcher. Pick another.").arg(name);
    return {};
}

Prefix prefixFolder(const QString &chosen, const QString &compatdata, const QString &defaultParent,
                    const QString &title, const QString &home, const QStringList &used)
{
    if (!chosen.isEmpty())
        return {chosen, false};
    if (!compatdata.isEmpty() && QFileInfo(compatdata).isDir())
        return {compatdata, true};
    QString name = PrefixCheck::folderName(title);
    if (name.isEmpty())
        name = QStringLiteral("game");
    const QString parent = defaultParent.isEmpty() ? home + QStringLiteral("/Games/umu") : defaultParent;
    return {PrefixCheck::freeFolder(parent, name, used), true};
}

QString prefixProblem(const QString &folder)
{
    const QFileInfo pfx(folder + QStringLiteral("/pfx"));
    if (!pfx.isSymLink() && !pfx.exists())
        return {};
    if (pfx.isSymLink()) {
        const QString target = pfx.canonicalFilePath();
        if (!target.isEmpty() && target == QFileInfo(folder).canonicalFilePath())
            return {};
    } else if (pfx.isDir()) {
        return {};
    }
    return tr("umu-launcher would replace this prefix's pfx, which isn't a folder or a link to the prefix itself. "
              "Remove or fix it first.");
}

Command build(const Run &run)
{
    Command out;
    if (run.umuRun.isEmpty()) {
        out.problem = missingText();
        return out;
    }
    if (!run.options.problem.isEmpty()) {
        out.problem = run.options.problem;
        return out;
    }
    if (run.exe.isEmpty() || run.prefixFolder.isEmpty() || run.protonPath.isEmpty()) {
        out.problem = tr("The program, the prefix and the Proton version are needed to run with umu-launcher.");
        return out;
    }
    if (const QString problem = prefixProblem(run.prefixFolder); !problem.isEmpty()) {
        out.problem = problem;
        return out;
    }

    out.command.env = {{QStringLiteral("WINEPREFIX"), run.prefixFolder},
                       {QStringLiteral("PROTONPATH"), run.protonPath},
                       {QStringLiteral("GAMEID"), gameIdFor(run.gameId)}};
    if (!run.verb.isEmpty())
        out.command.env.append({QStringLiteral("PROTON_VERB"), run.verb});
    for (const auto &variable : run.options.env) {
        const bool ours = std::any_of(out.command.env.cbegin(), out.command.env.cend(),
                                      [&](const auto &e) { return e.first == variable.first; });
        if (!ours)
            out.command.env.append(variable);
    }
    const QStringList words = run.options.wrapper + QStringList{run.umuRun, run.exe} + run.options.args;
    out.command.program = words.first();
    out.command.arguments = words.mid(1);
    out.startDir = run.startDir.isEmpty() ? QFileInfo(run.exe).absolutePath() : run.startDir;
    return out;
}
}
