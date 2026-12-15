#pragma once

#include "backupplan.h"

#include <QDate>
#include <QDateTime>
#include <QFutureWatcher>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>

#include <atomic>
#include <functional>
#include <optional>

// See docs/code/backup.md.
namespace Restore {
struct Manifest
{
    struct Emulator
    {
        QString id;
        QString name;
        QString install;
        QStringList saves;
        QStringList keys;
        QStringList besideRoms;
        qint64 bytes = -1;
    };
    struct ProtonGame
    {
        QString id;
        QString title;
        quint32 shortcut = 0;
        QString proton;
        qint64 bytes = -1;
    };

    struct SavePath
    {
        int n = 0;
        QString from; // with `~` for the home
        bool folder = true;
        bool prefix = false;
        QString inPrefix; // the prefix folder it was in, with `~`; older backups don't say
    };

    // A key of a save backups export: <id>/<file> for each of its files.
    struct SavedKey
    {
        QString id;
        QString title;
        int backups = 0;
        qint64 bytes = -1;
        QStringList files; // archives and their `.name` files
    };

    // A game's saves in a saves backup: games/<id>/files/<n>.
    struct SavedGame
    {
        QString id;
        QString title;
        QString matched;
        qint64 bytes = -1;
        QList<SavePath> paths;
    };

    QString kind;
    int format = 0;
    QString appVersion;
    QString libraryId;
    QDateTime created;
    int libraryVersion = 0;
    int games = -1;
    qint64 bytes = -1;
    bool credentials = false;
    bool keys = false;
    bool proton = false;
    QList<Emulator> emulators;
    QList<ProtonGame> protonGames;
    QList<SavedGame> savedGames;
    QList<SavedKey> savedKeys; // a save backups export
    QString gameId;
    QString gameTitle;
    QString matched;
    QList<SavePath> savePaths;
};

struct Opened
{
    std::optional<Manifest> manifest;
    QString error;
    QString warning;
};

Opened open(const QString &archive);
Opened parseManifest(const QByteArray &text, const QString &display);

struct Target
{
    QString source;
    QString label;
    QString gameId;
    QString path;
    bool exists = false;
    QString problem;
    bool wholePrefix = false;
    QStringList installDirs; // of a whole prefix: games inside the current one are carried over
};

// Why a save path from a backup can't be written, or nothing. `roots` are where it may lead besides
// the home; `absolute` is the path with the home filled in.
QString checkSavePath(const QString &from, const QString &home, const QStringList &roots, QString *absolute);

struct Part
{
    enum class Kind { Library, Saves, Keys, BesideRoms, Proton, GameSaves, SaveBackups };

    Kind kind = Kind::Library;
    QString id;
    QString name;
    QString install;
    QString backedUp;
    qint64 bytes = -1;
    QString problem;
    QList<Target> targets;
    bool checked = false;

    bool restorable() const;
};

struct Plan
{
    QString archive;
    Manifest manifest;
    QString warning;
    bool sameLibrary = false;
    QString user; // the Linux user, whose name a Wine prefix's user folder has
    QString dataDir;
    int games = 0;
    // Paths relative to the data dir that aren't in the backup but are the user's now, and go
    // into the restored data dir unless it has them: the ROMs kept there (moved), and
    // credentials.toml when the backup has none (copied).
    QStringList carriedOver;
    // Where a save backups export goes: the backup folder.
    QString saveBackupsFolder;
    QList<Part> parts;

    qint64 bytes() const;
};

Plan plan(const QString &archive, const Manifest &manifest, const BackupPlan::Sources &now);

struct Result
{
    QString error;
    QStringList movedAside;
    int restored = 0;
    int skipped = 0; // save backups already in the folder
};

Result apply(const Plan &plan, const QDate &date, const Archive::Control &control = {});
}

class RestoreJob : public QObject
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(qint64 bytes READ bytes NOTIFY progressChanged)
    Q_PROPERTY(qint64 total READ total NOTIFY runningChanged)

public:
    explicit RestoreJob(std::function<QStringList()> runningGames, QObject *parent = nullptr);
    ~RestoreJob() override;

    bool running() const { return m_watcher.isRunning(); }
    qint64 bytes() const { return m_bytes; }
    qint64 total() const { return m_total; }

    QString start(const Restore::Plan &plan);
    void cancel();

    Restore::Result result() const { return m_result; }

signals:
    void runningChanged();
    void progressChanged();
    void finished(const QString &error);

private:
    void onFinished();

    std::function<QStringList()> m_runningGames;
    QFutureWatcher<Restore::Result> m_watcher;
    std::atomic_bool m_cancel = false;
    qint64 m_bytes = 0;
    qint64 m_total = 0;
    Restore::Result m_result;
};
