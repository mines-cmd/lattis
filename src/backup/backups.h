#pragma once

#include "backup.h"
#include "backupplan.h"
#include "movedaside.h"
#include "restore.h"

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QUrl>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <functional>
#include <optional>

class QQmlEngine;
class QJSEngine;

// See docs/code/backup.md.
class Backups : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(QString kind READ kind NOTIFY runningChanged)
    Q_PROPERTY(bool scheduledRun READ scheduledRun NOTIFY runningChanged)
    Q_PROPERTY(int exportCount READ exportCount NOTIFY runningChanged)
    Q_PROPERTY(qint64 bytes READ bytes NOTIFY progressChanged)
    Q_PROPERTY(qint64 total READ total NOTIFY runningChanged)
    Q_PROPERTY(QString part READ part NOTIFY progressChanged)
    Q_PROPERTY(QVariantMap libraryPlan READ libraryPlan NOTIFY libraryPlanChanged)
    Q_PROPERTY(QVariantMap savesPlan READ savesPlan NOTIFY savesPlanChanged)
    Q_PROPERTY(QVariantMap saveBackupsPlan READ saveBackupsPlan NOTIFY saveBackupsPlanChanged)
    Q_PROPERTY(QVariantMap choices READ choices NOTIFY choicesChanged)
    Q_PROPERTY(QVariantMap last READ last NOTIFY lastChanged)
    Q_PROPERTY(QVariantMap schedule READ schedule NOTIFY scheduleChanged)
    Q_PROPERTY(QVariantList notices READ notices NOTIFY importsChanged)
    Q_PROPERTY(QVariantList movedAside READ movedAside NOTIFY importsChanged)
    Q_PROPERTY(QVariantMap importPlan READ importPlan NOTIFY importPlanChanged)
    Q_PROPERTY(bool importing READ importing NOTIFY importingChanged)
    Q_PROPERTY(qint64 importBytes READ importBytes NOTIFY importProgressChanged)
    Q_PROPERTY(qint64 importTotal READ importTotal NOTIFY importingChanged)

public:
    struct Setup
    {
        QString dataDir;
        QString stateDir;
        QString dataDirKey;
        std::function<BackupPlan::Sources()> sources;
        std::function<QStringList()> runningGames;
        // A library Import: the library stops scanning and writing while it runs (true), and
        // goes on after a failure (false).
        std::function<void(bool)> holdLibrary;
        std::function<void()> restart;
        // The save backups export reads the backup folder: this is called on the main thread and returns what
        // runs on a worker (the folder's listing, with what the library says about each key).
        std::function<std::function<SavesBackupIndex::Listing()>()> saveBackupsReader;
        // An Import added archives to the backup folder.
        std::function<void()> saveBackupsAdded;
        // The automatic save backups' folder, resolved: scheduled backups may not go inside it.
        std::function<QString()> autoFolder;
    };
    // Called once at startup; nothing is made until QML uses it.
    static void setup(const Setup &setup) { s_setup = setup; }
    static Backups *instance();
    static Backups *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit Backups(const Setup &setup, QObject *parent = nullptr);
    ~Backups() override;

    bool running() const { return m_job.running(); }
    QString kind() const { return m_job.kind(); }
    // The running backup was made by the schedule, not from a dialog.
    bool scheduledRun() const { return m_job.scheduled(); }
    // How many backups the save backups export last started holds.
    int exportCount() const { return m_exportCount; }
    qint64 bytes() const { return m_job.bytes(); }
    qint64 total() const { return m_job.total(); }
    QString part() const { return m_job.part(); }
    QVariantMap libraryPlan() const { return m_libraryMap; }
    QVariantMap savesPlan() const { return m_savesMap; }
    QVariantMap saveBackupsPlan() const { return m_saveBackupsMap; }
    QVariantMap choices() const;
    QVariantMap last() const;
    // Scheduled backups for the Backup card: {library, saves (days, 0 off), folder (shown), defaultFolder, keep,
    // any, next (per kind: what the status line adds), problem (per kind: "Scheduled backup failed: ...")}.
    QVariantMap schedule() const;
    // `kind` is "library" or "saves"; 0 days is Off. Gives why it wasn't saved, or empty.
    Q_INVOKABLE QString setScheduleDays(const QString &kind, int days);
    // An empty folder is the default. Refused (nothing saved) for one inside the data folder or the automatic save
    // backups' folder: the reason is returned.
    Q_INVOKABLE QString setScheduleFolder(const QString &folder);
    // The same check without saving, for the field under its box while typing.
    Q_INVOKABLE QString scheduleFolderProblem(const QString &folder) const;
    Q_INVOKABLE QString setScheduleKeep(int keep);
    QVariantMap notice() const;
    QVariantList notices() const;
    QVariantList movedAside() const;
    QVariantMap importPlan() const { return m_importMap; }
    bool importing() const { return m_restore.running(); }
    qint64 importBytes() const { return m_restore.bytes(); }
    qint64 importTotal() const { return m_restore.total(); }

    Q_INVOKABLE QString openImport(const QUrl &file);
    Q_INVOKABLE void checkImportPart(int index, bool checked);
    Q_INVOKABLE QString startImport();
    // A game's page restoring one of its own backups: no dialog, the notice says where what was there went.
    Q_INVOKABLE QString restoreGameSaves(const QString &archive);
    Q_INVOKABLE void cancelImport() { m_restore.cancel(); }
    Q_INVOKABLE QUrl importFolder() const;
    Q_INVOKABLE QVariantMap screenshotImport() const;

    QString startImport(const Restore::Plan &plan);
    // Index into the Imports, or -1 for the newest one with a notice.
    Q_INVOKABLE void dismissNotice(int index = -1);
    Q_INVOKABLE QString deleteMovedAside(int index);
    Q_INVOKABLE QString deleteNoticed();

    Q_INVOKABLE void planLibrary();
    Q_INVOKABLE void planSaves();
    // Lists the backup folder on a worker thread into saveBackupsPlan, for the export dialog.
    Q_INVOKABLE void planSaveBackups();
    Q_INVOKABLE QString setChoice(const QString &key, bool value);
    // Checks or unchecks rows of the saves backup: "saves:<emulator>", "keys:<emulator>", "proton:<game>".
    Q_INVOKABLE QString setTaken(const QStringList &rows, bool taken);
    Q_INVOKABLE QUrl defaultFile(const QString &kind) const;
    // `options` is the save backups export's {newestOnly, strangers}.
    Q_INVOKABLE QString start(const QString &kind, const QUrl &file, const QVariantMap &options = {});
    // What a file written at `path` meets: {free (bytes, -1 unknown), place (the drive's name, else the folder's), exists (a file is there), folder}.
    Q_INVOKABLE QVariantMap target(const QString &path) const;
    Q_INVOKABLE void cancel() { m_job.cancel(); }
    // A backup, an Import or a scheduled run's planning is going on.
    bool busy() const { return m_job.running() || m_restore.running() || m_scheduledPlanning; }
    // The schedule's backup of `kind` into `path`: plans and measures on a worker at idle priority, checks the room
    // in the folder, then writes (BackupJob, idle). Gives why it couldn't start, or empty; the end is `finished` with
    // scheduled = true, a failed plan or too little room included.
    QString startScheduled(const QString &kind, const QString &path);
    Q_INVOKABLE QString gamesRunning() const { return m_job.gamesRunning(); }
    Q_INVOKABLE QString sizeText(qint64 bytes) const;
    Q_INVOKABLE QUrl screenshotTarget() const;

signals:
    void runningChanged();
    void progressChanged();
    void libraryPlanChanged();
    void savesPlanChanged();
    void saveBackupsPlanChanged();
    void choicesChanged();
    void lastChanged();
    void scheduleChanged();
    void importsChanged();
    void importPlanChanged();
    void importingChanged();
    void importProgressChanged();
    void importFinished(const QString &kind, const QString &error);
    // `scheduled`: made by the schedule, so a dialog shows nothing for it.
    void finished(const QString &kind, const QString &path, const QString &error, bool scheduled);

private:
    BackupPlan::Settings readSettings() const;
    void updateLibraryMap();
    void updateSavesMap();
    void updateSaveBackupsMap();
    void updateImportMap();
    void onImportFinished(const QString &error);
    void loadImports();
    void saveImports();
    int noticed() const;
    // What the notification center's Also section shows for an Import: title ("2 folders kept from an import"), detail
    // (when, size), plus what the Show and Delete buttons need.
    QVariantMap noticeAt(int index) const;
    QString removeImport(int index);

    Setup m_setup;
    BackupJob m_job;
    BackupPlan::LibraryPlan m_library;
    BackupPlan::SavesPlan m_saves;
    QVariantMap m_libraryMap;
    QVariantMap m_savesMap;
    BackupPlan::SaveBackupsPlan m_saveBackups;
    bool m_saveBackupsMeasured = false;
    int m_exportCount = 0;
    QVariantMap m_saveBackupsMap;
    QFutureWatcher<BackupPlan::SaveBackupsPlan> m_measureSaveBackups;
    QFutureWatcher<BackupPlan::LibraryPlan> m_measureLibrary;
    QFutureWatcher<BackupPlan::SavesPlan> m_measureSaves;
    QFutureWatcher<void> m_measureScheduled;
    bool m_scheduledPlanning = false;
    bool m_scheduledCancelled = false;
    RestoreJob m_restore;
    QString m_restoreKind;
    QString m_restoreArchive;
    QString m_importsFile;
    QList<MovedAside::Import> m_imports;
    QList<qint64> m_importBytes; // per Import, -1 until measured
    QFutureWatcher<QList<qint64>> m_measureImports;
    std::optional<Restore::Plan> m_import;
    QList<QList<qint64>> m_importNow;      // per part and target: what's there now, -1 until measured
    QVariantMap m_importMap;
    QFutureWatcher<QList<QList<qint64>>> m_measureImport;

    static inline Setup s_setup;
    static inline Backups *s_instance = nullptr;
};
