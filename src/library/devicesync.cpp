#include "devicesync.h"

#include "atomicwrite.h"
#include "paths.h"
#include "problems.h"
#include "suggestion.h"
#include "tomlpatch.h"
#include "tomlsection.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSysInfo>
#include <QUuid>

#include <algorithm>
#include <sstream>

namespace {
QDateTime toDateTime(const toml::date_time &v)
{
    const QTimeZone zone = v.offset ? QTimeZone::fromSecondsAheadOfUtc(v.offset->minutes * 60)
                                    : QTimeZone(QTimeZone::LocalTime);
    return QDateTime(QDate(v.date.year, v.date.month, v.date.day), QTime(v.time.hour, v.time.minute, v.time.second),
                     zone);
}

QString isoText(const QDateTime &time)
{
    const QDateTime whole = time.addMSecs(-time.time().msec());
    return whole.toOffsetFromUtc(whole.offsetFromUtc()).toString(Qt::ISODate);
}

QByteArray quoted(const QString &text)
{
    std::ostringstream out;
    out << toml::value<std::string>(text.toStdString());
    return QByteArray::fromStdString(out.str());
}

bool readFile(const QString &path, QByteArray *bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    *bytes = file.readAll();
    return true;
}

bool plainName(const QString &name)
{
    return !name.isEmpty() && !name.startsWith(u'.') && QFileInfo(name).fileName() == name;
}

bool isSteamGame(const QString &id)
{
    return id.startsWith(QLatin1String("steam-")) && plainName(id);
}

// A device.toml that reads and has a schema this version knows.
bool readDevice(const QString &folder, const QString &id, DeviceSync::Device *out, QStringList *log)
{
    const QString file = DeviceSync::deviceFolder(folder, id) + QStringLiteral("/device.toml");
    const QString display = QStringLiteral("lattis-sync/%1/device.toml").arg(id);
    QByteArray bytes;
    if (!readFile(file, &bytes))
        return false;
    toml::table table;
    QStringList warnings;
    if (!parseToml(bytes, display, &table, &warnings)) {
        if (log)
            *log += warnings;
        return false;
    }
    const auto *schema = table.get_as<int64_t>(std::string_view("schema"));
    if (!schema || schema->get() != DeviceSync::kSchema) {
        if (log)
            log->append(QStringLiteral("%1: schema is not %2, skipped").arg(display).arg(DeviceSync::kSchema));
        return false;
    }
    out->id = id;
    out->name.clear();
    out->written = {};
    if (const auto *name = table.get_as<std::string>(std::string_view("name")))
        out->name = QString::fromStdString(name->get());
    if (const auto *written = table.get(std::string_view("written")); written && written->is_date_time())
        out->written = toDateTime(written->as_date_time()->get());
    return true;
}
}

Parsed<SyncSettings> parseSyncSettings(const QByteArray &bytes, const QString &displayPath, const QString &home)
{
    const TomlSection section(bytes, displayPath, "sync");
    Parsed<SyncSettings> out{section.ok, {}, section.warnings};
    if (!section.table)
        return out;

    const QStringList known = {QStringLiteral("folder"), QStringLiteral("device_name"), QStringLiteral("since")};
    for (auto &&[k, node] : *section.table) {
        const QString key = toQString(k.str());
        if (key == known.at(0) || key == known.at(1)) {
            const auto *text = node.as_string();
            if (!text) {
                out.warnings.append(QStringLiteral("%1: %2 must be text").arg(section.where(node), key));
                continue;
            }
            const QString value = toQString(text->get()).trimmed();
            if (key == known.at(0))
                out.value.folder = Paths::expandHome(value, home);
            else
                out.value.deviceName = value;
        } else if (key == known.at(2)) {
            if (node.is_date_time())
                out.value.since = toDateTime(node.as_date_time()->get());
            else
                out.warnings.append(QStringLiteral("%1: since must be a date and time with its offset")
                                        .arg(section.where(node)));
        } else {
            out.warnings.append(
                QStringLiteral("%1: unknown key %2%3").arg(section.where(node), key, suggestion(key, known)));
        }
    }
    return out;
}

namespace DeviceSync {
QString root(const QString &folder)
{
    return folder + QStringLiteral("/lattis-sync");
}

QString deviceFolder(const QString &folder, const QString &deviceId)
{
    return root(folder) + u'/' + deviceId;
}

QString historyFile(const QString &folder, const QString &deviceId, const QString &gameId)
{
    return deviceFolder(folder, deviceId) + QStringLiteral("/history/") + gameId + QStringLiteral(".toml");
}

QString deviceId(const QString &stateDir)
{
    if (stateDir.isEmpty())
        return {};
    const QString file = stateDir + QStringLiteral("/device.toml");
    QByteArray bytes;
    if (readFile(file, &bytes)) {
        toml::table table;
        QStringList ignored;
        if (parseToml(bytes, QStringLiteral("device.toml"), &table, &ignored)) {
            if (const auto *id = table.get_as<std::string>(std::string_view("id"))) {
                const QString value = QString::fromStdString(id->get());
                if (plainName(value))
                    return value;
            }
        }
    }
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QDir().mkpath(stateDir);
    const QByteArray text = "# This device's id for Sync with other devices. Never copied or shown.\nid = " + quoted(id)
        + "\n";
    return writeAtomically(file, text).isEmpty() ? id : QString();
}

QString defaultName()
{
    const QString host = QSysInfo::machineHostName();
    return host.isEmpty() || host == QLatin1String("localhost") ? QStringLiteral("This computer") : host;
}

QString thisName(const SyncSettings &settings)
{
    return settings.deviceName.isEmpty() ? defaultName() : settings.deviceName;
}

QString writeDevice(const QString &folder, const QString &deviceId, const QString &name)
{
    QDir().mkpath(deviceFolder(folder, deviceId));
    const QByteArray text = "name = " + quoted(name) + "\nschema = " + QByteArray::number(kSchema)
        + "\nwritten = " + isoText(QDateTime::currentDateTime()).toUtf8() + "\n";
    const QString file = deviceFolder(folder, deviceId) + QStringLiteral("/device.toml");
    if (const QString error = writeAtomically(file, text); !error.isEmpty())
        return QStringLiteral("Could not save %1: %2").arg(file, error);
    return {};
}

QList<Device> readDevices(const QString &folder, const QString &ownId, QStringList *log)
{
    QList<Device> out;
    if (folder.isEmpty())
        return out;
    const QStringList names = QDir(root(folder)).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &name : names) {
        Device device;
        if (name != ownId && plainName(name) && readDevice(folder, name, &device, log))
            out.append(device);
    }
    return out;
}

QList<PlayHistory::Session> readOthers(const QString &folder, const QString &ownId, const QString &gameId,
                                       QStringList *log)
{
    QList<PlayHistory::Session> out;
    if (folder.isEmpty() || !isSteamGame(gameId))
        return out;
    for (const Device &device : readDevices(folder, ownId, log)) {
        const QString file = historyFile(folder, device.id, gameId);
        QByteArray bytes;
        if (!readFile(file, &bytes))
            continue;
        const Parsed<PlayHistory::File> parsed =
            PlayHistory::parse(bytes, QStringLiteral("lattis-sync/%1/history/%2.toml").arg(device.id, gameId));
        if (!parsed.ok) {
            if (log)
                *log += parsed.warnings;
            continue;
        }
        if (log)
            *log += parsed.warnings;
        for (PlayHistory::Session session : parsed.value.sessions) {
            if (session.manual)
                continue;
            session.device = device.id;
            session.gameId = gameId;
            out.append(session);
        }
    }
    return out;
}

QMap<QString, QString> displayNames(const QList<Device> &all)
{
    QList<Device> sorted = all;
    std::sort(sorted.begin(), sorted.end(), [](const Device &a, const Device &b) { return a.id < b.id; });
    QMap<QString, QString> out;
    QMap<QString, int> seen;
    for (const Device &device : std::as_const(sorted)) {
        const int n = ++seen[device.name];
        out.insert(device.id, n == 1 ? device.name : QStringLiteral("%1 (%2)").arg(device.name).arg(n));
    }
    return out;
}

QList<PlayHistory::Session> exportable(const PlayHistory::File &explained, const QDateTime &since)
{
    QList<PlayHistory::Session> out;
    if (!since.isValid())
        return out;
    for (const PlayHistory::Session &session : explained.sessions) {
        if (session.device.isEmpty() && !session.manual && session.from.isValid() && session.end >= since)
            out.append(session);
    }
    return out;
}

Context context(const QString &dataDir, const QString &stateDir)
{
    QFile file(dataDir + QStringLiteral("/settings.toml"));
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    const SyncSettings settings = parseSyncSettings(bytes, QStringLiteral("settings.toml"), QDir::homePath()).value;
    Context out;
    if (settings.folder.isEmpty() || stateDir.isEmpty())
        return out;
    out.ownId = deviceId(stateDir);
    out.folder = settings.folder;
    out.ownName = thisName(settings);
    return out;
}

QMap<QString, QString> shownNames(const Context &context, QStringList *log)
{
    QList<Device> all = readDevices(context.folder, context.ownId, log);
    all.append({context.ownId, context.ownName, {}});
    return displayNames(all);
}

PlayHistory::File shown(const Context &context, const QString &gameId, const PlayHistory::File &local,
                        QStringList *log)
{
    if (!context.on() || !isSteamGame(gameId))
        return local;
    return PlayHistory::explain(local, readOthers(context.folder, context.ownId, gameId, log));
}

namespace {
// Sets `key` of [sync] to the formatted value, or removes it for an empty one.
bool patchSync(const QString &settingsFile, const QString &key, const QString &value, QString *error)
{
    if (!QFile::exists(settingsFile)) {
        if (value.isEmpty())
            return true;
        if (QFile created(settingsFile); !created.open(QIODevice::WriteOnly)) {
            *error = created.errorString();
            return false;
        }
    }
    return value.isEmpty() ? TomlPatch::removeValueInFile(settingsFile, QStringLiteral("sync"), key, error)
                           : TomlPatch::setValueInFile(settingsFile, QStringLiteral("sync"), key, value, error);
}

QString saved(const QString &settingsFile, bool ok, const QString &error)
{
    Problems::saved(QStringLiteral("sync"), settingsFile, ok ? QString() : error);
    return ok ? QString() : QStringLiteral("Couldn't save [sync] in settings.toml: %1").arg(error);
}
}

QString saveFolder(const QString &settingsFile, const QString &folder, const QDateTime &now)
{
    const QString trimmed = folder.trimmed();
    QString error;
    bool ok = patchSync(settingsFile, QStringLiteral("folder"),
                        trimmed.isEmpty() ? QString() : QString::fromUtf8(quoted(trimmed)), &error);
    if (ok && !trimmed.isEmpty()) {
        QFile file(settingsFile);
        const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
        if (!parseSyncSettings(bytes, QStringLiteral("settings.toml"), QDir::homePath()).value.since.isValid())
            ok = patchSync(settingsFile, QStringLiteral("since"), isoText(now), &error);
    }
    return saved(settingsFile, ok, error);
}

QString saveDeviceName(const QString &settingsFile, const QString &name)
{
    const QString trimmed = name.trimmed();
    QString error;
    const bool ok = patchSync(settingsFile, QStringLiteral("device_name"),
                              trimmed.isEmpty() ? QString() : QString::fromUtf8(quoted(trimmed)), &error);
    return saved(settingsFile, ok, error);
}

QString syncGame(const QString &dataDir, const QString &stateDir, const QString &gameId, QStringList *log)
{
    if (!isSteamGame(gameId) || stateDir.isEmpty())
        return {};
    QFile file(dataDir + QStringLiteral("/settings.toml"));
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    const SyncSettings settings = parseSyncSettings(bytes, QStringLiteral("settings.toml"), QDir::homePath()).value;
    if (settings.folder.isEmpty())
        return {};

    const QString id = deviceId(stateDir);
    if (id.isEmpty())
        return QStringLiteral("Could not make this device's id in %1").arg(stateDir);
    const Parsed<PlayHistory::File> local = PlayHistory::read(dataDir, gameId);
    if (!local.ok)
        return local.warnings.value(0);

    const PlayHistory::File explained = PlayHistory::explain(local.value, readOthers(settings.folder, id, gameId, log));
    if (const QString error = writeDevice(settings.folder, id, thisName(settings)); !error.isEmpty())
        return error;
    return PlayHistory::writeSessions(historyFile(settings.folder, id, gameId), exportable(explained, settings.since));
}
}
