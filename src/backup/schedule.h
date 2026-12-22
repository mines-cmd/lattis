#pragma once

#include "movedaside.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QString>

// See docs/code/backup.md.
namespace Schedule {
constexpr int kDefaultKeep = 5;
constexpr int kMaxDays = 365;

// An interval of 0 days is Off.
struct Settings
{
    int libraryDays = 0;
    int savesDays = 0;
    // Empty: the default folder.
    QString folder;
    int keep = kDefaultKeep;

    bool any() const { return libraryDays > 0 || savesDays > 0; }
    int days(const QString &kind) const { return kind == QLatin1String("library") ? libraryDays : savesDays; }

    bool operator==(const Settings &) const = default;
};

// The intervals the combo box offers besides Off and Custom.
const QList<int> &presets();
bool isPreset(int days);

// `~/.local/share/lattis-backups`, for a home folder.
QString defaultFolder(const QString &home);

// `last` is the newest backup of the kind (invalid: none). A `last` in the future (the clock went
// backwards) counts as due.
bool due(const QDateTime &last, int everyDays, const QDateTime &now);

// Why `folder` can't hold scheduled backups, or empty. Links are followed; a folder that doesn't exist yet is
// judged by its nearest existing parent. `autoFolder` is the automatic save backups' folder, resolved.
QString folderProblem(const QString &folder, const QString &dataDir, const QString &autoFolder);

// The files the scheduler wrote, the only ones it ever deletes.
struct Entry
{
    QString path;
    QString kind;
    QDateTime time;

    bool operator==(const Entry &) const = default;
};

QString listFile(const QString &stateDir, const QString &dataDirKey);
QList<Entry> readList(const QString &file);
bool writeList(const QString &file, const QList<Entry> &entries, QString *error = nullptr);
bool record(const QString &file, const Entry &entry, QString *error = nullptr);

// What the scheduler's last try of each kind came to: an empty `error` is a success. Kept so the status line still says
// why a backup failed after a restart.
struct Attempt
{
    QDateTime time;
    QString error;

    bool operator==(const Attempt &) const = default;
};

QString attemptsFile(const QString &stateDir, const QString &dataDirKey);
QHash<QString, Attempt> readAttempts(const QString &file);
bool writeAttempt(const QString &file, const QString &kind, const Attempt &attempt, QString *error = nullptr);

// Sends the files of `kind` beyond the newest `keep` to the trash, oldest first, and drops them from the list,
// as well as the entries of files that are gone. Returns what couldn't be trashed (those stay listed), or empty.
QString prune(const QString &file, const QString &kind, int keep, const MovedAside::Trash &trash = MovedAside::moveToTrash);
}
