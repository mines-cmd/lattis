#include "launchcommand.h"

#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>

#include <algorithm>
#include <optional>

namespace {
QString quoted(const QString &arg)
{
    static const QString kSafe = QStringLiteral("-_./=:+,@%");
    const bool safe = !arg.isEmpty() && std::all_of(arg.cbegin(), arg.cend(), [](QChar c) {
        return c.isLetterOrNumber() || kSafe.contains(c);
    });
    if (safe)
        return arg;
    QString out = arg;
    out.replace(u'\'', QLatin1String("'\\''"));
    return u'\'' + out + u'\'';
}
}

QString LaunchCommand::toString() const
{
    QStringList parts;
    for (const auto &[name, value] : env)
        parts.append(name + u'=' + quoted(value));
    parts.append(quoted(program));
    for (const QString &arg : arguments)
        parts.append(quoted(arg));
    return parts.join(u' ');
}

LaunchCommand buildProgramCommand(const QString &exe, const LaunchOptions::Parts &options)
{
    const QStringList words = options.wrapper + QStringList{exe} + options.args;
    return {words.first(), words.mid(1), options.env};
}

LaunchCommand buildFlatpakCommand(const QString &flatpak, const QString &appId, const LaunchOptions::Parts &options)
{
    QStringList words = options.wrapper + QStringList{flatpak, QStringLiteral("run")};
    for (const auto &[name, value] : options.env)
        words.append(QStringLiteral("--env=%1=%2").arg(name, value));
    words.append(appId);
    words += options.args;
    return {words.first(), words.mid(1), {}};
}

LaunchCommand buildEpicManagerCommand(const HeroicPrefix &prefix, const QString &exe,
                                      const LaunchOptions::Parts &options, const QString &umu,
                                      const QString &steamRoot, const QString &umuGameId)
{
    QList<std::pair<QString, QString>> env = prefix.environment;
    if (prefix.esync)
        env.append({QStringLiteral("WINEESYNC"), QStringLiteral("1")});
    if (prefix.fsync)
        env.append({QStringLiteral("WINEFSYNC"), QStringLiteral("1")});

    QStringList launcher;
    if (prefix.proton) {
        const QString protonPath = QFileInfo(prefix.wine.bin).absolutePath();
        if (!umu.isEmpty()) {
            env.append({{QStringLiteral("WINEPREFIX"), prefix.path},
                        {QStringLiteral("PROTONPATH"), protonPath},
                        {QStringLiteral("GAMEID"), umuGameId},
                        {QStringLiteral("STORE"), QStringLiteral("egs")}});
            launcher = {umu};
        } else {
            env.append({QStringLiteral("STEAM_COMPAT_DATA_PATH"), prefix.path});
            if (!steamRoot.isEmpty())
                env.append({QStringLiteral("STEAM_COMPAT_CLIENT_INSTALL_PATH"), steamRoot});
            env.append({{QStringLiteral("SteamGameId"), QStringLiteral("0")},
                        {QStringLiteral("SteamAppId"), QStringLiteral("0")}});
            launcher = {prefix.wine.bin, QStringLiteral("run")};
        }
    } else {
        env.append({QStringLiteral("WINEPREFIX"), prefix.path});
        launcher = {prefix.wine.bin};
    }

    // The manager's own variables win over the game's.
    for (const auto &[name, value] : options.env) {
        env.removeIf([&](const auto &e) { return e.first == name; });
        env.append({name, value});
    }
    const QStringList words = options.wrapper + launcher + QStringList{exe} + options.args;
    return {words.first(), words.mid(1), env};
}

namespace {
std::optional<QString> g_platformTheme;
}

void restorePlatformTheme(const std::optional<QString> &original)
{
    g_platformTheme = original;
}

QProcessEnvironment childEnvironment()
{
    QProcessEnvironment out;
    for (const QString &var : programEnvironment(QProcess::systemEnvironment())) {
        const qsizetype eq = var.indexOf(u'=');
        out.insert(var.left(eq), var.mid(eq + 1));
    }
    return out;
}

bool openUrl(const QUrl &url)
{
    QProcess process;
    process.setProgram(QStringLiteral("xdg-open"));
    process.setArguments({QString::fromLatin1(url.toEncoded())});
    process.setProcessEnvironment(childEnvironment());
    process.setStandardOutputFile(QProcess::nullDevice());
    process.setStandardErrorFile(QProcess::nullDevice());
    return process.startDetached();
}

QStringList programEnvironment(const QStringList &environment, const QList<std::pair<QString, QString>> &env)
{
    QString appDir;
    for (const QString &var : environment) {
        if (var.startsWith(QLatin1String("APPDIR=")))
            appDir = QDir::cleanPath(var.mid(7));
    }
    static const QStringList appImageOwn = {QStringLiteral("APPDIR"), QStringLiteral("APPIMAGE"),
                                            QStringLiteral("ARGV0"), QStringLiteral("OWD")};
    const auto inAppDir = [&](const QString &path) {
        const QString clean = QDir::cleanPath(path);
        return clean == appDir || clean.startsWith(appDir + u'/');
    };

    QStringList out;
    for (const QString &var : environment) {
        const qsizetype eq = var.indexOf(u'=');
        const QString name = var.left(eq);
        if (eq <= 0 || std::any_of(env.cbegin(), env.cend(), [&](const auto &e) { return e.first == name; }))
            continue;
        if (g_platformTheme && name == QLatin1String("QT_QPA_PLATFORMTHEME")) {
            if (!g_platformTheme->isEmpty())
                out.append(name + u'=' + *g_platformTheme);
            continue;
        }
        if (appDir.isEmpty() || appDir == u'/') {
            out.append(var);
            continue;
        }
        if (appImageOwn.contains(name))
            continue;
        const QStringList paths = var.mid(eq + 1).split(u':');
        if (std::none_of(paths.cbegin(), paths.cend(), inAppDir)) {
            out.append(var);
            continue;
        }
        QStringList kept;
        for (const QString &path : paths) {
            if (!path.isEmpty() && !inAppDir(path))
                kept.append(path);
        }
        if (!kept.isEmpty())
            out.append(name + u'=' + kept.join(u':'));
    }
    for (const auto &[name, value] : env)
        out.append(name + u'=' + value);
    return out;
}

LaunchCommand buildLaunchCommand(const EmulatorDef &emulator, const EmulatorInstall &install, const QString &romPath,
                                 const QStringList &gameArgs)
{
    QStringList exe;
    if (install.kind == EmulatorInstall::Kind::Flatpak)
        exe = {QStringLiteral("flatpak"), QStringLiteral("run"), install.program};
    else
        exe = {install.program};

    static const QRegularExpression romPlaceholder(QStringLiteral("\\{rom(dir)?\\}"));
    const QString romDir = QFileInfo(romPath).absolutePath();
    // One pass, so a folder or file named "{rom}" isn't expanded again.
    const auto expand = [&](const QString &arg) {
        QString out;
        qsizetype from = 0;
        for (const QRegularExpressionMatch &m : romPlaceholder.globalMatch(arg)) {
            out += QStringView(arg).mid(from, m.capturedStart() - from);
            out += m.capturedLength(1) > 0 ? romDir : romPath;
            from = m.capturedEnd();
        }
        return out + QStringView(arg).mid(from);
    };
    // Without a ROM, the arguments for it go too: {rom} or {romdir} and those between {args} (or {exe})
    // and it, like Dolphin's `-b -e {rom}`.
    qsizetype skipFrom = emulator.command.size();
    qsizetype skipTo = -1;
    if (romPath.isEmpty()) {
        for (qsizetype i = 0; i < emulator.command.size(); ++i) {
            const QString &arg = emulator.command.at(i);
            if (arg == QLatin1String("{exe}") || arg == QLatin1String("{args}"))
                skipFrom = i + 1;
            else if (arg.contains(romPlaceholder)) {
                skipTo = i;
                break;
            }
        }
    }
    QStringList all;
    for (qsizetype i = 0; i < emulator.command.size(); ++i) {
        const QString &arg = emulator.command.at(i);
        if (i >= skipFrom && i <= skipTo)
            continue;
        if (arg == QLatin1String("{exe}"))
            all += exe;
        else if (arg == QLatin1String("{args}"))
            all += emulator.args + gameArgs;
        else if (romPath.isEmpty() && arg.contains(romPlaceholder))
            continue;
        else
            all.append(expand(arg));
    }

    LaunchCommand out;
    if (!all.isEmpty())
        out.program = all.takeFirst();
    out.arguments = all;
    return out;
}
