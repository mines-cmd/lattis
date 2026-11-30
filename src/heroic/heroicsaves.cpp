#include "heroicsaves.h"
#include "paths.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

namespace HeroicSaves {
namespace {
QJsonObject readObject(const QString &path, QStringList &warnings)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    QJsonParseError error;
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &error);
    if (!doc.isObject()) {
        warnings.append(QStringLiteral("%1: not a JSON object").arg(path));
        return {};
    }
    return doc.object();
}

QString expandedPrefix(const QJsonObject &own, const QJsonObject &defaults)
{
    QString prefix = own.value(QLatin1String("winePrefix")).toString();
    if (prefix.isEmpty())
        prefix = defaults.value(QLatin1String("winePrefix")).toString();
    return prefix.isEmpty() ? QString() : QDir::cleanPath(Paths::expandHome(prefix, QDir::homePath()));
}

QString wineType(const QJsonObject &settings)
{
    return settings.value(QLatin1String("wineVersion")).toObject().value(QLatin1String("type")).toString();
}
}

HeroicSavesInfo read(const QString &root, const QString &appName, const QString &systemUser)
{
    HeroicSavesInfo info;

    const QJsonObject own = readObject(root + QStringLiteral("/GamesConfig/") + appName + QStringLiteral(".json"),
                                       info.warnings)
                                .value(appName)
                                .toObject();
    const QJsonObject defaults = readObject(root + QStringLiteral("/config.json"), info.warnings)
                                     .value(QLatin1String("defaultSettings"))
                                     .toObject();

    info.prefix = expandedPrefix(own, defaults);

    QString type = wineType(own);
    if (type.isEmpty())
        type = wineType(defaults);
    const QJsonValue sync = own.contains(QLatin1String("autoSyncSaves")) ? own.value(QLatin1String("autoSyncSaves"))
                                                                         : defaults.value(QLatin1String("autoSyncSaves"));
    info.autoSync = sync.toBool();
    info.native = readObject(root + QStringLiteral("/legendaryConfig/legendary/installed.json"), info.warnings)
                      .value(appName)
                      .toObject()
                      .value(QLatin1String("platform"))
                      .toString()
                      .compare(QLatin1String("linux"), Qt::CaseInsensitive)
                  == 0;
    info.wineUser = type == QLatin1String("proton") ? QStringLiteral("steamuser") : systemUser;

    const QString metadataPath = root + QStringLiteral("/legendaryConfig/legendary/metadata/") + appName
        + QStringLiteral(".json");
    info.cloudSaveFolder = readObject(metadataPath, info.warnings)
                               .value(QLatin1String("metadata"))
                               .toObject()
                               .value(QLatin1String("customAttributes"))
                               .toObject()
                               .value(QLatin1String("CloudSaveFolder"))
                               .toObject()
                               .value(QLatin1String("value"))
                               .toString()
                               .trimmed();
    return info;
}

QString prefix(const QString &root, const QString &appName)
{
    QStringList warnings;
    return expandedPrefix(
        readObject(root + QStringLiteral("/GamesConfig/") + appName + QStringLiteral(".json"), warnings)
            .value(appName)
            .toObject(),
        readObject(root + QStringLiteral("/config.json"), warnings).value(QLatin1String("defaultSettings")).toObject());
}

QString ownPrefix(const QString &root, const QString &appName)
{
    QStringList warnings;
    const auto prefixOf = [&](const QJsonObject &settings) {
        const QString prefix = settings.value(QLatin1String("winePrefix")).toString();
        return prefix.isEmpty() ? QString() : QDir::cleanPath(Paths::expandHome(prefix, QDir::homePath()));
    };
    const QString own = prefixOf(readObject(root + QStringLiteral("/GamesConfig/") + appName + QStringLiteral(".json"),
                                            warnings)
                                     .value(appName)
                                     .toObject());
    if (own.isEmpty())
        return {};
    const QJsonObject defaults = readObject(root + QStringLiteral("/config.json"), warnings)
                                     .value(QLatin1String("defaultSettings"))
                                     .toObject();
    if (prefixOf(defaults) == own)
        return {};
    const QDir configs(root + QStringLiteral("/GamesConfig"));
    for (const QString &name : configs.entryList({QStringLiteral("*.json")}, QDir::Files)) {
        const QString other = name.chopped(5);
        if (other != appName
            && prefixOf(readObject(configs.filePath(name), warnings).value(other).toObject()) == own)
            return {};
    }
    return own;
}

QString expandCloudSaveFolder(const QString &folder, const QString &prefix, const QString &wineUser,
                              const QString &installDir)
{
    if (folder.isEmpty())
        return {};
    const QString user = prefix.isEmpty() ? QString() : prefix + QStringLiteral("/drive_c/users/") + wineUser;

    QString result;
    bool resolved = true;
    static const QRegularExpression variable(QStringLiteral("\\{([^{}]*)\\}"));
    qsizetype last = 0;
    for (auto it = variable.globalMatch(folder); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        result += folder.mid(last, match.capturedStart() - last);
        last = match.capturedEnd();

        const QString name = match.captured(1).toLower();
        QString value;
        if (name == QLatin1String("appdata") && !user.isEmpty())
            value = user + QStringLiteral("/AppData/Local");
        else if (name == QLatin1String("userdir") && !user.isEmpty())
            value = user + QStringLiteral("/Documents");
        else if (name == QLatin1String("usersavedgames") && !user.isEmpty())
            value = user + QStringLiteral("/Saved Games");
        else if (name == QLatin1String("installdir"))
            value = installDir;
        else if (name == QLatin1String("epicid"))
            value = QStringLiteral("*");
        if (value.isEmpty())
            resolved = false;
        result += value;
    }
    result += folder.mid(last);

    if (!resolved)
        return {};
    return QDir::cleanPath(result.replace(u'\\', u'/'));
}
}
