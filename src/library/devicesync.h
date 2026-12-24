#pragma once

#include "parsed.h"
#include "playhistory.h"

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>

// See docs/code/library.md.
struct SyncSettings
{
    bool enabled = false; // off keeps the folder, so turning it on again needs no new pick
    QString folder;      // empty = off
    QString deviceName;  // empty = the host name
    QDateTime since;     // when sync was first turned on; invalid = nothing is exported

    bool on() const { return enabled && !folder.isEmpty(); }
    bool operator==(const SyncSettings &) const = default;
};

Parsed<SyncSettings> parseSyncSettings(const QByteArray &bytes, const QString &displayPath, const QString &home);

namespace DeviceSync {
constexpr int kSchema = 1;

struct Device
{
    QString id;
    QString name;
    QDateTime written; // invalid when device.toml has none
};

QString root(const QString &folder);
QString deviceFolder(const QString &folder, const QString &deviceId);
QString historyFile(const QString &folder, const QString &deviceId, const QString &gameId);

// <state>/device.toml; made on first use. Empty when it can't be read or written.
QString deviceId(const QString &stateDir);
QString defaultName();
QString thisName(const SyncSettings &settings);

QString writeDevice(const QString &folder, const QString &deviceId, const QString &name);
// The other devices' folders (not `ownId`'s) whose device.toml reads and has a known schema.
QList<Device> readDevices(const QString &folder, const QString &ownId, QStringList *log);
// Their sessions for one Steam game, `device` set to the device's id.
QList<PlayHistory::Session> readOthers(const QString &folder, const QString &ownId, const QString &gameId,
                                       QStringList *log);

// Id -> name for every device given, `name (2)` for the later id (sorted) of two with the same name.
QMap<QString, QString> displayNames(const QList<Device> &all);

// A session hidden by the user: `device` is the id of the device that played it, `end` its end.
struct Tombstone
{
    QString device;
    QString game;
    QDateTime end;
};

QString tombstonesFile(const QString &folder, const QString &deviceId);
// Every device's tombstones, this one's included.
QList<Tombstone> readTombstones(const QString &folder, const QString &ownId, QStringList *log);

// What showing a game's history needs, read from settings.toml and the state dir; `folder` empty = sync is off.
struct Context
{
    QString folder;
    QString ownId;
    QString ownName;
    QList<Tombstone> tombstones; // every device's, read with the rest

    bool on() const { return !folder.isEmpty() && !ownId.isEmpty(); }
};
Context context(const QString &dataDir, const QString &stateDir);

// Adds / removes a tombstone in this device's own tombstones.toml. Returns an error.
QString addTombstone(const Context &context, const Tombstone &tombstone);
QString removeTombstone(const Context &context, const Tombstone &tombstone);

// The names the history shows for every device, this one included (so a name this device shares is suffixed too).
QMap<QString, QString> shownNames(const Context &context, QStringList *log);

// A Steam game's history as shown: its own sessions explained with the other devices'. Without sync, `local`.
PlayHistory::File shown(const Context &context, const QString &gameId, const PlayHistory::File &local,
                        QStringList *log);

// Writes [sync] folder (empty removes it) and, the first time a folder is set, `since`. Returns an error.
QString saveFolder(const QString &settingsFile, const QString &folder, const QDateTime &now);
// Writes [sync] enabled. Returns an error.
QString saveEnabled(const QString &settingsFile, bool enabled);
// Writes [sync] device_name (empty removes it, so the host name is used). Returns an error.
QString saveDeviceName(const QString &settingsFile, const QString &name);

// The sessions this device publishes: its own Steam diff sessions (those with a `from`) from `since` on.
QList<PlayHistory::Session> exportable(const PlayHistory::File &explained, const QDateTime &since);

// A game's history file written after a change: explains it with the other devices' sessions and publishes
// the rest. Returns what went wrong, or nothing (also when sync is off or the game isn't a Steam game).
QString syncGame(const QString &dataDir, const QString &stateDir, const QString &gameId, QStringList *log);
}
