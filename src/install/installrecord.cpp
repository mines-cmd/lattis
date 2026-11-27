#include "installrecord.h"
#include "tomlrecords.h"

#include <QFileInfo>

namespace InstallRecords {
namespace {
const TomlRecords<InstallRecord> &file()
{
    static const TomlRecords<InstallRecord> file{
        QStringLiteral("installs.toml"),
        "# What Lattis installed on this computer; written by the app.",
        {{"route", &InstallRecord::route},
         {"file", &InstallRecord::file},
         {"tag", &InstallRecord::tag},
         {"prerelease", &InstallRecord::prerelease},
         {"sha256", &InstallRecord::sha256},
         {"asset_id", &InstallRecord::assetId},
         {"asset_date", &InstallRecord::assetDate},
         {"installed", &InstallRecord::installed},
         {"desktop", &InstallRecord::desktop},
         {"icon", &InstallRecord::icon}},
        [](const InstallRecord &r) { return !r.route.isEmpty() && !r.file.isEmpty(); }};
    return file;
}
}

QString path(const QString &stateDir)
{
    return stateDir + QStringLiteral("/installs.toml");
}

Parsed<Records> parse(const QByteArray &bytes)
{
    return file().parse(bytes);
}

Parsed<Records> read(const QString &path)
{
    return file().read(path);
}

bool write(const QString &path, const Records &records, QString *error)
{
    return file().write(path, records, error);
}

bool stillThere(const InstallRecord &record, const QSet<QString> &userFlatpaks)
{
    if (record.route == QLatin1String("flatpak"))
        return userFlatpaks.contains(record.file);
    return record.route == QLatin1String("appimage") && QFileInfo(record.file).isFile();
}
}

namespace GameUpdateRecords {
namespace {
const TomlRecords<GameUpdateRecord> &file()
{
    static const TomlRecords<GameUpdateRecord> file{
        QStringLiteral("game-updates.toml"),
        "# The AppImage builds of games Lattis checks for updates on this computer; written by the app.",
        {{"file", &GameUpdateRecord::file},
         {"size", &GameUpdateRecord::size},
         {"sha256", &GameUpdateRecord::sha256},
         {"asset_id", &GameUpdateRecord::assetId},
         {"asset_date", &GameUpdateRecord::assetDate},
         {"tag", &GameUpdateRecord::tag},
         {"checked", &GameUpdateRecord::checked}},
        [](const GameUpdateRecord &r) { return !r.file.isEmpty(); }};
    return file;
}
}

QString path(const QString &stateDir)
{
    return stateDir + QStringLiteral("/game-updates.toml");
}

Parsed<Records> parse(const QByteArray &bytes)
{
    return file().parse(bytes);
}

Parsed<Records> read(const QString &path)
{
    return file().read(path);
}

bool write(const QString &path, const Records &records, QString *error)
{
    return file().write(path, records, error);
}
}
