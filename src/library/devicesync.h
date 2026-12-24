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
    QString folder;     // empty = off
    QString deviceName; // empty = the host name
    QDateTime since;    // when sync was first turned on; invalid = nothing is exported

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

// The sessions this device publishes: its own Steam diff sessions (those with a `from`) from `since` on.
QList<PlayHistory::Session> exportable(const PlayHistory::File &explained, const QDateTime &since);

// A game's history file written after a change: explains it with the other devices' sessions and publishes
// the rest. Returns what went wrong, or nothing (also when sync is off or the game isn't a Steam game).
QString syncGame(const QString &dataDir, const QString &stateDir, const QString &gameId, QStringList *log);
}
