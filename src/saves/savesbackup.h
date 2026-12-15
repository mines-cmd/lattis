#pragma once

#include "savesfinder.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QFuture>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QVariantMap>
#include <QStringList>

#include <functional>
#include <optional>

// See docs/code/saves.md.
namespace SavesBackup {
constexpr int kFormat = 1;
inline const QString kKind = QStringLiteral("game-saves");
// A file in a game's backup folder, left by a backup that found no saves and removed by one that did.
inline const QString kNothingFound = QStringLiteral("nothing-found");

using Trash = std::function<bool(const QString &path, QString *error)>;

// A game's own auto_backup (-1 = follow its platform, 0 = off, 1 = on) over its platform's.
inline bool autoBackupResolved(int own, bool platformOn)
{
    return own >= 0 ? own == 1 : platformOn;
}

struct Options
{
    QString folder; // absolute
    int keep = 5;
    qint64 maxBytes = qint64(1024) << 20;
};

struct Input
{
    QString gameId; // the group's main copy
    QString title;
    QList<SavesFinder::Query> copies;
    SavesFinder::Env env;
    QString manifestDir;
    // A launcher Proton game's prefix folder: backed up whole (as the saves backup does) when
    // nothing else is found.
    QString protonPrefix;
    QStringList installDirs; // games inside that prefix are left out of it
    // Why a Proton game's prefix can't be backed up whole, for the user; empty when it can or isn't one.
    QString notCovered;
    // An emulated game's backup is its emulator's whole save places (no manifest lookup): `title` is
    // the emulator's name and `copies` stays empty.
    QString emulatorId;
    QStringList emulatorPaths;
    // The game's own save_folder / save_paths replaced the emulator's places: `gameId` is the game's, so
    // the backup is the game's alone.
    bool ownSaves = false;
    Options options;
    QString appVersion;
    QDateTime now;
    Trash trash; // empty = the system trash
};

// What names a backup's folder under Options::folder: the group's main game, or "emulator-<id>" (the game itself when it has its own saves).
inline QString backupKey(const Input &input)
{
    if (!input.emulatorId.isEmpty() && !input.ownSaves)
        return QStringLiteral("emulator-") + input.emulatorId;
    return input.copies.isEmpty() ? input.gameId : input.copies.first().id;
}

enum class Status { Nothing, Unchanged, TooBig, Written, Failed };

struct Result
{
    Status status = Status::Nothing;
    QString gameId;
    QString title;
    QString archive;
    QString error;
    QString notCovered; // with Status::Nothing
    qint64 bytes = 0;
    int files = 0;
};

Result run(const Input &input);

// Newest first.
QStringList backups(const QString &folder, const QString &gameId);

QString archiveName(const QDateTime &when);

// A name the user gave an archive, kept beside it as `<archive>.name`; empty = none.
inline QString backupName(const QString &archive)
{
    QFile file(archive + QStringLiteral(".name"));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QString::fromUtf8(file.readAll()).trimmed();
}

// The `title` in the archive's manifest, empty when there is none or it can't be read; opens the archive.
QString archiveTitle(const QString &archive);
// Empty `name` clears it; returns an error or nothing.
QString setBackupName(const QString &archive, const QString &name);

class Service : public QObject
{
    Q_OBJECT

public:
    // Called on the main thread when a session ends: nothing = automatic backup is off for it.
    using Gather = std::function<std::optional<Input>(const QString &gameId)>;
    // Whether the game or one of its mod managers still runs.
    using Busy = std::function<bool(const QString &gameId)>;

    Service(Gather gather, Busy busy, std::function<int()> minSessionSeconds, QObject *parent = nullptr);
    ~Service() override;

    void started(const QString &gameId);
    void ended(const QString &gameId);
    bool running() const { return m_running > 0; }

signals:
    // `title` names what wasn't backed up where `text` says why; empty for a backup made. `action` is
    // as GameRunner::message's.
    void message(const QString &text, const QString &title, const QVariantMap &action = {});
    void finished(const SavesBackup::Result &result);

private:
    void flush();
    void start(const QString &gameId);

    Gather m_gather;
    Busy m_busy;
    std::function<int()> m_minSeconds;
    QHash<QString, QElapsedTimer> m_started;
    QSet<QString> m_pending;
    QSet<QString> m_active; // backup keys being written: two games of one emulator share one backup
    int m_running = 0;
    QList<QFuture<Result>> m_futures;
};
}

Q_DECLARE_METATYPE(SavesBackup::Result)
