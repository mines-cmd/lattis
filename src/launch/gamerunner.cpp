#include "gamerunner.h"
#include "applog.h"
#include "crashreport.h"
#include "detachedprocess.h"
#include "emulators.h"
#include "flatpakid.h"
#include "flatpakinstall.h"
#include "gameid.h"
#include "gamelogs.h"
#include "gameprefix.h"
#include "heroicscan.h"
#include "apppaths.h"
#include "launchcommand.h"
#include "redact.h"
#include "umu.h"
#include "wininstaller.h"
#include "installerfind.h"
#include "library.h"
#include "paths.h"
#include "problems.h"
#include "steamshortcuts.h"
#include "tomlpatch.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QMimeDatabase>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

#include <cerrno>
#include <cstring>
#include <signal.h>
#include <utility>

Q_LOGGING_CATEGORY(lcLaunch, "lattis.launch")

namespace {
QStringList lastLines(const QString &path, int count)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const qint64 tail = 16 * 1024;
    if (file.size() > tail)
        file.seek(file.size() - tail);
    QStringList lines = QString::fromLocal8Bit(file.readAll()).split(u'\n', Qt::SkipEmptyParts);
    return lines.mid(qMax(0, int(lines.size()) - count));
}

QString orList(const QStringList &names)
{
    if (names.size() < 2)
        return names.join(QString());
    return names.mid(0, names.size() - 1).join(QStringLiteral(", ")) + GameRunner::tr(" or ") + names.last();
}

QString missingRom(const Game &game)
{
    return game.romKey ? GameRunner::tr("%1's ROM file isn't found").arg(game.title)
                       : GameRunner::tr("%1's ROM isn't in the ROM folders").arg(game.title);
}

QString missingProgram(const Game &game)
{
    if (!game.flatpak.isEmpty())
        return GameRunner::tr("%1 isn't installed").arg(game.title);
    return game.uninstalled ? GameRunner::tr("%1 isn't installed; locate its program to play it").arg(game.title)
                            : GameRunner::tr("%1's program isn't found; locate it to play it").arg(game.title);
}

// umu says "Running '…" right before it hands over to Proton: before it, a failure is umu's; after, the program's.
bool umuRanIt(const QString &logPath)
{
    QFile log(logPath);
    return log.open(QIODevice::ReadOnly) && log.read(64 * 1024).contains("Running '");
}

// Offline with no runtime yet: umu stops at once and says why.
bool umuHadNoInternet(const QString &logPath)
{
    return lastLines(logPath, 40).join(u'\n').contains(u"An internet connection is required");
}

QVariantMap openLogAction(const QString &path)
{
    return {{QStringLiteral("kind"), QStringLiteral("openLog")}, {QStringLiteral("path"), path}};
}

QVariantMap refusal(const QString &title, const QString &error, const QString &launch = {})
{
    return {{QStringLiteral("title"), title}, {QStringLiteral("error"), error}, {QStringLiteral("launch"), launch}};
}

// TOML has no default handler of its own; xdg-open falls back to text/plain's, and so does this.
QString defaultDesktopFile(const QString &path, const QStringList &env)
{
    const QMimeType mime = QMimeDatabase().mimeTypeForFile(path);
    for (const QString &type : QStringList{mime.name()} + mime.allAncestors()) {
        QProcess query;
        query.setEnvironment(env);
        query.start(QStringLiteral("xdg-mime"), {QStringLiteral("query"), QStringLiteral("default"), type});
        if (!query.waitForFinished(2000)) {
            query.kill();
            return {};
        }
        const QString id = QString::fromLocal8Bit(query.readAllStandardOutput()).trimmed();
        if (!id.isEmpty())
            return QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id);
    }
    return {};
}

QStringList terminalEntryCommand(const QString &desktopFile, const QString &path)
{
    QFile file(desktopFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    bool inEntry = false;
    bool terminal = false;
    QString exec;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(u'[')) {
            inEntry = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        const qsizetype eq = line.indexOf(u'=');
        if (!inEntry || eq < 0)
            continue;
        const QString key = line.left(eq).trimmed();
        if (key == QLatin1String("Exec"))
            exec = line.mid(eq + 1).trimmed();
        else if (key == QLatin1String("Terminal"))
            terminal = line.mid(eq + 1).trimmed() == QLatin1String("true");
    }
    if (!terminal || exec.isEmpty())
        return {};
    QStringList command;
    bool placed = false;
    for (QString arg : QProcess::splitCommand(exec)) {
        if (arg == QLatin1String("%f") || arg == QLatin1String("%F") || arg == QLatin1String("%u")
            || arg == QLatin1String("%U")) {
            command << path;
            placed = true;
        } else if (arg.size() == 2 && arg.front() == u'%' && arg.back() != u'%') {
            continue;
        } else {
            command << arg.replace(QLatin1String("%%"), QLatin1String("%"));
        }
    }
    if (command.isEmpty())
        return {};
    if (!placed)
        command << path;
    return command;
}

bool startInTerminal(const QStringList &command, const QStringList &env)
{
    QList<std::pair<QString, QStringList>> terminals = {{QStringLiteral("xdg-terminal-exec"), {}}};
    if (const QString own = qEnvironmentVariable("TERMINAL"); !own.isEmpty())
        terminals.append({own, {QStringLiteral("-e")}});
    terminals += {
        {QStringLiteral("kitty"), {}},
        {QStringLiteral("foot"), {}},
        {QStringLiteral("alacritty"), {QStringLiteral("-e")}},
        {QStringLiteral("wezterm"), {QStringLiteral("start"), QStringLiteral("--")}},
        {QStringLiteral("ghostty"), {QStringLiteral("-e")}},
        {QStringLiteral("konsole"), {QStringLiteral("-e")}},
        {QStringLiteral("gnome-terminal"), {QStringLiteral("--")}},
        {QStringLiteral("xterm"), {QStringLiteral("-e")}},
    };
    for (const auto &[name, before] : std::as_const(terminals)) {
        const QString program = QStandardPaths::findExecutable(name);
        if (program.isEmpty())
            continue;
        QProcess process;
        process.setProgram(program);
        process.setArguments(before + command);
        process.setEnvironment(env);
        process.setWorkingDirectory(QDir::homePath());
        if (process.startDetached()) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("opening in %1: %2").arg(name, command.join(u' '));
            return true;
        }
    }
    return false;
}
}

GameRunner::SteamRef GameRunner::steamRefOf(const Game &game)
{
    if (game.platform == kSteamPlatform) {
        if (const qint64 appId = GameId::steamAppId(game.id); appId > 0)
            return {quint64(appId), quint64(appId), false};
    } else if (game.platform == kProtonPlatform && game.shortcut != 0) {
        return {SteamShortcuts::gameId(game.shortcut), game.shortcut, true};
    }
    return {};
}

QStringList GameRunner::steamCommand(SteamInstall::Kind kind)
{
    if (kind == SteamInstall::Kind::Flatpak)
        return {QStringLiteral("flatpak"), QStringLiteral("run"), QStringLiteral("com.valvesoftware.Steam")};
    const QString steam = QStandardPaths::findExecutable(QStringLiteral("steam"));
    return steam.isEmpty() ? QStringList() : QStringList{steam};
}

QString GameRunner::runSteam(const QStringList &args, bool raiseWindow)
{
    QStringList command = m_steamProgram;
    if (command.isEmpty()) {
        const SteamInstall &install = m_library->store().snapshot().steam.install;
        if (!install.found())
            return tr("Steam isn't found");
        command = steamCommand(install.kind);
        if (command.isEmpty())
            return tr("Steam's steam command isn't on your PATH");
    }
    const QString log = launchLogDir() + u'/' + GameLogs::kSteamLog;
    QDir().mkpath(launchLogDir());
    // Before this command holds it open.
    GameLogs::trim(log);
    QProcess process;
    process.setProcessEnvironment(childEnvironment());
    process.setProgram(command.first());
    process.setArguments(command.mid(1) + args);
    process.setWorkingDirectory(QDir::homePath());
    process.setStandardOutputFile(log, QIODevice::Append);
    process.setStandardErrorFile(log, QIODevice::Append);
    qCInfo(lcLaunch).noquote() << QStringLiteral("handing %1 to Steam: %2").arg(args.last(), (command + args).join(u' '));
    if (!process.startDetached()) {
        qCWarning(lcLaunch).noquote() << QStringLiteral("could not start %1: %2").arg(command.first(), process.errorString());
        return tr("Could not start Steam: %1").arg(process.errorString());
    }
    // A running Steam can't take focus on Wayland without an activation token, which a
    // detached steam:// handoff doesn't carry; Hyprland can be asked to focus it directly.
    if (raiseWindow && qEnvironmentVariableIsSet("HYPRLAND_INSTANCE_SIGNATURE")) {
        QTimer::singleShot(500, this, [this] {
            // Current Hyprland takes Lua here; older versions take the legacy dispatcher and
            // answer the Lua form with an error, and the other way round.
            auto *lua = new QProcess(this);
            connect(lua, &QProcess::finished, this, [lua](int code) {
                const bool failed = code != 0 || lua->readAllStandardOutput().contains("rror");
                lua->deleteLater();
                if (failed) {
                    QProcess legacy;
                    legacy.setProgram(QStringLiteral("hyprctl"));
                    legacy.setArguments({QStringLiteral("dispatch"), QStringLiteral("focuswindow"),
                                         QStringLiteral("class:^steam$")});
                    legacy.setProcessEnvironment(childEnvironment());
                    legacy.startDetached();
                }
            });
            lua->setProcessEnvironment(childEnvironment());
            lua->start(QStringLiteral("hyprctl"),
                       {QStringLiteral("dispatch"),
                        QStringLiteral("hl.dsp.focus({ window = \"class:^steam$\" })")});
        });
    }
    return {};
}

QString GameRunner::uninstall(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    const SteamRef steam = game ? steamRefOf(*game) : SteamRef();
    if (!steam || steam.shortcut)
        return {};
    if (const QString inside = runningInside(gameId); !inside.isEmpty())
        return tr("%1 is running; close it first").arg(inside);
    if (!game->installed && game->update != GameUpdate::Downloading && game->update != GameUpdate::Paused)
        return tr("%1 isn't installed").arg(game->title);
    return runSteam({QStringLiteral("steam://uninstall/%1").arg(steam.runId)});
}

QString GameRunner::openSteamProperties(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    const SteamRef steam = game ? steamRefOf(*game) : SteamRef();
    if (!steam || steam.shortcut)
        return {};
    return runSteam({QStringLiteral("steam://gameproperties/%1").arg(steam.runId)});
}

QString GameRunner::update(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    if (game && game->platform == kEpicPlatform)
        return updateEpic(*game);
    const SteamRef steam = game ? steamRefOf(*game) : SteamRef();
    if (!steam || steam.shortcut || game->update == GameUpdate::None)
        return {};
    // Steam ignores steam://update/<id>, steam://install/<id> on an installed game, and has no URL
    // that starts an update short of steam://validate, so Waiting opens the game's page, where
    // Steam's own Update button is.
    return runSteam({game->update == GameUpdate::Waiting
                         ? QStringLiteral("steam://nav/games/details/%1").arg(steam.runId)
                         : QStringLiteral("steam://open/downloads")},
                    true);
}

// Errors go out as `message`: the chip and the menu have no other way to show one.
QString GameRunner::updateEpic(const Game &game)
{
    if (!game.installed || game.update != GameUpdate::Waiting)
        return {};
    const QString appName = m_library->epicAppName(game.id);
    if (appName.isEmpty())
        return {};
    const QString failed = tr("Couldn't update %1").arg(game.title);
    if (legendaryProgram().isEmpty()) {
        emit message(tr("Heroic's Legendary isn't found; update %1 in Heroic").arg(game.title), failed);
        return {};
    }
    if (const QString running = runningManagerFor(game.id); !running.isEmpty()) {
        emit message(tr("%1 is running; close it first").arg(running), failed);
        return {};
    }
    if (running().contains(game.id)) {
        emit message(tr("%1 is running; close it first").arg(game.title), failed);
        return {};
    }
    qCInfo(lcLaunch).noquote() << QStringLiteral("updating %1").arg(game.id);
    if (const QString error = m_legendaryJobs.enqueue(LegendaryJobs::Kind::Update, appName); !error.isEmpty())
        emit message(error, failed);
    return {};
}

QStringList GameRunner::epicJobTitles() const
{
    QStringList titles;
    for (const QVariant &v : m_legendaryJobs.jobs()) {
        const QVariantMap job = v.toMap();
        const QString state = job.value(QStringLiteral("state")).toString();
        if (state == QLatin1String("running") || state == QLatin1String("queued"))
            titles.append(epicTitle(job.value(QStringLiteral("appName")).toString()));
    }
    return titles;
}

QStringList GameRunner::uninstallTitles() const
{
    QStringList titles = m_flatpakUninstalling.values();
    for (const QString &appName : m_legendaryJobs.uninstalling())
        titles.append(epicTitle(appName));
    return titles;
}

QString GameRunner::verifyEpic(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    const QString appName = m_library->epicAppName(gameId);
    if (!game || appName.isEmpty())
        return tr("Heroic isn't found");
    if (!game->installed)
        return tr("%1 isn't installed").arg(game->title);
    if (legendaryProgram().isEmpty())
        return tr("Heroic's Legendary isn't found; verify %1 in Heroic").arg(game->title);
    if (m_library->readOnly())
        return tr("The library is read-only; nothing was verified");
    if (running().contains(gameId))
        return tr("%1 is running; close it first").arg(game->title);
    qCInfo(lcLaunch).noquote() << QStringLiteral("verifying %1").arg(gameId);
    return m_legendaryJobs.enqueue(LegendaryJobs::Kind::Repair, appName);
}

QVariantMap GameRunner::epicJob(const QString &gameId) const
{
    return m_legendaryJobs.job(m_library->epicAppName(gameId));
}

QString GameRunner::installFolder() const
{
    const QString chosen = m_library->epicInstallFolder();
    if (!chosen.isEmpty())
        return chosen;
    return EpicInstall::defaultFolder(m_library->store().snapshot().heroic.install.root);
}

QVariantMap GameRunner::installPlan(const QString &appName, const EpicInstallInfo *info,
                                    const QString &sizeState) const
{
    return {{QStringLiteral("appName"), appName},
            {QStringLiteral("folder"), installFolder()},
            {QStringLiteral("gameFolder"), EpicInstall::gameFolder(m_library->store().snapshot().heroic.install.root, appName)},
            {QStringLiteral("sizeState"), sizeState},
            {QStringLiteral("downloadSize"), info ? double(info->downloadSize) : -1.0},
            {QStringLiteral("diskSize"), info ? double(info->diskSize) : -1.0},
            {QStringLiteral("platform"), info ? EpicInstall::platformFor(*info) : QStringLiteral("Windows")}};
}

QVariantMap GameRunner::epicInstallPlan(const QString &gameId)
{
    const QString appName = m_library->epicAppName(gameId);
    if (appName.isEmpty())
        return {};
    std::optional<EpicInstallInfo> info;
    if (const auto it = m_epicInfo.constFind(appName); it != m_epicInfo.cend())
        info = it.value();
    else
        info = EpicInstall::cachedInfo(m_library->store().snapshot().heroic.install.root, appName);
    if (info && !info->platform.isEmpty() && info->platform != EpicInstall::platformFor(*info))
        info.reset();
    if (info)
        return installPlan(appName, &*info, QStringLiteral("known"));
    if (legendaryProgram().isEmpty())
        return installPlan(appName, nullptr, QStringLiteral("unknown"));
    m_legendaryJobs.queryInfo(appName);
    return installPlan(appName, nullptr, QStringLiteral("checking"));
}

void GameRunner::onInfoReady(const QString &appName, const QByteArray &json, const QString &error)
{
    std::optional<EpicInstallInfo> info;
    if (error.isEmpty())
        info = EpicInstall::parseInfo(json);
    if (!error.isEmpty())
        qCWarning(lcLaunch).noquote()
            << QStringLiteral("legendary info %1 failed: %2").arg(appName, Redact::text(error));
    if (info)
        m_epicInfo.insert(appName, *info);
    emit epicInstallInfo(appName, installPlan(appName, info ? &*info : nullptr,
                                              info ? QStringLiteral("known") : QStringLiteral("unknown")));
}

double GameRunner::freeSpace(const QString &folder) const
{
    // A screenshot's way to show "not enough space" without a full drive.
    if (const QByteArray fake = qgetenv("LATTIS_FREE_SPACE"); !fake.isEmpty())
        return fake.toDouble();
    return double(EpicInstall::freeSpace(folder));
}

QString GameRunner::sizeText(double bytes) const
{
    return QLocale().formattedDataSize(qint64(bytes), 1, QLocale::DataSizeTraditionalFormat);
}

QVariantMap GameRunner::epicInstallWine(const QString &gameId) const
{
    QVariantMap out = m_library->epicInstallWine(gameId);
    if (out.isEmpty())
        return out;
    QString name = m_library->game(gameId) ? m_library->game(gameId)->title : QString();
    name.remove(QRegularExpression(QStringLiteral(R"([/\\:*?"<>|])")));
    name = name.trimmed();
    if (name.isEmpty())
        name = m_library->epicAppName(gameId);
    out.insert(QStringLiteral("prefix"), out.take(QStringLiteral("prefixDir")).toString() + u'/' + name);
    return out;
}

QString GameRunner::installEpic(const QString &gameId, const QString &folder, const QVariantMap &wine,
                                bool ownPrefix, const QString &prefix)
{
    const Game *game = m_library->game(gameId);
    const QString appName = m_library->epicAppName(gameId);
    if (!game || appName.isEmpty())
        return tr("Heroic isn't found");
    if (game->installed)
        return tr("%1 is installed already").arg(game->title);
    if (folder.trimmed().isEmpty())
        return tr("Choose a folder to install into");
    if (legendaryProgram().isEmpty())
        return tr("Heroic's Legendary isn't found; install %1 in Heroic").arg(game->title);
    if (m_library->readOnly())
        return tr("The library is read-only; nothing was installed");

    std::optional<EpicInstallInfo> info;
    if (const auto it = m_epicInfo.constFind(appName); it != m_epicInfo.cend())
        info = it.value();
    else
        info = EpicInstall::cachedInfo(m_library->store().snapshot().heroic.install.root, appName);
    const QString platform = info ? EpicInstall::platformFor(*info) : QStringLiteral("Windows");

    if (platform == QLatin1String("Windows") && (!wine.isEmpty() || ownPrefix)) {
        const QString own = !ownPrefix        ? QString()
                          : !prefix.isEmpty() ? prefix
                                              : epicInstallWine(gameId).value(QStringLiteral("prefix")).toString();
        if (const QString error = m_library->setEpicInstallSettings(gameId, wine, own); !error.isEmpty())
            return error;
    }

    const QString expanded = Paths::expandHome(folder.trimmed(), QDir::homePath());
    qCInfo(lcLaunch).noquote() << QStringLiteral("installing %1 into %2").arg(game->id, expanded);
    if (const QString error = m_legendaryJobs.enqueue(LegendaryJobs::Kind::Install, appName,
                                                      EpicInstall::installArgs(expanded, platform));
        !error.isEmpty())
        return error;
    if (folder.trimmed() != installFolder())
        m_library->setHeroicValue(QStringLiteral("epic_install_folder"), folder.trimmed());
    if (const QString bin = wine.value(QStringLiteral("bin")).toString();
        platform == QLatin1String("Windows") && !bin.isEmpty() && bin != m_library->epicInstallWine())
        m_library->setHeroicValue(QStringLiteral("epic_install_wine"), bin);
    return {};
}

QVariantMap GameRunner::uninstallProton(const QString &gameId, bool files, bool prefix, bool shortcut,
                                        const QString &action, bool permanent, const QString &shownPrefix)
{
    if (running().contains(gameId)) {
        const Game *game = m_library->game(gameId);
        return {{QStringLiteral("error"), tr("%1 is running; close it first").arg(game ? game->title : gameId)}};
    }
    if (const QString inside = runningInside(gameId); !inside.isEmpty())
        return {{QStringLiteral("error"), tr("%1 is running; close it first").arg(inside)}};
    // Steam may have started it without us.
    if (const QString busy = prefix ? prefixBusy(gameId) : QString(); !busy.isEmpty())
        return {{QStringLiteral("error"), busy}};
    return m_library->uninstallProtonGame(gameId, files, prefix, shortcut, action, permanent, shownPrefix);
}

QVariantMap GameRunner::uninstallRom(const QString &gameId, bool permanent, bool alsoRemove)
{
    if (running().contains(gameId)) {
        const Game *game = m_library->game(gameId);
        return {{QStringLiteral("error"), tr("%1 is running; close it first").arg(game ? game->title : gameId)}};
    }
    return m_library->uninstallRomGame(gameId, permanent, alsoRemove);
}

QString GameRunner::uninstallFlatpak(const QString &gameId, const QString &action)
{
    const Game *game = m_library->game(gameId);
    if (!game || !Flatpak::validAppId(game->flatpak))
        return tr("Only a Flatpak game is uninstalled this way");
    if (action != QLatin1String("keep") && action != QLatin1String("hide") && action != QLatin1String("remove"))
        return tr("Unknown action: %1").arg(action);
    if (running().contains(gameId))
        return tr("%1 is running; close it first").arg(game->title);
    if (const QString manager = runningManagerFor(gameId); !manager.isEmpty())
        return tr("%1 is running; close it first").arg(manager);
    if (m_flatpakUninstalling.contains(gameId))
        return tr("%1 is being uninstalled").arg(game->title);
    if (m_library->readOnly())
        return tr("The library is read-only; nothing was deleted");
    if (m_library->flatpakScope(game->flatpak) != QLatin1String("user"))
        return tr("%1 isn't installed for your user alone; remove it in your software center").arg(game->title);
    const QString flatpak = FlatpakInstall::program();
    if (flatpak.isEmpty())
        return tr("The flatpak command isn't found");

    auto *job = new FlatpakJob(flatpak, {FlatpakInstall::uninstallStep(game->flatpak)},
                               programEnvironment(QProcess::systemEnvironment()), this);
    m_flatpakUninstalling.insert(gameId, game->title);
    qCInfo(lcLaunch).noquote() << QStringLiteral("uninstalling %1: the Flatpak %2").arg(gameId, game->flatpak);
    connect(job, &FlatpakJob::finished, this, [this, job, gameId, action](const FlatpakJob::Result &result) {
        job->deleteLater();
        m_flatpakUninstalling.remove(gameId);
        const QString error = result.ok ? m_library->finishFlatpakUninstall(gameId, action) : result.error;
        if (!error.isEmpty())
            qCWarning(lcLaunch).noquote() << QStringLiteral("%1: not uninstalled: %2").arg(gameId, error);
        emit flatpakUninstalled(gameId, error);
    });
    // Queued, so a program that can't start doesn't answer before the caller knows it was asked.
    QMetaObject::invokeMethod(job, &FlatpakJob::start, Qt::QueuedConnection);
    return {};
}

QVariantMap GameRunner::removeModManager(const QString &id, bool files, bool prefix, bool shortcut,
                                         bool permanent)
{
    if (runningManagers().contains(id)) {
        return {{QStringLiteral("error"),
                 tr("%1 is running; close it first").arg(runningTitle(ModManagers::kKeyPrefix + id))}};
    }
    return m_library->uninstallModManager(id, files, prefix, shortcut, permanent);
}

QString GameRunner::closeSteamAndApply()
{
    return closeSteamThen({});
}

QString GameRunner::restartSteamAndLaunch(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    // Before Steam is closed too: launch() has the refusal.
    if (!game || !steamRefOf(*game) || !game->installed || game->update != GameUpdate::None
        || m_steamSessions.contains(gameId) || m_library->prefixBatch()->running())
        return launch(gameId);
    // Before Steam is closed for a game that then couldn't start.
    if (game->platform == kProtonPlatform) {
        if (const QString error = m_library->store().preparePrefix(gameId); !error.isEmpty())
            return error;
    }
    return closeSteamThen(gameId);
}

QString GameRunner::prefixBusy(const QString &gameId) const
{
    const QString name = prefixRunner(gameId).first;
    return name.isEmpty() ? QString() : tr("%1 is running; close it first").arg(name);
}

std::pair<QString, GameRunner::InPrefix> GameRunner::prefixRunner(const QString &gameId) const
{
    const Game *game = m_library->gameIncludingHidden(gameId);
    if (!game)
        return {};
    // Steam may have started it without us.
    const auto runs = [this](const QString &key, quint32 shortcut) {
        return running().contains(key) || (shortcut != 0 && SteamLocate::gamePid(shortcut, m_procDir) > 0);
    };
    if (runs(gameId, game->shortcut))
        return {game->title, InPrefix::Game};
    for (const ModManager &manager : m_library->prefixManagers(gameId)) {
        if (runs(ModManagers::kKeyPrefix + manager.id, manager.shortcut))
            return {manager.name, InPrefix::ModManager};
    }
    if (const QString program = runningProgramFor(gameId, m_library->protonPrefix(gameId)); !program.isEmpty())
        return {program, InPrefix::Program};
    return {};
}

QString GameRunner::runningProgramFor(const QString &gameId, const QString &folder) const
{
    for (const Session &session : m_sessions) {
        // Games can share a prefix folder.
        if (!session.programIn.isEmpty()
            && (session.programIn == gameId || (!folder.isEmpty() && session.prefixFolder == folder)))
            return session.emulatorName;
    }
    return {};
}

QString GameRunner::runningInside(const QString &gameId) const
{
    const QString manager = runningManagerFor(gameId);
    return manager.isEmpty() ? runningProgramFor(gameId, m_library->protonPrefix(gameId)) : manager;
}

void GameRunner::noteWaitingForProgram(const QString &gameId, const QString &folder)
{
    // Proton starts a game only once everything else in its prefix has closed.
    if (const QString program = runningProgramFor(gameId, folder); !program.isEmpty()) {
        m_waiting.insert(gameId, folder);
        emit runningChanged();
        emit message(tr("%1 starts once %2 closes").arg(runningTitle(gameId), program), {});
    }
}

QVariantMap GameRunner::waiting() const
{
    QVariantMap out;
    for (auto it = m_waiting.cbegin(); it != m_waiting.cend(); ++it)
        out.insert(it.key(), runningProgramFor(it.key(), it.value()));
    return out;
}

// Or a program started later would count as waited for.
void GameRunner::dropEndedWaits()
{
    const QStringList ids = running();
    m_waiting.removeIf([&](const auto &it) {
        return !ids.contains(it.key()) || runningProgramFor(it.key(), it.value()).isEmpty();
    });
}

QVariantList GameRunner::programsIn(const QString &gameId) const
{
    const QString folder = m_library->protonPrefix(gameId);
    QVariantList out;
    for (auto it = m_sessions.cbegin(); it != m_sessions.cend(); ++it) {
        if (it.key().startsWith(PrefixRun::kKeyPrefix)
            && (it->programIn == gameId || (!folder.isEmpty() && it->prefixFolder == folder)))
            out.append(QVariantMap{{QStringLiteral("id"), it.key()}, {QStringLiteral("name"), it->emulatorName}});
    }
    return out;
}

PrefixRun::Target GameRunner::prefixTarget(const Game &game) const
{
    const LibraryStore &store = m_library->store();
    const LibrarySnapshot &snapshot = store.snapshot();
    const QString home = store.installLocations().home;
    return PrefixRun::target(game, snapshot.content.games.value(game.id), snapshot.steam,
                             Umu::versions(snapshot.steam, home), home);
}

bool GameRunner::offersPrefixRun(const QString &gameId) const
{
    const Game *game = m_library->game(gameId);
    return game && PrefixRun::listed(*game, m_library->store().snapshot().steam);
}

QVariantMap GameRunner::prefixRunPlan(const QString &gameId) const
{
    const Game *game = m_library->game(gameId);
    if (!game || !offersPrefixRun(gameId))
        return {};
    const QString title = tr("Couldn't run a program in %1's prefix").arg(game->title);
    if (m_library->movingPrefixes())
        return refusal(title, tr("A prefix is being moved; try again once it's done"));
    if (Umu::find(qEnvironmentVariable("PATH")).isEmpty())
        return refusal(tr("Couldn't run a program: umu-launcher isn't installed"), Umu::missingText());
    if (const PrefixRun::Target target = prefixTarget(*game); !target.ok()) {
        return refusal(title, target.problemText,
                       target.problem == PrefixRun::Problem::MissingPrefix ? gameId : QString());
    }
    QString folder = game->installDir.isEmpty() && !game->exe.isEmpty() ? QFileInfo(game->exe).absolutePath()
                                                                        : game->installDir;
    if (folder.isEmpty() || !QFileInfo(folder).isDir())
        folder = m_library->store().installLocations().home;
    return {{QStringLiteral("folder"), QUrl::fromLocalFile(folder)},
            {QStringLiteral("program"), qEnvironmentVariable("LATTIS_PREFIX_PROGRAM")}};
}

QVariantMap GameRunner::runInPrefix(const QString &gameId, const QString &program)
{
    // Asked again: the file dialog was open for as long as the user liked.
    if (const QVariantMap plan = prefixRunPlan(gameId); plan.isEmpty() || plan.contains(QStringLiteral("error")))
        return plan;
    const Game *game = m_library->game(gameId);
    const QString path = Paths::expandHome(program, QDir::homePath());
    const QFileInfo file(path);
    const QString title = tr("Couldn't run %1").arg(file.fileName());
    if (!file.isFile())
        return refusal(title, tr("%1 isn't there").arg(program));
    const PrefixRun::Target target = prefixTarget(*game);
    const Umu::Command command =
        PrefixRun::command(target, Umu::find(qEnvironmentVariable("PATH")), file.absoluteFilePath());
    if (!command.ok())
        return refusal(title, command.problem);

    const QString key = PrefixRun::kKeyPrefix + QString::number(++m_programCount);
    Session session;
    session.emulatorName = file.fileName();
    session.logPath = QStringLiteral("%1/%2.log").arg(launchLogDir(), key);
    session.umu = true;
    session.programIn = gameId;
    session.prefixFolder = target.prefixFolder;
    session.process = new DetachedProcess(this);
    qCInfo(lcLaunch).noquote() << QStringLiteral("running %1 in %2's prefix: %3")
                                      .arg(session.emulatorName, gameId, Redact::text(command.command.toString()));
    if (const QString error = startLogged(session.process, command.command, command.startDir, session.logPath);
        !error.isEmpty()) {
        delete session.process;
        return refusal(title, error);
    }
    session.timer.start();
    connect(session.process, &DetachedProcess::finished, this,
            [this, key](int exitCode, bool crashed) { onProgramFinished(key, exitCode, crashed); });
    joinPrefix(gameId, target.prefixFolder);
    m_sessions.insert(key, session);
    m_umuPoll.start();
    emit runningChanged();
    return {{QStringLiteral("id"), key}, {QStringLiteral("program"), session.emulatorName}};
}

void GameRunner::joinPrefix(const QString &gameId, const QString &folder)
{
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        // Games alone: a manager's session has no play time to guard.
        if (it->umu && it->programIn.isEmpty() && !it.key().startsWith(ModManagers::kKeyPrefix)
            && (it.key() == gameId || it->prefixFolder == folder))
            it->joined = true;
    }
}

void GameRunner::onProgramFinished(const QString &key, int exitCode, bool crashed)
{
    const Session session = m_sessions.take(key);
    session.process->deleteLater();
    if (session.starting)
        emit startingChanged();
    const QString &name = session.emulatorName;
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("%1 (%2) %3 %4 after %5 s")
               .arg(name, key, crashed ? QStringLiteral("was ended by signal") : QStringLiteral("exited with code"))
               .arg(exitCode)
               .arg(session.timer.elapsed() / 1000);

    const bool failed = crashed || exitCode != 0;
    QString text, details, kind;
    QVariantMap action;
    if (session.forceClosed) {
        // The user asked for it: the toast just goes.
    } else if (failed && !umuRanIt(session.logPath)) {
        kind = QStringLiteral("error");
        if (umuHadNoInternet(session.logPath)) {
            text = tr("Couldn't run %1: umu has no internet").arg(name);
            details = tr("umu-launcher has to download Proton and its runtime the first time it runs, and it can't "
                         "reach the internet. Connect, then run the program again. Once they are downloaded it also "
                         "works offline.");
        } else {
            for (const QString &line : lastLines(session.logPath, 20))
                qCWarning(lcLaunch).noquote() << QStringLiteral("%1: %2").arg(name, Redact::text(line));
            text = tr("Couldn't run %1").arg(name);
            details = tr("umu-launcher closed before running it");
            action = openLogAction(session.logPath);
        }
    } else if (failed) {
        // The program's own code, which says little: msiexec's 1603 arrives as 67.
        text = crashed ? tr("%1 was ended by signal %2").arg(name).arg(exitCode)
                       : tr("%1 finished with code %2").arg(name).arg(exitCode);
        action = openLogAction(session.logPath);
    } else {
        text = tr("%1 finished").arg(name);
        kind = QStringLiteral("success");
    }
    emit runningChanged();
    emit programEnded(key, text, details, kind, action);
}

QString GameRunner::prefixUnavailable(const QString &gameId) const
{
    return m_library->store().prefixUnavailable(gameId);
}

QString GameRunner::steamGameRunning() const
{
    if (!m_steamSessions.isEmpty())
        return runningTitle(m_steamSessions.constBegin().key());
    const quint64 appId = SteamLocate::runningGame(m_procDir);
    if (appId == 0)
        return {};
    for (const Game &game : m_library->allGames()) {
        if (steamRefOf(game).reaperId == appId)
            return game.title;
    }
    return tr("A Steam game");
}

QString GameRunner::closeSteamForMove()
{
    if (m_steamClosing)
        return tr("Steam is already closing; try again once it has");
    if (const QString game = steamGameRunning(); !game.isEmpty())
        return tr("%1 is running; close it first").arg(game);
    if (!steamRunning()) {
        QTimer::singleShot(0, this, &GameRunner::steamClosedForMove);
        return {};
    }
    m_holdSteam = true;
    const QString error = closeSteamThen({});
    if (!m_steamClosing) {
        m_holdSteam = false;
        // It couldn't be watched, so it was never asked to close.
        return error.isEmpty() ? tr("Couldn't close Steam; close it and save again") : error;
    }
    return error;
}

void GameRunner::cancelCloseSteamForMove()
{
    m_holdSteam = false;
    startSteamAgain();
}

void GameRunner::startSteamAgain()
{
    if (!std::exchange(m_steamHeld, false))
        return;
    const QString error = m_library->store().applySteamQueue();
    if (const QString started = runSteam({QStringLiteral("-silent")}); !started.isEmpty())
        emit message(started, tr("Couldn't start Steam"));
    if (!error.isEmpty())
        emit message(error, tr("Couldn't apply the Steam changes"));
}

QString GameRunner::closeSteamThen(const QString &gameId)
{
    const Game *game = gameId.isEmpty() ? nullptr : m_library->game(gameId);
    const SteamRef steam = game ? steamRefOf(*game) : SteamRef();
    if (m_steamClosing) {
        if (m_holdSteam && !gameId.isEmpty())
            return tr("A prefix is being moved; try again once it's done");
        if (gameId.isEmpty() || gameId == m_launchAfterClose)
            return {};
        if (!m_launchAfterClose.isEmpty())
            return tr("Steam is restarting to launch another game; try again once it has");
        m_launchAfterClose = gameId;
        addSteamSession(gameId, steam);
        return {};
    }
    LibraryStore &store = m_library->store();
    const qint64 pid = store.steamPid();
    auto *watch = new SteamExitWatch(this);
    if (pid <= 0 || !watch->watch(pid)) {
        delete watch;
        return gameId.isEmpty() ? store.applySteamQueue() : launch(gameId);
    }
    if (const QString error = runSteam({QStringLiteral("-shutdown")}); !error.isEmpty()) {
        delete watch;
        return error;
    }
    m_steamClosing = watch;
    connect(watch, &SteamExitWatch::exited, this, [this] { onSteamClosed(true); });
    m_steamCloseTimer.start();
    if (!gameId.isEmpty()) {
        m_launchAfterClose = gameId;
        addSteamSession(gameId, steam);
    }
    emit closingSteamChanged();
    return {};
}

QString GameRunner::closeHeroicAndApply()
{
    if (closingHeroic())
        return {};
    if (!m_heroicSessions.isEmpty()) {
        const Game *game = m_library->game(m_heroicSessions.constBegin().key());
        return tr("%1 is running; close it first").arg(game ? game->title : m_heroicSessions.constBegin().key());
    }
    // Games started from Heroic itself have no session here.
    for (const HeroicEntry &entry : m_library->store().snapshot().content.heroic) {
        const Game *game = m_library->game(entry.id);
        if (game && game->installed && HeroicLocate::gamePid(entry.appName, m_procDir) > 0)
            return tr("%1 is running; close it first").arg(game->title);
    }
    const QList<qint64> pids = HeroicLocate::mainPids(m_procDir);
    if (pids.isEmpty()) {
        m_library->applyHeroicPending();
        return {};
    }
    for (const qint64 pid : pids) {
        if (::kill(pid_t(pid), SIGTERM) != 0 && errno != ESRCH)
            return tr("Couldn't close Heroic: %1").arg(QString::fromLocal8Bit(std::strerror(errno)));
    }
    qCInfo(lcLaunch) << "closing Heroic to apply the waiting edits";
    m_heroicCloseSince.start();
    m_heroicCloseTimer.start();
    emit closingHeroicChanged();
    return {};
}

bool GameRunner::steamRunning() const
{
    return m_library->store().steamPid() > 0;
}

void GameRunner::onSteamClosed(bool closed)
{
    m_steamCloseTimer.stop();
    m_steamClosing->deleteLater();
    m_steamClosing = nullptr;
    emit closingSteamChanged();
    const QString launchId = std::exchange(m_launchAfterClose, QString());
    const bool hold = std::exchange(m_holdSteam, false);
    if (hold && closed) {
        m_steamHeld = true;
        emit steamClosedForMove();
        return;
    }
    if (!closed) {
        qCWarning(lcLaunch) << "Steam didn't close in time; nothing was applied";
        if (m_steamSessions.remove(launchId)) {
            emit runningChanged();
            const Game *game = m_library->game(launchId);
            const QString title = game ? game->title : launchId;
            emit message(tr("Steam didn't close within %1 seconds; nothing was applied, and %2 wasn't launched")
                             .arg(kSteamCloseSeconds)
                             .arg(title),
                         tr("Couldn't launch %1").arg(title));
            return;
        }
        emit message(tr("Steam didn't close within %1 seconds; nothing was applied").arg(kSteamCloseSeconds),
                     tr("Couldn't apply the Steam changes"));
        return;
    }
    const QString error = m_library->store().applySteamQueue();
    const auto session = m_steamSessions.find(launchId);
    QStringList args{QStringLiteral("-silent")};
    if (session != m_steamSessions.end())
        args.append(QStringLiteral("steam://rungameid/%1").arg(session->steam.runId));
    if (const QString started = runSteam(args); !started.isEmpty()) {
        const Game *game = m_library->game(launchId);
        if (m_steamSessions.remove(launchId))
            emit runningChanged();
        emit message(started, game ? tr("Couldn't launch %1").arg(game->title) : tr("Couldn't start Steam"));
    } else if (session != m_steamSessions.end()) {
        session->since.start();
        m_steamPoll.start();
        noteWaitingForProgram(launchId, m_library->protonPrefix(launchId));
    }
    if (!error.isEmpty())
        emit message(error, tr("Couldn't apply the Steam changes"));
}

void GameRunner::pollSteamGames()
{
    bool waiting = false;
    const QStringList ids = m_steamSessions.keys();
    for (const QString &id : ids) {
        SteamSession &session = m_steamSessions[id];
        if (session.watch)
            continue;
        const qint64 pid = SteamLocate::gamePid(session.steam.reaperId, m_procDir);
        auto *watch = pid > 0 ? new SteamExitWatch(this) : nullptr;
        if (watch && watch->watch(pid)) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("%1 is running through Steam (pid %2)").arg(id).arg(pid);
            session.watch = watch;
            session.gone.invalidate();
            connect(watch, &SteamExitWatch::exited, this, [this, id] { onSteamProcessExited(id); });
            if (!std::exchange(session.seen, true))
                emit sessionStarted(id);
            continue;
        }
        delete watch; // it exited before the pidfd was opened
        if (session.gone.isValid()) {
            if (session.gone.elapsed() > m_steamGoneMs)
                endSteamSession(id);
            else
                waiting = true;
            continue;
        }
        if (session.since.elapsed() > kSteamStartSeconds * 1000) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("%1 didn't start within %2 s of the launch; not running")
                                              .arg(id)
                                              .arg(kSteamStartSeconds);
            m_steamSessions.remove(id);
            emit runningChanged();
            continue;
        }
        waiting = true;
    }
    if (!waiting)
        m_steamPoll.stop();
}

QString GameRunner::startSteamGame(const QString &gameId, const SteamRef &steam)
{
    // -silent: a running Steam starts the game without bringing up its window.
    if (const QString error = runSteam({QStringLiteral("-silent"), QStringLiteral("steam://rungameid/%1").arg(steam.runId)});
        !error.isEmpty())
        return error;
    addSteamSession(gameId, steam);
    return {};
}

void GameRunner::addSteamSession(const QString &gameId, const SteamRef &steam)
{
    SteamSession session;
    session.steam = steam;
    session.since.start();
    m_steamSessions.insert(gameId, session);
    emit runningChanged();
    m_steamPoll.start();
    pollSteamGames();
}

void GameRunner::onSteamProcessExited(const QString &gameId)
{
    const auto session = m_steamSessions.find(gameId);
    if (session == m_steamSessions.end())
        return;
    session->watch->deleteLater();
    session->watch = nullptr;
    session->gone.start();
    m_steamPoll.start();
    pollSteamGames();
}

void GameRunner::endSteamSession(const QString &gameId)
{
    const SteamSession session = m_steamSessions.take(gameId);
    if (session.watch)
        session.watch->deleteLater();
    qCInfo(lcLaunch).noquote() << QStringLiteral("%1 exited after %2 s").arg(gameId).arg(session.since.elapsed() / 1000);
    emit runningChanged();
    emit sessionEnded(gameId);
}

HeroicProgram GameRunner::heroicProgram() const
{
    return m_heroicProgram.found() ? m_heroicProgram : m_library->store().snapshot().heroic.install.program;
}

QString GameRunner::runHeroic(const QStringList &args)
{
    const HeroicProgram program = heroicProgram();
    if (!program.found())
        return tr("Heroic isn't found");
    const LaunchCommand command{program.program, args, {}};
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("handing over to Heroic: %1").arg(Redact::text(command.toString()));
    // Watched only to reap it when it exits.
    auto *process = new DetachedProcess(this);
    const QString error = startLogged(process, command, QDir::homePath(), launchLogDir() + QStringLiteral("/heroic.log"));
    if (!error.isEmpty()) {
        delete process;
        return tr("Could not start Heroic: %1").arg(error);
    }
    connect(process, &DetachedProcess::finished, process, &QObject::deleteLater);
    return {};
}

QString GameRunner::openHeroic()
{
    return runHeroic(HeroicLocate::openArgs(heroicProgram()));
}

QString GameRunner::legendaryProgram() const
{
    return m_legendary ? *m_legendary : HeroicLocate::findLegendary(HeroicLocations::system());
}

bool GameRunner::legendaryFound() const
{
    return !legendaryProgram().isEmpty();
}

QString GameRunner::epicGameId(const QString &appName) const
{
    for (const HeroicEntry &entry : m_library->store().snapshot().content.heroic) {
        if (entry.appName == appName && m_library->game(entry.id))
            return entry.id;
    }
    return {};
}

QString GameRunner::epicTitle(const QString &appName) const
{
    const Game *game = m_library->game(epicGameId(appName));
    return game ? game->title : appName;
}

QString GameRunner::uninstallEpic(const QString &gameId, bool files, bool prefix, bool permanent)
{
    const Game *game = m_library->game(gameId);
    const QString appName = m_library->epicAppName(gameId);
    const QString root = m_library->store().snapshot().heroic.install.root;
    if (!game || appName.isEmpty() || root.isEmpty())
        return tr("Heroic isn't found");
    if (running().contains(gameId))
        return tr("%1 is running; close it first").arg(game->title);
    if (const QString manager = runningManagerFor(gameId); !manager.isEmpty())
        return tr("%1 is running; close it first").arg(manager);
    if (m_epicUninstalling.contains(gameId))
        return tr("%1 is being uninstalled").arg(game->title);
    if (m_library->readOnly())
        return tr("The library is read-only; nothing was deleted");

    const EpicUninstall uninstall{appName, prefix, permanent, files ? m_library->epicInstallDir(gameId) : QString()};
    if (!files) {
        finishEpicUninstall(gameId, uninstall);
        return {};
    }
    if (legendaryProgram().isEmpty())
        return tr("Heroic's Legendary isn't found; uninstall the game in Heroic");

    m_epicUninstalling.insert(gameId, uninstall);
    qCInfo(lcLaunch).noquote() << QStringLiteral("uninstalling %1").arg(gameId);
    if (const QString error = m_legendaryJobs.enqueue(LegendaryJobs::Kind::Uninstall, appName); !error.isEmpty()) {
        m_epicUninstalling.remove(gameId);
        return error;
    }
    return {};
}

void GameRunner::finishEpicUninstall(const QString &gameId, const EpicUninstall &uninstall)
{
    emit epicUninstalled(gameId, uninstall.prefix ? m_library->removeEpicPrefix(gameId, uninstall.permanent)
                                                  : QVariantMap());
}

void GameRunner::onLegendaryFinished(const LegendaryJobs::Result &result)
{
    using Kind = LegendaryJobs::Kind;
    if (result.kind == Kind::Uninstall) {
        for (auto it = m_epicUninstalling.begin(); it != m_epicUninstalling.end(); ++it) {
            if (it->appName != result.appName)
                continue;
            const QString gameId = it.key();
            const EpicUninstall uninstall = it.value();
            m_epicUninstalling.erase(it);
            if (result.ok) {
                m_library->removeEpicLeftovers(gameId, uninstall.installDir);
                finishEpicUninstall(gameId, uninstall);
            } else {
                const QString why = result.error.isEmpty() ? tr("it failed") : result.error;
                emit epicUninstalled(gameId, {{QStringLiteral("error"),
                                               result.started ? tr("Legendary could not uninstall it: %1").arg(why)
                                                              : why}});
            }
            return;
        }
        return;
    }
    if (result.ok && (result.kind == Kind::Update || result.kind == Kind::Install || result.kind == Kind::Repair)) {
        m_library->store().refresh();
        if (result.kind == Kind::Install) {
            const QString id = epicGameId(result.appName);
            emit message(tr("%1 installed").arg(epicTitle(result.appName)), {},
                         id.isEmpty() ? QVariantMap()
                                      : QVariantMap{{QStringLiteral("kind"), QStringLiteral("play")},
                                                    {QStringLiteral("gameId"), id}});
        }
    }
    if (result.ok && result.kind == Kind::Repair) {
        const QString title = epicTitle(result.appName);
        emit message(result.repaired == 0 ? tr("%1: all files are fine").arg(title)
                     : result.repaired == 1 ? tr("%1: fixed 1 file").arg(title)
                                            : tr("%1: fixed %2 files").arg(title).arg(result.repaired),
                     {});
    }
    if (result.ok || result.cancelled || result.kind == Kind::Check)
        return;
    const QString title = epicTitle(result.appName);
    const QString why = result.error.isEmpty() ? tr("it failed") : result.error;
    switch (result.kind) {
    case Kind::Install:
        emit message(tr("Couldn't install %1: %2").arg(title, why), tr("Couldn't install %1").arg(title));
        break;
    case Kind::Repair:
        emit message(tr("Couldn't verify %1: %2").arg(title, why), tr("Couldn't verify %1").arg(title));
        break;
    default:
        emit message(tr("Couldn't update %1: %2").arg(title, why), tr("Couldn't update %1").arg(title));
        break;
    }
}

QString GameRunner::launchHeroicGame(const Game &game)
{
    if (m_heroicSessions.contains(game.id))
        return {};
    const LibrarySnapshot &snapshot = m_library->store().snapshot();
    const HeroicProgram program = heroicProgram();
    const auto entry = std::find_if(snapshot.content.heroic.cbegin(), snapshot.content.heroic.cend(),
                                    [&](const HeroicEntry &e) { return e.id == game.id; });
    if (entry == snapshot.content.heroic.cend() || !snapshot.heroic.install.found() || !program.found())
        return tr("Heroic isn't found");
    // A launch URL would ask whether to install it, but Heroic 2.22.4 does nothing on Yes, and with its window
    // hidden the dialog is a Wayland protocol error that crashes it on Hyprland.
    if (!game.installed) {
        const QString error = openHeroic();
        if (error.isEmpty()) {
            emit copyRequested(game.title);
            emit message(tr("%1 copied; paste it in Heroic's search").arg(game.title), {},
                         {{QStringLiteral("kind"), QStringLiteral("openHeroic")}});
        }
        return error;
    }

    HeroicSession session;
    session.appName = entry->appName;
    session.root = snapshot.heroic.install.root;
    session.lastPlayed = HeroicScan::lastPlayed(session.root, session.appName).value_or(0);
    session.process = new DetachedProcess(this);
    const LaunchCommand command{program.program, HeroicLocate::launchArgs(program, entry->appName), {}};
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("launching %1 through Heroic: %2").arg(game.id, Redact::text(command.toString()));
    const QString log = QStringLiteral("%1/%2.log").arg(launchLogDir(), game.id);
    if (const QString error = startLogged(session.process, command, QDir::homePath(), log); !error.isEmpty()) {
        delete session.process;
        return tr("Could not start Heroic: %1").arg(error);
    }
    session.since.start();
    DetachedProcess *process = session.process;
    connect(process, &DetachedProcess::finished, this, [this, id = game.id, process](int exitCode, bool crashed) {
        process->deleteLater();
        onHeroicProcessExited(id, process, exitCode, crashed);
    });
    m_heroicSessions.insert(game.id, session);
    m_heroicPoll.start();
    emit runningChanged();
    emit sessionStarted(game.id);
    return {};
}

void GameRunner::onHeroicProcessExited(const QString &gameId, DetachedProcess *process, int exitCode, bool crashed)
{
    const auto session = m_heroicSessions.find(gameId);
    if (session == m_heroicSessions.end() || session->process != process)
        return;
    session->process = nullptr;
    if (session->forceClosed) {
        endHeroicSession(gameId);
        return;
    }
    if ((crashed || exitCode != 0) && session->since.elapsed() < kQuickExitSeconds * 1000) {
        const QString log = QStringLiteral("%1/%2.log").arg(launchLogDir(), gameId);
        for (const QString &line : lastLines(log, 20))
            qCWarning(lcLaunch).noquote() << QStringLiteral("Heroic: %1").arg(Redact::text(line));
        qCWarning(lcLaunch).noquote() << "full output in" << log;
        emit message(tr("Heroic closed right away"), tr("Couldn't launch %1").arg(runningTitle(gameId)),
                     {{QStringLiteral("kind"), QStringLiteral("openLog")}, {QStringLiteral("path"), log}});
        endHeroicSession(gameId);
        return;
    }
    // A Heroic that was closed has written timestamp.json by now, and one that was running will when the game closes.
    pollHeroicGames();
}

void GameRunner::pollHeroicGames()
{
    const QStringList ids = m_heroicSessions.keys();
    for (const QString &id : ids) {
        const HeroicSession &session = m_heroicSessions[id];
        const std::optional<qint64> lastPlayed = HeroicScan::lastPlayed(session.root, session.appName);
        if (lastPlayed && *lastPlayed != session.lastPlayed)
            endHeroicSession(id);
    }
}

void GameRunner::endHeroicSession(const QString &gameId)
{
    const HeroicSession session = m_heroicSessions.take(gameId);
    if (m_heroicSessions.isEmpty())
        m_heroicPoll.stop();
    qCInfo(lcLaunch).noquote() << QStringLiteral("%1 closed after %2 s").arg(gameId).arg(session.since.elapsed() / 1000);
    emit runningChanged();
    emit sessionEnded(gameId);
    // timestamp.json can be new, and then nothing watches it yet.
    m_library->store().refresh();
}

GameRunner::GameRunner(Library *library, const QString &dataDir, const QString &logDir, QObject *parent)
    : QObject(parent)
    , m_library(library)
    , m_dataDir(dataDir)
    , m_logDir(logDir)
    , m_legendaryJobs(
          [this] {
              const QString root = m_library->store().snapshot().heroic.install.root;
              if (root.isEmpty())
                  return LegendaryJobs::Tool{};
              return LegendaryJobs::Tool{legendaryProgram(), root + QStringLiteral("/legendaryConfig/legendary")};
          },
          this)
{
    s_instance = this;
    // Connected first, so QML never reads a wait that has ended.
    connect(this, &GameRunner::runningChanged, this, &GameRunner::dropEndedWaits);
    m_library->setPrefixGuard([this](const QString &gameId) {
        if (const QString busy = prefixBusy(gameId); !busy.isEmpty())
            return busy;
        // The shortcut can't change while it runs, and a launch in between would make a new prefix.
        return m_library->prefixNeedsSteam(gameId) && steamRunning() ? tr("Steam is running; close it first") : QString();
    });
    m_library->setPrefixUse([this](const QString &gameId) {
        if (const auto [name, what] = prefixRunner(gameId); !name.isEmpty()) {
            return what == InPrefix::ModManager ? Library::PrefixUse::ModManager
                 : what == InPrefix::Program    ? Library::PrefixUse::Program
                                                : Library::PrefixUse::Game;
        }
        return m_library->prefixNeedsSteam(gameId) && steamRunning() ? Library::PrefixUse::Steam : Library::PrefixUse::Free;
    });
    connect(&m_legendaryJobs, &LegendaryJobs::finished, this, &GameRunner::onLegendaryFinished);
    connect(&m_legendaryJobs, &LegendaryJobs::infoReady, this, &GameRunner::onInfoReady);
    connect(&m_legendaryJobs, &LegendaryJobs::jobsChanged, this,
            [this] { m_library->setEpicJobs(m_legendaryJobs.jobs()); });
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(100);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_reloadTimer, qOverload<>(&QTimer::start));
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reloadTimer, qOverload<>(&QTimer::start));
    connect(&m_reloadTimer, &QTimer::timeout, this, &GameRunner::loadSettings);
    m_logPool.setMaxThreadCount(1);
    m_steamPoll.setInterval(1000);
    connect(&m_steamPoll, &QTimer::timeout, this, &GameRunner::pollSteamGames);
    m_umuPoll.setInterval(1000);
    connect(&m_umuPoll, &QTimer::timeout, this, &GameRunner::pollUmuStart);
    m_heroicPoll.setInterval(1000);
    connect(&m_heroicPoll, &QTimer::timeout, this, &GameRunner::pollHeroicGames);
    m_steamCloseTimer.setSingleShot(true);
    m_steamCloseTimer.setInterval(kSteamCloseSeconds * 1000);
    connect(&m_steamCloseTimer, &QTimer::timeout, this, [this] { onSteamClosed(false); });
    m_heroicCloseTimer.setInterval(500);
    connect(&m_heroicCloseTimer, &QTimer::timeout, this, [this] {
        if (!m_library->heroicRunning()) {
            m_heroicCloseTimer.stop();
            emit closingHeroicChanged();
            m_library->applyHeroicPending();
        } else if (m_heroicCloseSince.hasExpired(m_heroicCloseMs)) {
            m_heroicCloseTimer.stop();
            emit closingHeroicChanged();
            emit message(tr("Heroic didn't close within %1 seconds; nothing was applied").arg(kHeroicCloseSeconds),
                         tr("Couldn't apply the Heroic changes"));
        }
    });
}

GameRunner::~GameRunner()
{
    if (!m_sessions.isEmpty())
        qCInfo(lcLaunch).noquote() << QStringLiteral("quitting with %1 game(s) running; they keep running, but "
                                                     "their play time isn't recorded")
                                          .arg(m_sessions.size());
    // The next start finishes what is left.
    m_stopScrubbing = true;
    m_logPool.waitForDone();
    if (s_instance == this)
        s_instance = nullptr;
}

GameRunner *GameRunner::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(s_instance);
    QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    return s_instance;
}

void GameRunner::start()
{
    loadSettings();
    m_legendaryJobs.startDailyCheck(
        AppPaths::stateDir() + QStringLiteral("/epic-update-check-") + AppPaths::dataDirKey(m_dataDir)
            + QStringLiteral(".txt"),
        [this] { return m_library->heroicChecksUpdates(); });
    // What games wrote after the app was last closed.
    scrubLogs();
}

int GameRunner::scrubLogs()
{
    const int ticket = ++m_scrubTicket;
    m_logPool.start([this, folder = launchLogDir(), ticket] {
        AppLog::prepareThread();
        GameLogs::sweep(folder, &m_stopScrubbing);
        QMetaObject::invokeMethod(this, [this, ticket] { emit logsScrubbed(ticket); }, Qt::QueuedConnection);
    });
    return ticket;
}

QString GameRunner::startLogged(DetachedProcess *process, const LaunchCommand &command, const QString &workingDir,
                                const QString &logPath)
{
    const QString error = process->start(command, workingDir, logPath);
    if (error.isEmpty()) {
        connect(process, &DetachedProcess::finished, this, [this, logPath] {
            m_logPool.start([this, logPath] {
                AppLog::prepareThread();
                GameLogs::mask(logPath, &m_stopScrubbing);
            });
        });
    }
    return error;
}

QString GameRunner::setLaunchValue(const QString &key, const QString &value)
{
    static const QString kWhileRunning = QStringLiteral("while_running");
    static const QString kMinSession = QStringLiteral("min_session_seconds");
    static const QString kDefaultWhileRunning = QStringLiteral("stay");
    static const int kDefaultMinSession = 30;

    if (key == kWhileRunning) {
        if (value != QStringLiteral("stay") && value != QStringLiteral("minimize"))
            return QStringLiteral("while_running must be \"stay\" or \"minimize\"");
        QString error;
        if (value == kDefaultWhileRunning)
            TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("launch"), key, &error);
        else
            TomlPatch::setValueInFile(settingsFile(), QStringLiteral("launch"), key,
                                      u'"' + value + u'"', &error);
        return finishSave(error);
    }
    if (key == kMinSession) {
        bool ok = false;
        const int seconds = value.toInt(&ok);
        if (!ok || seconds < 0 || seconds > 3600)
            return QStringLiteral("min_session_seconds must be a whole number from 0 to 3600");
        QString error;
        if (seconds == kDefaultMinSession)
            TomlPatch::removeValueInFile(settingsFile(), QStringLiteral("launch"), key, &error);
        else
            TomlPatch::setValueInFile(settingsFile(), QStringLiteral("launch"), key,
                                      QString::number(seconds), &error);
        return finishSave(error);
    }
    return QStringLiteral("unknown key %1").arg(key);
}

// A written change is read back at once, not when the watcher catches it: the settings page shows the saved value.
QString GameRunner::finishSave(const QString &error)
{
    if (error.isEmpty())
        loadSettings();
    return Problems::savedMessage(QStringLiteral("launch"), settingsFile(), error);
}

void GameRunner::loadSettings()
{
    // The folder catches the file being replaced (editors, the settings window's saves).
    const QStringList watched = m_watcher.files() + m_watcher.directories();
    for (const QString &path : {settingsFile(), m_dataDir}) {
        if (!watched.contains(path) && QFileInfo::exists(path))
            m_watcher.addPath(path);
    }

    QFile file(settingsFile());
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    const Parsed<LaunchSettings> parsed = parseLaunchSettings(bytes, QStringLiteral("settings.toml"));
    for (const QString &warning : parsed.warnings) {
        if (!m_problems.contains(warning))
            qCWarning(lcLaunch).noquote() << warning;
    }
    const LaunchSettings settings = parsed.ok ? parsed.value : m_settings;
    if (settings == m_settings && parsed.warnings == m_problems)
        return;
    m_settings = settings;
    m_problems = parsed.warnings;
    Problems::setLoaded(QStringLiteral("launch"), m_problems, parsed.ok ? QStringList() : m_problems, m_dataDir);
    emit settingsChanged();
}

int GameRunner::sessionMinutes(qint64 elapsedMs)
{
    return int((elapsedMs + 30'000) / 60'000);
}

QString GameRunner::chooseEmulator(const QString &gameId, QString *emulatorId) const
{
    const Game *game = m_library->game(gameId);
    const Platform *platform = m_library->platform(game->platform);
    const QStringList preferred = platform ? platform->emulators : QStringList();
    *emulatorId = Emulators::choose(game->emulator, preferred, m_library->installs());
    if (!emulatorId->isEmpty())
        return {};

    QStringList names;
    for (const QString &id : QStringList{game->emulator} + preferred) {
        const EmulatorDef *e = Emulators::find(m_library->emulators(), id);
        if (e && !names.contains(e->name))
            names.append(e->name);
    }
    if (names.isEmpty())
        return tr("%1 has no emulators; add one to its emulators in platforms.toml").arg(game->platformName);
    return tr("Install %1 to play %2").arg(orList(names), game->title);
}

QString GameRunner::missingEmulator(const QString &gameId) const
{
    const Game *game = m_library->game(gameId);
    if (!game || !game->launcher().isEmpty() || game->platform == kLinuxPlatform)
        return {};
    // Installs aren't cached: until the first scan finds them, every emulator looks missing.
    if (!m_library->store().snapshot().installsDetected)
        return {};
    QString chosen;
    chooseEmulator(gameId, &chosen);
    if (!chosen.isEmpty())
        return {};
    const Platform *platform = m_library->platform(game->platform);
    for (const QString &id : QStringList{game->emulator} + (platform ? platform->emulators : QStringList())) {
        if (Emulators::find(m_library->emulators(), id))
            return id;
    }
    return {};
}

QString GameRunner::launch(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    if (m_flatpakUninstalling.contains(gameId))
        return tr("%1 is being uninstalled").arg(game->title);
    if (m_library->prefixBatch()->running())
        return tr("Moving prefixes: wait for it to finish, then launch %1.").arg(game->title);
    // Steam started now would write the shortcut late, or take the move for nothing.
    if (m_library->prefixMove()->running() && steamRefOf(*game))
        return tr("A prefix is being moved; try again once it's done");
    // Not with a folder change still waiting for a running Steam: the game then starts where Steam's
    // shortcut says, not in the folder the game file has.
    if (game->platform == kProtonPlatform && game->shortcut != 0 && game->installed
        && !m_steamSessions.contains(gameId)
        && !(m_library->store().snapshot().steamQueued.value(gameId).contains(SteamSync::kShortcutPrefix)
             && steamRunning())) {
        if (const QString error = m_library->store().preparePrefix(gameId); !error.isEmpty())
            return error;
        // Noting that the folder was made reloads the game list.
        game = m_library->game(gameId);
        if (!game)
            return {};
    }
    if (game->platform == kProtonPlatform && game->umu) {
        if (m_updating && m_updating(gameId))
            return tr("Updating %1, try again when it finishes").arg(game->title);
        return launchUmu(*game);
    }
    if (const SteamRef steam = steamRefOf(*game)) {
        if (!game->installed && steam.shortcut)
            return missingProgram(*game);
        const bool downloading =
            game->update == GameUpdate::Downloading || game->update == GameUpdate::Paused;
        if (!game->installed && !downloading)
            return runSteam({QStringLiteral("steam://install/%1").arg(steam.runId)});
        if (game->update != GameUpdate::None)
            return update(gameId);
        if (m_steamSessions.contains(gameId))
            return {};
        // A new shortcut waits for Steam to close; until then Steam can't launch it.
        const bool running = steamRunning();
        if (steam.shortcut && running
            && m_library->store().snapshot().steamQueued.value(gameId).contains(SteamSync::kAddShortcut))
            return tr("%1 isn't in Steam yet; restart Steam to add it").arg(game->title);
        // With Steam closed, what's queued is written first, so the game starts with it.
        const QString applied = game->pendingEdits == PendingLauncher::Steam && !running ? m_library->store().applySteamQueue() : QString();
        if (const QString error = startSteamGame(gameId, steam); !error.isEmpty())
            return error;
        noteWaitingForProgram(gameId, m_library->protonPrefix(gameId));
        return applied;
    }
    if (game->platform == kProtonPlatform)
        return tr("%1 has no Steam shortcut; add it with Settings → Steam → Add existing shortcuts").arg(game->title);
    if (game->platform == kLinuxPlatform) {
        if (m_updating && m_updating(gameId))
            return tr("Updating %1, try again when it finishes").arg(game->title);
        return launchProgram(*game);
    }
    if (game->platform == kEpicPlatform) {
        if (game->installed && game->update != GameUpdate::None)
            return update(gameId);
        return launchHeroicGame(*game);
    }
    if (!game->rom)
        return tr("Launching %1 games is not implemented yet").arg(game->platformName);
    if (m_sessions.contains(gameId))
        return {};
    if (!game->installed)
        return missingRom(*game);

    QString emulatorId;
    if (const QString problem = chooseEmulator(gameId, &emulatorId); !problem.isEmpty())
        return problem;
    const EmulatorDef *emulator = Emulators::find(m_library->emulators(), emulatorId);
    const LaunchCommand command = buildLaunchCommand(*emulator, m_library->installs().value(emulatorId), game->romPath,
                                                     game->args);
    return startSession(gameId, emulator->name, command, QFileInfo(game->romPath).absolutePath(), false);
}

QString GameRunner::forceClose(const QString &gameId)
{
    if (const auto session = m_sessions.find(gameId); session != m_sessions.end()) {
        qCInfo(lcLaunch).noquote() << QStringLiteral("force closing %1").arg(gameId);
        session->forceClosed = true;
        // Not the session: killing it ends umu-run alone and leaves the game and Proton's processes running.
        if (session->umu)
            DetachedProcess::killTree(session->process->pid());
        else
            session->process->kill();
        return {};
    }
    if (const auto session = m_heroicSessions.find(gameId); session != m_heroicSessions.end()) {
        // Heroic ends the session itself once it writes the game's finish time.
        if (const qint64 pid = HeroicLocate::gamePid(session->appName, m_procDir); pid > 0) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("force closing %1 (pid %2)").arg(gameId).arg(pid);
            DetachedProcess::killTree(pid);
            return {};
        }
        // Otherwise the game can't be told from anything else of Heroic's, or never started, so this stops
        // waiting for it. Our process holds it only while it's the Heroic that runs it.
        if (session->process) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("force closing %1").arg(gameId);
            session->forceClosed = true;
            session->process->kill();
        } else {
            qCInfo(lcLaunch).noquote() << QStringLiteral("stopped waiting for %1").arg(gameId);
            endHeroicSession(gameId);
        }
        return {};
    }
    if (const auto session = m_steamSessions.constFind(gameId); session != m_steamSessions.constEnd()) {
        const qint64 pid = SteamLocate::gamePid(session->steam.reaperId, m_procDir);
        // Steam may never start it (borrowed by a family member, an update, a dialog), so
        // closing a game that hasn't appeared stops waiting for it instead.
        if (pid <= 0) {
            qCInfo(lcLaunch).noquote() << QStringLiteral("stopped waiting for %1").arg(gameId);
            if (session->seen) {
                endSteamSession(gameId);
            } else {
                m_steamSessions.remove(gameId);
                emit runningChanged();
            }
            return {};
        }
        qCInfo(lcLaunch).noquote() << QStringLiteral("force closing %1 (pid %2)").arg(gameId).arg(pid);
        DetachedProcess::killTree(pid);
    }
    return {};
}

QString GameRunner::launchProgram(const Game &game)
{
    if (m_sessions.contains(game.id))
        return {};
    if (!game.flatpak.isEmpty())
        return launchFlatpak(game);
    if (game.exe.isEmpty())
        return tr("%1 has no program; choose it in its settings").arg(game.title);
    const QFileInfo exe(game.exe);
    if (game.uninstalled || !exe.isFile())
        return missingProgram(game);
    if (!exe.isExecutable())
        return tr("%1's program isn't executable; make it executable in its file properties, or with "
                  "chmod +x \"%2\"")
            .arg(game.title, game.exe);
    const LaunchOptions::Parts options = LaunchOptions::parse(game.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(game.title, options.problem);

    QString workingDir = exe.absolutePath();
    const LibraryStore &store = m_library->store();
    if (const QString startDir = store.snapshot().content.games.value(game.id).startDir; !startDir.isEmpty()) {
        workingDir = resolveRomFolder(startDir, m_dataDir, store.installLocations().home);
        if (!QFileInfo(workingDir).isDir())
            return tr("%1's start folder isn't found: %2").arg(game.title, workingDir);
    }
    return startSession(game.id, game.title, buildProgramCommand(game.exe, options), workingDir, true);
}

QString GameRunner::launchFlatpak(const Game &game)
{
    if (!Flatpak::validAppId(game.flatpak))
        return tr("Can't launch %1: \"%2\" isn't a Flatpak app id").arg(game.title, game.flatpak);
    const QString flatpak = FlatpakInstall::program();
    if (flatpak.isEmpty())
        return tr("Can't launch %1: the flatpak command isn't found").arg(game.title);
    if (!game.installed)
        return missingProgram(game);
    const LaunchOptions::Parts options = LaunchOptions::parse(game.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(game.title, options.problem);
    // The whole sandbox stays in the session flatpak run starts, so Stop ends it as any Linux game.
    return startSession(game.id, game.title, buildFlatpakCommand(flatpak, game.flatpak, options),
                        m_library->store().installLocations().home, true);
}

void GameRunner::umuFailed(const QString &gameTitle, const QString &why, const QString &details)
{
    emit message(details, tr("%1 didn't start: %2").arg(gameTitle, why));
}

QString GameRunner::launchUmu(const Game &game)
{
    if (m_sessions.contains(game.id))
        return {};
    if (game.exe.isEmpty())
        return tr("%1 has no program; choose it in its settings").arg(game.title);
    const QFileInfo exe(game.exe);
    if (game.uninstalled || !exe.isFile())
        return missingProgram(game);
    const LaunchOptions::Parts options = LaunchOptions::parse(game.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(game.title, options.problem);

    // Looked for only now, so nothing about umu-launcher costs a start of the app.
    const QString umuRun = Umu::find(qEnvironmentVariable("PATH"));
    if (umuRun.isEmpty()) {
        umuFailed(game.title, tr("umu-launcher isn't installed"), Umu::missingText());
        return {};
    }
    LibraryStore &store = m_library->store();
    const GameFile file = store.snapshot().content.games.value(game.id);
    const QString home = store.installLocations().home;
    const SteamState &steam = store.snapshot().steam;

    QString problem;
    const QString protonPath = Umu::protonPath(file.proton, Umu::versions(steam, home), &problem);
    if (!problem.isEmpty())
        return problem;

    QString prefixFolder;
    if (const QString error = umuPrefix(game, file, &prefixFolder); !error.isEmpty())
        return error;

    QString startDir = file.startDir;
    if (!startDir.isEmpty()) {
        startDir = resolveRomFolder(startDir, m_dataDir, home);
        if (!QFileInfo(startDir).isDir())
            return tr("%1's start folder isn't found: %2").arg(game.title, startDir);
    }
    const Umu::Command command = Umu::build({umuRun, game.exe, startDir, prefixFolder, protonPath, options, game.id});
    if (!command.ok()) {
        umuFailed(game.title, tr("umu-launcher can't run it"), command.problem);
        return {};
    }
    // `followSession` stays off: umu-run exits once every process in the prefix has ended, a launcher's children
    // too, and its own session holds only umu-run.
    const QString error = startSession(game.id, game.title, command.command, command.startDir, false);
    if (!error.isEmpty())
        return error;
    Session &session = m_sessions[game.id];
    session.umu = true;
    session.prefixFolder = prefixFolder;
    if (!runningProgramFor(game.id, prefixFolder).isEmpty()) {
        session.joined = true;
        session.held = true;
        noteWaitingForProgram(game.id, prefixFolder);
    }
    if (!m_umuPoll.isActive())
        m_umuPoll.start();
    return {};
}

QStringList GameRunner::starting() const
{
    QStringList ids;
    for (auto it = m_sessions.cbegin(); it != m_sessions.cend(); ++it) {
        if (it->starting)
            ids.append(it.key());
    }
    return ids;
}

QString GameRunner::umuPrefix(const Game &game, const GameFile &file, QString *folder)
{
    LibraryStore &store = m_library->store();
    const QString home = store.installLocations().home;
    const SteamState &steam = store.snapshot().steam;
    const QString chosen = GamePrefix::customFolder(file.prefixDir, home);
    QStringList used;
    for (const GameFile &other : std::as_const(store.snapshot().content.games)) {
        if (const QString other_folder = GamePrefix::customFolder(other.prefixDir, home); !other_folder.isEmpty())
            used.append(other_folder);
    }
    const Umu::Prefix prefix = Umu::prefixFolder(chosen, chosen.isEmpty() ? m_library->protonPrefix(game.id) : QString(),
                                                 store.defaultPrefixFolder(), game.title, home, used);
    // A folder of our own choosing is written to the game, so a rename or a switch back to Steam finds it. Steam's
    // own compatdata folder is left out: a game's prefix_dir can't be one of Steam's.
    if (prefix.remember && chosen.isEmpty()
        && !GamePrefix::folders({game.id, kProtonPlatform, quint32(file.shortcut)}, steam.libraries)
                .contains(prefix.folder)) {
        QDir().mkpath(QFileInfo(prefix.folder).path());
        if (const QString error = m_library->setGameValue(game.id, QStringLiteral("prefix_dir"), prefix.folder);
            !error.isEmpty())
            return error;
    }
    *folder = prefix.folder;
    return store.preparePrefix(game.id);
}

QStringList GameRunner::installing() const
{
    QStringList ids;
    for (auto it = m_sessions.cbegin(); it != m_sessions.cend(); ++it) {
        if (it.key().startsWith(WinInstaller::kKeyPrefix))
            ids.append(it.key().mid(WinInstaller::kKeyPrefix.size()));
    }
    return ids;
}

QVariantMap GameRunner::runInstaller(const QString &gameId, bool showWindows)
{
    const Game *game = m_library->game(gameId);
    if (!game || !game->installing)
        return {};
    const QString title = tr("Couldn't run %1's installer").arg(game->title);
    const QString key = WinInstaller::kKeyPrefix + gameId;
    if (m_sessions.contains(key))
        return refusal(title, tr("The installer is already running"));
    if (m_library->movingPrefixes())
        return refusal(title, tr("A prefix is being moved; try again once it's done"));
    if (const QString name = prefixRunner(gameId).first; !name.isEmpty())
        return refusal(title, tr("%1 is running; close it first").arg(name));
    const QFileInfo installer(game->installer);
    if (!installer.isFile())
        return refusal(title, tr("%1 isn't there").arg(game->installer));
    const QString umuRun = m_umuProgram.value_or(Umu::find(qEnvironmentVariable("PATH")));
    if (umuRun.isEmpty())
        return refusal(title, Umu::missingText());

    LibraryStore &store = m_library->store();
    const GameFile file = store.snapshot().content.games.value(gameId);
    QString problem;
    const QString protonPath = Umu::protonPath(
        file.proton, Umu::versions(store.snapshot().steam, store.installLocations().home), &problem);
    if (!problem.isEmpty())
        return refusal(title, problem);
    InstallRun run;
    if (const QString error = umuPrefix(*game, file, &run.prefixFolder); !error.isEmpty())
        return refusal(title, error);
    run.installFolder = game->installDir.isEmpty() ? QDir(store.installFolder()).filePath(game->title)
                                                   : game->installDir;
    run.title = game->title;
    run.showWindows = showWindows;

    WinInstaller::Run command;
    command.umuRun = umuRun;
    command.installer = installer.absoluteFilePath();
    command.kind = WinInstaller::kindOf(command.installer);
    command.folder = run.installFolder;
    command.showWindows = showWindows;
    command.prefixFolder = run.prefixFolder;
    command.protonPath = protonPath;
    command.gameId = gameId;
    QString folder;
    const Umu::Command built = WinInstaller::build(command, &folder);
    if (!built.ok())
        return refusal(title, built.problem);
    if (!folder.isEmpty())
        run.installFolder = folder;
    // Before the installer can write anything: what is new afterwards is what it made.
    run.before = InstallerFind::listPrograms(run.prefixFolder, run.installFolder);
    run.listed = true;

    Session session;
    session.emulatorName = installer.fileName();
    session.logPath = QStringLiteral("%1/%2.log").arg(launchLogDir(), key);
    session.umu = true;
    session.programIn = gameId;
    session.prefixFolder = run.prefixFolder;
    // umu-run exits once every process in the prefix has ended, which is when the installer is done; its own
    // session holds only umu-run, so following it would end at once.
    session.process = new DetachedProcess(this);
    session.process->setFollowSession(false);
    qCInfo(lcLaunch).noquote() << QStringLiteral("running %1's installer: %2")
                                      .arg(gameId, Redact::text(built.command.toString()));
    if (const QString error = startLogged(session.process, built.command, built.startDir, session.logPath);
        !error.isEmpty()) {
        delete session.process;
        return refusal(title, error);
    }
    session.timer.start();
    connect(session.process, &DetachedProcess::finished, this,
            [this, gameId](int exitCode, bool crashed) { onInstallerFinished(gameId, exitCode, crashed); });
    m_installs.insert(gameId, run);
    m_sessions.insert(key, session);
    m_umuPoll.start();
    emit runningChanged();
    return {{QStringLiteral("id"), key}};
}

QString GameRunner::stopInstaller(const QString &gameId)
{
    const auto session = m_sessions.find(WinInstaller::kKeyPrefix + gameId);
    if (session == m_sessions.end())
        return {};
    qCInfo(lcLaunch).noquote() << QStringLiteral("stopping %1's installer").arg(gameId);
    session->forceClosed = true;
    DetachedProcess::killTree(session->process->pid());
    return {};
}

void GameRunner::onInstallerFinished(const QString &gameId, int exitCode, bool crashed)
{
    const Session session = m_sessions.take(WinInstaller::kKeyPrefix + gameId);
    session.process->deleteLater();
    if (session.starting)
        emit startingChanged();
    const QString &name = session.emulatorName;
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("%1's installer %2 %3 %4 after %5 s")
               .arg(gameId, name, crashed ? QStringLiteral("was ended by signal") : QStringLiteral("exited with code"))
               .arg(exitCode)
               .arg(session.timer.elapsed() / 1000);

    InstallRun &run = m_installs[gameId];
    const bool failed = crashed || exitCode != 0;
    QString outcome, text, details;
    int count = 0;
    if (!session.forceClosed)
        count = InstallerFind::candidates(run.prefixFolder, run.installFolder, run.title, run.before).size();
    if (session.forceClosed) {
        outcome = QStringLiteral("stopped");
    } else if (failed) {
        outcome = QStringLiteral("failed");
        if (!umuRanIt(session.logPath)) {
            if (umuHadNoInternet(session.logPath)) {
                text = tr("The installer didn't start: umu has no internet");
                details = tr("umu-launcher has to download Proton and its runtime the first time it runs, and it "
                             "can't reach the internet. Connect, then run the installer again.");
            } else {
                for (const QString &line : lastLines(session.logPath, 20))
                    qCWarning(lcLaunch).noquote() << QStringLiteral("%1: %2").arg(name, Redact::text(line));
                text = tr("The installer didn't start");
                details = tr("umu-launcher closed before running it");
            }
        } else {
            // The installer's own code, which says little.
            text = crashed ? tr("%1 was ended by signal %2").arg(name).arg(exitCode)
                           : tr("%1 failed with code %2").arg(name).arg(exitCode);
        }
    } else if (count == 0) {
        outcome = QStringLiteral("nothing");
        text = tr("Nothing was installed");
    } else {
        outcome = QStringLiteral("finished");
    }
    run.result = {{QStringLiteral("outcome"), outcome},
                  {QStringLiteral("text"), text},
                  {QStringLiteral("details"), details},
                  {QStringLiteral("exitCode"), exitCode},
                  {QStringLiteral("candidates"), count},
                  {QStringLiteral("folder"), run.installFolder},
                  {QStringLiteral("log"), session.logPath}};
    emit runningChanged();
    emit installerEnded(gameId, run.result);
}

QVariantMap GameRunner::installResult(const QString &gameId) const
{
    return m_installs.value(gameId).result;
}

QVariantList GameRunner::installCandidates(const QString &gameId) const
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    InstallRun run = m_installs.value(gameId);
    if (!run.listed) {
        run.prefixFolder = m_library->protonPrefix(gameId);
        run.installFolder = game->installDir.isEmpty()
                                ? QDir(m_library->store().installFolder()).filePath(game->title)
                                : game->installDir;
        run.title = game->title;
    }
    if (run.prefixFolder.isEmpty())
        return {};
    QVariantList out;
    for (const InstallerFind::Candidate &c :
         InstallerFind::candidates(run.prefixFolder, run.installFolder, run.title, run.before)) {
        // Without the list from before the install, "new" would be everything in the prefix.
        if (!run.listed && !c.shortcut)
            continue;
        out.append(QVariantMap{{QStringLiteral("exe"), c.exe},
                               {QStringLiteral("startDir"), c.startDir},
                               {QStringLiteral("arguments"), c.arguments},
                               {QStringLiteral("shortcut"), c.shortcut},
                               {QStringLiteral("score"), c.score},
                               {QStringLiteral("size"), c.size}});
    }
    return out;
}

void GameRunner::pollUmuStart()
{
    bool waiting = false;
    bool changed = false;
    bool freed = false;
    QStringList ended;
    for (auto it = m_sessions.begin(); it != m_sessions.end(); ++it) {
        Session &session = *it;
        if (!session.umu)
            continue;
        if (session.joined) {
            waiting = true;
            const bool present = DetachedProcess::treeRunsWindowsProgram(session.process->pid(), m_procDir);
            // A held game is counted from here: its own process, or the program it waited for gone.
            if (session.held && (present || runningProgramFor(it.key(), session.prefixFolder).isEmpty())) {
                session.held = false;
                session.timer.start();
                if (m_waiting.remove(it.key()))
                    freed = true;
            }
            if (present) {
                session.gameSeen = true;
                session.gone.invalidate();
            } else if (session.gameSeen) {
                if (!session.gone.isValid())
                    session.gone.start();
                else if (session.gone.elapsed() >= m_umuGoneMs)
                    ended.append(it.key());
            }
        }
        // The progress is at the top of the log; the game's own output follows it.
        QFile log(session.logPath);
        QStringList lines;
        if (log.open(QIODevice::ReadOnly))
            lines = QString::fromLocal8Bit(log.read(64 * 1024)).split(u'\n', Qt::SkipEmptyParts);
        bool downloading = false;
        bool running = false;
        for (const QString &line : std::as_const(lines)) {
            if (line.contains(u"Running '"))
                running = true;
            else if (line.contains(u"Downloading") || line.contains(u"Extracting") || line.contains(u"Setting up")
                     || line.contains(u"Verifying"))
                downloading = true;
        }
        if (running) {
            if (session.starting) {
                // The game starts here: what came before was a download, not play.
                session.starting = false;
                session.timer.start();
                changed = true;
            }
            session.progressSeen = true;
            continue;
        }
        if (downloading && !session.starting) {
            session.starting = true;
            session.progressSeen = true;
            changed = true;
        }
        // No download line in the first seconds: umu has what it needs, and the run is play from its start.
        waiting = waiting || session.starting || (!session.progressSeen && session.timer.elapsed() < kUmuProgressSeconds * 1000);
    }
    if (!waiting)
        m_umuPoll.stop();
    if (changed)
        emit startingChanged();
    if (freed)
        emit runningChanged();
    for (const QString &id : std::as_const(ended))
        endUmuGame(id);
}

void GameRunner::endUmuGame(const QString &gameId)
{
    // Its umu-run lives on until the program closes; onFinished() then finds the session isn't its own.
    const Session session = m_sessions.take(gameId);
    const qint64 elapsedMs = qMax<qint64>(0, session.timer.elapsed() - session.gone.elapsed());
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("%1 exited after %2 s; a program is still in its prefix").arg(gameId).arg(elapsedMs / 1000);
    recordSession(gameId, elapsedMs);
    emit runningChanged();
    emit sessionEnded(gameId);
}

QStringList GameRunner::runningManagers() const
{
    QStringList ids;
    for (const QString &key : running()) {
        if (key.startsWith(ModManagers::kKeyPrefix))
            ids.append(key.mid(ModManagers::kKeyPrefix.size()));
    }
    return ids;
}

QString GameRunner::runningTitle(const QString &id) const
{
    if (id.startsWith(PrefixRun::kKeyPrefix) || id.startsWith(WinInstaller::kKeyPrefix))
        return m_sessions.contains(id) ? m_sessions.value(id).emulatorName : id;
    if (id.startsWith(ModManagers::kKeyPrefix)) {
        const auto managers = m_library->store().snapshot().content.modManagers;
        const auto it = managers.constFind(id.mid(ModManagers::kKeyPrefix.size()));
        return it == managers.constEnd() ? id : it->name;
    }
    const Game *game = m_library->game(id);
    return game ? game->title : id;
}

QString GameRunner::runningManagerFor(const QString &gameId) const
{
    const QStringList open = runningManagers();
    if (open.isEmpty())
        return {};
    for (const QVariant &v : m_library->modManagersFor(gameId)) {
        const QVariantMap manager = v.toMap();
        if (open.contains(manager.value(QStringLiteral("id")).toString()))
            return manager.value(QStringLiteral("name")).toString();
    }
    return {};
}

namespace {
// A chosen folder is made before the game ever runs, so there it takes Proton's drive_c.
bool prefixUnmade(const LibraryStore::ManagerPrefix &prefix)
{
    return !QFileInfo(prefix.chosen ? GamePrefix::driveC(prefix.path) : prefix.path).isDir();
}
}

QString GameRunner::missingPrefixGame(const QString &managerId) const
{
    const auto prefix = m_library->store().modManagerPrefix(managerId);
    // With umu, the game's prefix is the one a program run in it would get.
    if (prefix && !prefix->epic && !m_library->store().managerUmuRun().isEmpty()) {
        const Game *game = m_library->gameIncludingHidden(prefix->gameId);
        return game && prefixTarget(*game).problem == PrefixRun::Problem::MissingPrefix ? prefix->gameId : QString();
    }
    // One whose folder isn't available is launchModManager()'s to say.
    return prefix && !prefix->needsUmu && prefixUnmade(*prefix)
            && (!prefix->chosen || GamePrefix::available(prefix->path))
        ? prefix->gameId
        : QString();
}

QString GameRunner::missingPrefixMessage(const QString &managerId) const
{
    const QString gameId = missingPrefixGame(managerId);
    if (gameId.isEmpty())
        return {};
    const QString title = m_library->gameTitle(gameId);
    return m_library->store().modManagerPrefix(managerId)->epic ? tr("Run %1 once first, so Heroic creates its prefix").arg(title)
                                                                 : tr("Run %1 once first, so Proton creates its prefix").arg(title);
}

QString GameRunner::launchModManager(const QString &id)
{
    const LibraryStore &store = m_library->store();
    const auto it = store.snapshot().content.modManagers.constFind(id);
    if (it == store.snapshot().content.modManagers.constEnd())
        return {};
    const ModManager &manager = *it;
    const QString key = ModManagers::kKeyPrefix + id;
    if (m_sessions.contains(key) || m_steamSessions.contains(key))
        return {};
    if (m_library->prefixBatch()->running())
        return tr("Moving prefixes: wait for it to finish, then launch %1.").arg(manager.name);
    if (manager.exe.isEmpty())
        return tr("%1 has no program; choose it in Settings → Mod managers").arg(manager.name);

    const QString home = store.installLocations().home;
    const QString exe = resolveRomFolder(manager.exe, m_dataDir, home);
    const QString startDir = manager.startDir.isEmpty() ? QString() : resolveRomFolder(manager.startDir, m_dataDir, home);
    if (!startDir.isEmpty() && !QFileInfo(startDir).isDir())
        return tr("%1's start folder isn't found: %2").arg(manager.name, startDir);

    if (manager.isProton()) {
        if (!QFileInfo(exe).isFile())
            return tr("%1's program isn't found: %2").arg(manager.name, exe);
        return launchProtonManager(manager, key, exe, startDir);
    }

    static const QRegularExpression flatpakId(QStringLiteral("^[A-Za-z0-9_]+(\\.[A-Za-z0-9_-]+)+$"));
    const bool flatpak = !manager.exe.contains(u'/') && flatpakId.match(manager.exe).hasMatch();
    const QFileInfo program(exe);
    if (!flatpak) {
        if (!program.isFile())
            return tr("%1's program isn't found: %2").arg(manager.name, exe);
        if (!program.isExecutable())
            return tr("%1's program isn't executable; make it executable in its file properties, or with "
                      "chmod +x \"%2\"")
                .arg(manager.name, exe);
    }
    const LaunchOptions::Parts options = LaunchOptions::parse(manager.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(manager.name, options.problem);
    const QString workingDir = !startDir.isEmpty() ? startDir : flatpak ? home : program.absolutePath();
    LaunchCommand command = buildProgramCommand(flatpak ? QStringLiteral("flatpak") : exe, options);
    if (flatpak) {
        // The wrapper, if any, goes first; "run <app id>" follows the program name.
        const qsizetype at = options.wrapper.size();
        QStringList words = QStringList{command.program} + command.arguments;
        words.insert(at + 1, QStringLiteral("run"));
        words.insert(at + 2, manager.exe);
        command.program = words.first();
        command.arguments = words.mid(1);
    }
    return startSession(key, manager.name, command, workingDir, true);
}

QString GameRunner::launchEpicManager(const ModManager &manager, const QString &key, const QString &exe,
                                      const QString &startDir, const HeroicPrefix &prefix, const QString &gameId)
{
    if (!prefix.exists) {
        const Game *game = m_library->game(gameId);
        return tr("Run %1 once first, so Heroic creates its prefix").arg(game ? game->title : gameId);
    }
    if (prefix.wine.bin.isEmpty() || !QFileInfo(prefix.wine.bin).isExecutable())
        return tr("%1's Wine version isn't found: %2; choose another in its Heroic settings")
            .arg(manager.name, prefix.wine.bin.isEmpty() ? prefix.wine.name : prefix.wine.bin);
    const LaunchOptions::Parts options = LaunchOptions::parse(manager.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(manager.name, options.problem);

    // umu-run when it's installed, else `proton run`: both leave the game's prefix as it is.
    const QString umu = prefix.proton ? m_umuProgram.value_or(QStandardPaths::findExecutable(QStringLiteral("umu-run")))
                                      : QString();
    QString steamRoot = m_library->store().snapshot().steam.install.root;
    if (steamRoot.isEmpty())
        steamRoot = m_library->store().installLocations().home + QStringLiteral("/.steam/steam");
    const LaunchCommand command = buildEpicManagerCommand(prefix, exe, options, umu, steamRoot, Umu::gameIdFor(key));
    return startSession(key, manager.name, command, startDir.isEmpty() ? QFileInfo(exe).absolutePath() : startDir, true);
}

QString GameRunner::launchProtonManager(const ModManager &manager, const QString &key, const QString &exe,
                                        const QString &startDir)
{
    const std::optional<LibraryStore::ManagerPrefix> shared = m_library->store().modManagerPrefix(manager.id);
    // Sharing an Epic game's prefix, it has no shortcut: Lattis runs it itself.
    if (shared && shared->epic)
        return launchEpicManager(manager, key, exe, startDir, *shared->epic, shared->gameId);
    const LibrarySnapshot &snapshot = m_library->store().snapshot();
    const QString umuRun = m_library->store().managerUmuRun();
    // The scan's answer decides the Steam sync: bring it up to date when umu came or went since.
    if (snapshot.managerUmu != ManagerUmu::Unused && (snapshot.managerUmu == ManagerUmu::Found) == umuRun.isEmpty())
        m_library->store().refresh();
    if (!umuRun.isEmpty())
        return launchUmuManager(manager, key, exe, startDir, umuRun, shared ? shared->gameId : QString());
    if (snapshot.managerUmu == ManagerUmu::Found)
        return tr("umu-launcher isn't there any more; open %1 again in a moment").arg(manager.name);
    if (snapshot.managerUmu == ManagerUmu::Missing && !snapshot.steam.install.found())
        return tr("%1 needs umu-launcher or Steam to run. %2").arg(manager.name, Umu::missingText());
    if (shared && shared->needsUmu) {
        const Game *game = m_library->game(shared->gameId);
        return tr("Install umu-launcher to run %1 in %2's prefix")
            .arg(manager.name, game ? game->title : shared->gameId);
    }
    if (manager.shortcut == 0 || !manager.inSteam)
        return tr("%1 isn't in Steam; locate it in Settings → Mod managers").arg(manager.name);
    if (m_library->prefixMove()->running())
        return tr("A prefix is being moved; try again once it's done");
    LibraryStore &store = m_library->store();
    QStringList queued = store.snapshot().steamQueued.value(key);
    const bool running = steamRunning();
    // A new shortcut waits for Steam to close; until then Steam can't launch it.
    if (running && queued.contains(SteamSync::kAddShortcut))
        return tr("%1 isn't in Steam yet; restart Steam to add it").arg(manager.name);
    queued.removeAll(SteamSync::kShortcutIcon);
    // Changes to its launch options or Proton version decide which prefix it runs in.
    if (running && !queued.isEmpty())
        return tr("%1 has changes waiting for Steam; restart Steam to apply them").arg(manager.name);
    if (const auto prefix = store.modManagerPrefix(manager.id)) {
        const Game *game = m_library->game(prefix->gameId);
        const QString title = game ? game->title : prefix->gameId;
        if (prefix->chosen && !GamePrefix::available(prefix->path))
            return tr("%1's prefix folder isn't available: %2").arg(title, store.writtenPath(prefix->path));
        if (prefixUnmade(*prefix))
            return tr("Run %1 once first, so Proton creates its prefix").arg(title);
    }
    const QString applied = !queued.isEmpty() && !running ? store.applySteamQueue() : QString();
    const SteamRef steam{SteamShortcuts::gameId(manager.shortcut), manager.shortcut, true};
    if (const QString error = startSteamGame(key, steam); !error.isEmpty())
        return error;
    return applied;
}

QString GameRunner::launchUmuManager(const ModManager &m, const QString &key, const QString &exe,
                                     const QString &startDir, const QString &umuRun, const QString &gameId)
{
    // A copy: writing prefix_dir reloads the file `m` came from.
    const ModManager manager = m;
    if (m_library->prefixMove()->running())
        return tr("A prefix is being moved; try again once it's done");
    const LaunchOptions::Parts options = LaunchOptions::parse(manager.launchOptions);
    if (!options.problem.isEmpty())
        return tr("Can't launch %1: %2").arg(manager.name, options.problem);

    LibraryStore &store = m_library->store();
    PrefixRun::Target target;
    // Its own prefix takes umu's default verb, which creates and upgrades one; a game's is only joined.
    QString verb;
    if (!gameId.isEmpty()) {
        const Game *game = m_library->gameIncludingHidden(gameId);
        if (!game)
            return tr("%1's game is no longer in the library").arg(manager.name);
        target = prefixTarget(*game);
        if (!target.ok())
            return target.problemText;
        verb = PrefixRun::kRunInPrefix;
    } else {
        const Umu::Prefix own = store.modManagerOwnPrefix(manager.id);
        if (own.remember)
            QDir().mkpath(QFileInfo(own.folder).path());
        if (!GamePrefix::available(own.folder))
            return tr("%1's prefix folder isn't available: %2").arg(manager.name, store.writtenPath(own.folder));
        QString problem;
        const QString protonPath =
            Umu::protonPath(store.modManagerOwnProton(manager.id),
                            Umu::versions(store.snapshot().steam, store.installLocations().home), &problem);
        if (protonPath.isEmpty())
            return problem;
        if (own.remember) {
            if (const QString error = store.setModManagerValues(
                    manager.id, {{QStringLiteral("prefix_dir"), store.writtenPath(own.folder)}});
                !error.isEmpty())
                return error;
        }
        QDir().mkdir(own.folder);
        target.gameId = key;
        target.prefixFolder = own.folder;
        target.protonPath = protonPath;
    }
    target.options.env += options.env;
    target.options.wrapper = options.wrapper;
    target.options.args = options.args;
    const Umu::Command command = PrefixRun::command(target, umuRun, exe, verb);
    if (!command.ok())
        return tr("Can't launch %1: %2").arg(manager.name, command.problem);
    // Not the session: with umu-run it holds umu-run alone.
    const QString error = startSession(key, manager.name, command.command,
                                       startDir.isEmpty() ? command.startDir : startDir, false);
    if (!error.isEmpty())
        return error;
    Session &session = m_sessions[key];
    session.umu = true;
    session.prefixFolder = target.prefixFolder;
    session.programIn = gameId;
    if (!gameId.isEmpty())
        joinPrefix(gameId, target.prefixFolder);
    if (!m_umuPoll.isActive())
        m_umuPoll.start();
    return {};
}

QString GameRunner::forceCloseModManager(const QString &id)
{
    return forceClose(ModManagers::kKeyPrefix + id);
}

QString GameRunner::startSession(const QString &gameId, const QString &name, const LaunchCommand &command,
                                 const QString &workingDir, bool followSession)
{
    Session session;
    session.emulatorName = name;
    session.logPath = QStringLiteral("%1/%2.log").arg(launchLogDir(), gameId);
    session.process = new DetachedProcess(this);
    session.process->setFollowSession(followSession);
    session.process->setSessionPollInterval(m_sessionPollMs);
    qCInfo(lcLaunch).noquote() << QStringLiteral("launching %1 with %2: %3")
                                      .arg(gameId, name, Redact::text(command.toString()));
    const QString error = startLogged(session.process, command, workingDir, session.logPath);
    if (!error.isEmpty()) {
        delete session.process;
        qCWarning(lcLaunch).noquote() << QStringLiteral("could not start %1: %2").arg(name, error);
        return tr("Could not start %1: %2").arg(name, error);
    }
    session.timer.start();
    connect(session.process, &DetachedProcess::finished, this,
            [this, gameId, process = session.process](int exitCode, bool crashed) {
                onFinished(gameId, process, exitCode, crashed);
            });
    m_sessions.insert(gameId, session);
    emit runningChanged();
    emit sessionStarted(gameId);
    return {};
}

void GameRunner::onFinished(const QString &gameId, DetachedProcess *process, int exitCode, bool crashed)
{
    process->deleteLater();
    // A umu game whose session ended before its umu-run did.
    if (m_sessions.value(gameId).process != process)
        return;
    const Session session = m_sessions.take(gameId);
    if (session.starting)
        emit startingChanged();
    const qint64 elapsedMs = session.timer.elapsed();
    const qint64 seconds = elapsedMs / 1000;
    const QString how = crashed ? QStringLiteral("was ended by signal %1").arg(exitCode)
                                : QStringLiteral("exited with code %1").arg(exitCode);
    qCInfo(lcLaunch).noquote() << QStringLiteral("%1 (%2) %3 after %4 s").arg(session.emulatorName, gameId, how).arg(seconds);

    // umu's own words about it aren't ours to show.
    const bool noInternet =
        session.umu && !session.forceClosed && (crashed || exitCode != 0) && umuHadNoInternet(session.logPath);
    if (noInternet) {
        umuFailed(runningTitle(gameId), tr("umu has no internet"),
                  tr("umu-launcher has to download Proton and its runtime the first time it runs, and it can't reach "
                     "the internet. Connect, then start it again. Once they are downloaded it also works offline."));
    } else if (!session.forceClosed && (crashed || exitCode != 0) && seconds < kQuickExitSeconds) {
        for (const QString &line : lastLines(session.logPath, 20))
            qCWarning(lcLaunch).noquote() << QStringLiteral("%1: %2").arg(session.emulatorName, Redact::text(line));
        qCWarning(lcLaunch).noquote() << "full output in" << session.logPath;
        emit message(tr("%1 closed right away").arg(session.emulatorName),
                     tr("Couldn't launch %1").arg(runningTitle(gameId)), openLogAction(session.logPath));
    } else if (session.starting) {
        qCInfo(lcLaunch).noquote() << QStringLiteral("ended while umu was still downloading; not counted");
    } else if (session.held) {
        qCInfo(lcLaunch).noquote() << QStringLiteral("ended while waiting for the prefix; not counted");
    } else if (gameId.startsWith(ModManagers::kKeyPrefix)) {
        // A manager keeps no play time, last played or history.
    } else {
        recordSession(gameId, elapsedMs);
    }
    emit runningChanged();
    emit sessionEnded(gameId);
}

void GameRunner::recordSession(const QString &gameId, qint64 elapsedMs)
{
    if (elapsedMs / 1000 < m_settings.minSessionSeconds) {
        qCInfo(lcLaunch).noquote() << QStringLiteral("shorter than min_session_seconds (%1); not counted")
                                          .arg(m_settings.minSessionSeconds);
        return;
    }
    const QString error = m_library->recordPlaySession(gameId, sessionMinutes(elapsedMs), QDateTime::currentDateTime());
    if (!error.isEmpty())
        emit message(error, tr("Couldn't save the play session"));
}

QString GameRunner::openEmulator(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    if (const SteamRef steam = steamRefOf(*game))
        return runSteam({QStringLiteral("steam://nav/games/details/%1").arg(steam.runId)}, true);
    if (game->platform == kEpicPlatform)
        return openHeroic();
    if (game->platform == kLinuxPlatform)
        return tr("A Linux game has no emulator or Steam page to open");
    if (!game->rom)
        return tr("Opening %1 is not implemented yet").arg(game->platformName);
    QString emulatorId;
    if (const QString problem = chooseEmulator(gameId, &emulatorId); !problem.isEmpty())
        return problem;
    const EmulatorDef *emulator = Emulators::find(m_library->emulators(), emulatorId);
    const LaunchCommand command = buildLaunchCommand(*emulator, m_library->installs().value(emulatorId), {});
    qCInfo(lcLaunch).noquote()
        << QStringLiteral("opening %1: %2").arg(emulator->name, Redact::text(command.toString()));

    // Watched only to reap it when it exits; its time isn't the game's.
    auto *process = new DetachedProcess(this);
    const QString error = startLogged(process, command, QDir::homePath(),
                                      QStringLiteral("%1/%2.log").arg(launchLogDir(), emulatorId));
    if (!error.isEmpty()) {
        delete process;
        return tr("Could not start %1: %2").arg(emulator->name, error);
    }
    connect(process, &DetachedProcess::finished, this, [this, process, gameId] {
        process->deleteLater();
        emit emulatorExited(gameId);
    });
    return {};
}

QString GameRunner::openFolder(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    const bool steam = (game->platform == kSteamPlatform && GameId::steamAppId(game->id) > 0)
                       || game->platform == kEpicPlatform;
    const bool proton = runsProgram(game->platform);
    if (!game->rom && !steam && !proton)
        return tr("Opening the folder of %1 games is not implemented yet").arg(game->platformName);
    const bool folderOnly = proton && !game->installed && QFileInfo(game->installDir).isDir();
    if (!game->installed && !folderOnly)
        return proton ? missingProgram(*game) : steam ? tr("%1 isn't installed").arg(game->title) : missingRom(*game);
    if (!game->flatpak.isEmpty()) {
        const QString folder = Flatpak::appDir(m_library->store().installLocations().home, game->flatpak);
        if (!QFileInfo(folder).isDir())
            return tr("%1 has no folder yet; it's made when the game first runs").arg(game->title);
        if (!::openUrl(QUrl::fromLocalFile(folder)))
            return tr("Could not open %1").arg(folder);
        return {};
    }
    const QString folder = proton ? (!game->installDir.isEmpty() ? game->installDir : QFileInfo(game->exe).absolutePath())
                         : steam  ? game->installDir
                                  : QFileInfo(game->romPath).absolutePath();
    if (proton && !QFileInfo(folder).isDir())
        return tr("%1's folder isn't found: %2").arg(game->title, folder);
    if (!::openUrl(QUrl::fromLocalFile(folder)))
        return tr("Could not open %1").arg(folder);
    return {};
}

namespace {
// A save location's folder: itself, or the folder of a save file.
QString folderOf(const QString &path)
{
    const QFileInfo info(path);
    if (info.isDir())
        return path;
    return info.exists() ? info.absolutePath() : QString();
}
}

QString GameRunner::saveFolder(const QString &gameId) const
{
    if (const QString own = ownSaveFolder(gameId); !own.isEmpty())
        return own;
    return guessedSaveFolder(gameId);
}

QString GameRunner::ownSaveFolder(const QString &gameId) const
{
    const LibraryStore &store = m_library->store();
    const QString home = store.installLocations().home;
    // A Flatpak game's `~` is the sandbox's folder first, as the save finder looks in both.
    QStringList homes{home};
    if (const Game *game = m_library->game(gameId); game && !game->flatpak.isEmpty())
        homes.prepend(Flatpak::appDir(home, game->flatpak));
    for (const QString &own : store.snapshot().content.games.value(gameId).savePaths) {
        for (const QString &from : std::as_const(homes)) {
            if (const QString folder = folderOf(resolveRomFolder(own, m_dataDir, from)); !folder.isEmpty())
                return folder;
        }
    }
    return {};
}

QString GameRunner::guessedSaveFolder(const QString &gameId) const
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    const LibraryStore &store = m_library->store();
    const QString home = store.installLocations().home;
    const auto isDir = [](const QString &path) { return !path.isEmpty() && QFileInfo(path).isDir(); };

    if (game->rom) {
        QString emulatorId;
        chooseEmulator(gameId, &emulatorId);
        const EmulatorDef *emulator =
            Emulators::find(m_library->emulators(), emulatorId.isEmpty() ? missingEmulator(gameId) : emulatorId);
        if (!emulator)
            return {};
        if (!emulator->savesBesideRom.isEmpty() && game->installed) {
            if (const QString folder = QFileInfo(game->romPath).absolutePath(); isDir(folder))
                return folder;
        }
        const EmulatorInstall install = m_library->installs().value(emulator->id);
        if (!install.found())
            return {};
        for (const QString &path : Emulators::installPaths(emulator->saves, install, home)) {
            if (isDir(path))
                return path;
        }
        return {};
    }
    const QStringList prefixes = game->platform == kProtonPlatform
        ? QStringList{m_library->protonPrefix(game->id)}
        : game->platform == kSteamPlatform
            ? GamePrefix::folders(GamePrefix::owner(*game), store.snapshot().steam.libraries)
            : QStringList();
    for (const QString &prefix : prefixes) {
        if (prefix.isEmpty())
            continue;
        const QString drive = GamePrefix::driveC(prefix);
        const QString user = GamePrefix::user(drive, qEnvironmentVariable("USER"));
        if (const QString path = drive + QStringLiteral("/users/") + user; isDir(path))
            return path;
    }
    return {};
}

QString GameRunner::openSaveFolder(const QString &gameId)
{
    const Game *game = m_library->game(gameId);
    if (!game)
        return {};
    const QString title = game->title;
    auto open = [this, title](const QString &folder) -> QString {
        if (folder.isEmpty())
            return tr("%1's save folder isn't found; add its save location in its properties").arg(title);
        if (!::openUrl(QUrl::fromLocalFile(folder)))
            return tr("Could not open %1").arg(folder);
        return {};
    };
    if (const QString own = ownSaveFolder(gameId); !own.isEmpty())
        return open(own);
    // An emulator's guessed folder is where its saves are; for other games the found saves come first,
    // and finding them reads the manifest's index, so the folder opens a moment later.
    if (game->rom || !m_findSaves)
        return open(guessedSaveFolder(gameId));
    m_findSaves(gameId, [this, gameId, open](const QStringList &paths) {
        QString folder;
        for (const QString &path : paths) {
            if (folder = folderOf(path); !folder.isEmpty())
                break;
        }
        if (folder.isEmpty())
            folder = guessedSaveFolder(gameId);
        if (const QString error = open(folder); !error.isEmpty())
            emit message(error, tr("Couldn't open the save folder"));
    });
    return {};
}

QString GameRunner::shownPath(const QString &path) const
{
    return m_library->store().writtenPath(path);
}

bool GameRunner::openUrl(const QUrl &url) const
{
    return ::openUrl(url);
}

QString GameRunner::openDataFolder()
{
    if (!::openUrl(QUrl::fromLocalFile(m_dataDir)))
        return tr("Could not open %1").arg(m_dataDir);
    return {};
}

QString GameRunner::openPath(const QString &path)
{
    const QString expanded = Paths::expandHome(path, QDir::homePath());
    if (!QFileInfo::exists(expanded))
        return tr("%1 doesn't exist yet").arg(path);
    if (!::openUrl(QUrl::fromLocalFile(expanded)))
        return tr("Could not open %1").arg(path);
    return {};
}

void GameRunner::makeReport(const QString &log)
{
    m_logPool.start([this, log] {
        AppLog::prepareThread();
        CrashReport::Options options;
        options.log = log;
        const CrashReport::Result result = CrashReport::make(options);
        QMetaObject::invokeMethod(
            this, [this, log, result] { emit reportMade(log, result.path, result.error); }, Qt::QueuedConnection);
    });
}

void GameRunner::revealPath(const QString &path)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("/org/freedesktop/FileManager1"),
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("ShowItems"));
    message << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000), this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, path] {
        watcher->deleteLater();
        if (watcher->isError())
            ::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
    });
}

bool GameRunner::folderExists(const QString &path) const
{
    return QFileInfo(Paths::expandHome(path, QDir::homePath())).isDir();
}

QString GameRunner::problemFile(const QString &message) const
{
    return Problems::fileNamed(m_dataDir, message);
}

QString GameRunner::openFile(const QString &path)
{
    // xdg-open starts a Terminal=true editor without a terminal, so it inherits the launcher's:
    // the Linux console when started from the desktop.
    const QStringList env = programEnvironment(QProcess::systemEnvironment());
    if (const QString entry = defaultDesktopFile(path, env); !entry.isEmpty())
        if (const QStringList command = terminalEntryCommand(entry, path); !command.isEmpty())
            if (startInTerminal(command, env))
                return {};
    if (!::openUrl(QUrl::fromLocalFile(path)))
        return path;
    return {};
}
