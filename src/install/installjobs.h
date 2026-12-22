#pragma once

#include "appimageinstall.h"
#include "emulators.h"
#include "flatpakinstall.h"
#include "installrecord.h"
#include "releasefetcher.h"

#include <QCoreApplication>
#include <QHash>
#include <QLoggingCategory>
#include <QPointer>
#include <QSet>

#include <functional>
#include <optional>

// See docs/code/install.md.

// An AppImage game with a release source.
struct InstallGameTarget
{
    QString id;
    QString title;
    // The AppImage; an update replaces it at this path.
    QString file;
    // The release source, as an emulator's `release`.
    QString source;
    // The release file name pattern, as an emulator's `release_asset`.
    QString asset;
    bool prereleases = false;
    // A mod manager, which the lists name as one; its id is its game id.
    bool manager = false;
};

// What the Installer is given at startup.
struct InstallSetup
{
    QString stateDir;
    QString cacheDir;
    std::function<QList<EmulatorDef>()> emulators;
    std::function<InstallLocations()> locations;
    // Asks the library to look for installed emulators again.
    std::function<void()> redetect;
    // The environment flatpak runs with (QProcess::environment() form); empty: the app's own.
    std::function<QStringList()> environment;
    std::function<bool(const QString &path, QString *error)> trash;
    // The title of a game running in the emulator with this name, or empty.
    std::function<QString(const QString &emulatorName)> runningGame;
    // The AppImage games that have a release source (their own, or the AppImage's).
    std::function<QList<InstallGameTarget>()> games;
    // The title of the game with this id if it is running, or empty.
    std::function<QString(const QString &gameId)> gameRunningTitle;
};

// The jobs the Installer's parts work on, what is installed and what is known to be newer.
class InstallJobs
{
    Q_DECLARE_TR_FUNCTIONS(Installer)

public:
    enum class State { Idle, Checking, Downloading, Extracting, Installing, Removing, Failed };
    enum class Kind { Install, Update, Check, Uninstall };

    // What one check or update runs on: an emulator's release, or a game's.
    struct Target
    {
        // The job key: an emulator's id, or "game:<id>".
        QString id;
        QString name;
        QString release;
        QString assets;
        bool prereleases = false;
        // Rolling releases ("nightly") may be the answer too.
        bool nightlies = false;
        QString inside;
        bool game = false;
        QString gameId;
        QString file;
    };

    struct Job
    {
        quint64 serial = 0;
        Kind kind = Kind::Install;
        QString route;
        State state = State::Idle;
        double progress = -1;
        QString error;
        // A failed update check that nobody asked for is only logged.
        bool quiet = false;
        QPointer<ReleaseFetcher::Call> call;
        QPointer<AppImageDownload> download;
        QPointer<FlatpakJob> flatpak;
        QString emulatorName;
        Release release;
        ReleaseAsset asset;
        QString folder;
        QString oldFile;
        QString appId;
        // The release lists no checksum: the job is Failed with that text until the user clicks Install anyway.
        bool unchecked = false;
        bool allowUnchecked = false;
        Target target;
    };

    struct Update
    {
        Release release;
        ReleaseAsset asset;

        bool operator==(const Update &) const = default;
    };

    // What the Installer is told. All are set before the first job.
    struct Events
    {
        std::function<void()> rebuild; // the rows, now
        std::function<void()> changed; // the rows, soon: progress comes often
        std::function<void(const QString &id, bool failed)> checkEnded;
        std::function<void(const QString &text)> message;
        std::function<void(const QString &name, const QString &version, const QString &notes, const QString &id)> updated;
    };

    // `owner` parents what a job starts, and its going ends their signals.
    InstallJobs(const InstallSetup &setup, QObject *owner);

    static QString gameKey(const QString &gameId) { return QStringLiteral("game:") + gameId; }

    Job &start(const Target &target, Kind kind);
    bool busy(const QString &id) const;
    void fail(const QString &id, const QString &error);
    void cancel(const QString &id);
    // Ends a check: the job's release is an update, or the installed build is the newest.
    void checkDone(const QString &id, bool newer);
    // Downloads the job's asset into place. A cancel or a failure ends here; `installed` gets the finished job, already
    // taken off the list.
    void download(const Target &target,
                  std::function<void(const Job &job, const AppImageDownload::Result &result)> installed);

    void readRecords();
    // Null removes the record.
    void saveRecord(const QString &id, const InstallRecord *record);
    void saveGameRecord(const QString &gameId, const GameUpdateRecord &record);
    // Writes `updates` when they differ from what the file holds.
    void saveUpdates();

    QSet<QString> userFlatpaks() const;
    // Empty when the file went to the trash, else why it didn't.
    QString trashFile(const QString &path) const;
    // Trashes the build an update replaced, telling the user when the trash refuses.
    void trashOld(const QString &old, bool aside);

    const InstallSetup setup;
    QObject *const owner;
    Events events;

    QString fixturesDir;
    int fixtureDelayMs = 400;
    int fixtureTickMs = 60;
    int transferTimeoutMs = 15000;

    QHash<QString, Job> jobs;
    QHash<QString, Update> updates;
    QHash<QString, Update> savedUpdates;
    // Checked this session and found no newer release.
    QSet<QString> upToDate;
    // The release file each game's last check matched, by job key.
    QHash<QString, QString> matched;
    InstallRecords::Records records;
    GameUpdateRecords::Records gameRecords;

private:
    void useFixtureAsset(ReleaseAsset *asset) const;

    quint64 m_serial = 0;
};

Q_DECLARE_LOGGING_CATEGORY(lcInstall)
