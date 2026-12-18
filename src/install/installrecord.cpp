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
         {"icon", &InstallRecord::icon},
         {"skipped", &InstallRecord::skipped},
         {"prereleases", &InstallRecord::prereleases},
         {"nightlies", &InstallRecord::nightlies}},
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

Channel channelOf(const InstallRecord *record, bool definitionPrereleases)
{
    Channel channel;
    channel.prereleases = record && record->prereleases ? *record->prereleases : definitionPrereleases;
    channel.nightlies = channel.prereleases && record && record->nightlies;
    return channel;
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
         {"checked", &GameUpdateRecord::checked},
         {"skipped", &GameUpdateRecord::skipped}},
        // A skip made before the first check has no file yet.
        [](const GameUpdateRecord &r) { return !r.file.isEmpty() || !r.skipped.isEmpty(); }};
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

namespace FoundUpdateRecords {
namespace {
const TomlRecords<FoundUpdateRecord> &file()
{
    static const TomlRecords<FoundUpdateRecord> file{
        QStringLiteral("found-updates.toml"),
        "# The newer releases the last update check found; written by the app.",
        {{"tag", &FoundUpdateRecord::tag},
         {"date", &FoundUpdateRecord::date},
         {"notes", &FoundUpdateRecord::notes},
         {"prerelease", &FoundUpdateRecord::prerelease},
         {"asset_id", &FoundUpdateRecord::assetId},
         {"asset_name", &FoundUpdateRecord::assetName},
         {"asset_url", &FoundUpdateRecord::assetUrl},
         {"asset_size", &FoundUpdateRecord::size},
         {"asset_sha256", &FoundUpdateRecord::sha256},
         {"asset_date", &FoundUpdateRecord::assetDate},
         {"url", &FoundUpdateRecord::url}},
        [](const FoundUpdateRecord &r) { return !r.assetUrl.isEmpty(); }};
    return file;
}
}

QString path(const QString &stateDir)
{
    return stateDir + QStringLiteral("/found-updates.toml");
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
