#pragma once

#include "backup.h"
#include "schedule.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVariantList>

#include <functional>

// What runs a backup. Backups is the real one (BackupsHost, made when a backup is first due); the tests' is a fake.
class ScheduledBackupsHost : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    // A backup (by hand or scheduled) or an Import is going on.
    virtual bool busy() const = 0;
    // Gives why it can't start, or empty; the end is finished() with scheduled = true.
    virtual QString start(const QString &kind, const QString &path) = 0;
    virtual void cancel() = 0;

signals:
    void finished(const QString &kind, const QString &path, const QString &error, bool scheduled);
};

// See docs/code/backup.md.
class ScheduledBackups : public QObject
{
    Q_OBJECT

public:
    using Host = ScheduledBackupsHost;

    struct Setup
    {
        QString stateDir;
        QString dataDirKey;
        QString dataDir;
        QString home;
        std::function<Schedule::Settings()> settings;
        // The automatic save backups' folder, resolved.
        std::function<QString()> autoFolder;
        std::function<QStringList()> runningGames;
        // The window shows the setup guide.
        std::function<bool()> onboarding;
        std::function<QDateTime()> now = [] { return QDateTime::currentDateTime(); };
        // Not called until a backup is due.
        std::function<Host *()> host;
        MovedAside::Trash trash = MovedAside::moveToTrash;
        int firstCheckMs = 2 * 60 * 1000;
        int checkEveryMs = 60 * 60 * 1000;
    };

    explicit ScheduledBackups(const Setup &setup, QObject *parent = nullptr);
    ~ScheduledBackups() override;

    // The first check in 2 minutes, then one an hour. Not before the first frame.
    void start();
    static ScheduledBackups *instance() { return s_instance; }

    // The Needs you items: [{key, kind, title, detail, retry}], one per kind.
    QVariantList failures() const;
    // What the Backup card's status line adds: "next in 4 days", "Next at the next start", "Folder not found, waiting
    // for it", "Waiting for the game to close"; empty for a kind that is Off.
    Q_INVOKABLE QString nextText(const QString &kind) const;
    // "Scheduled backup failed: <why>" after a failure (kept across starts), or empty.
    Q_INVOKABLE QString problem(const QString &kind) const;

    // Whether `kind` is due and nothing stops it, and starts it if so. Runs at the timer, when a game closes and
    // after each backup of the schedule, so a kind due at the same time as another goes after it.
    Q_INVOKABLE void check();
    // The item's Try again.
    Q_INVOKABLE void retry(const QString &kind);
    // The running games changed: a check when none is left.
    void gamesChanged();

    // [backup] in `dataDir`'s settings.toml. A warning is logged once, not at each check.
    static Schedule::Settings settingsIn(const QString &dataDir);

    // The host that gives the schedule the real Backups.
    static Host *backupsHost(QObject *parent);

signals:
    void changed();
    void failuresChanged();

private:
    void step();
    void onFinished(const QString &kind, const QString &path, const QString &error, bool scheduled);
    void fail(const QString &kind, const QString &error);
    void setWaiting(const QString &kind, const QString &why);
    QString folderOf(const Schedule::Settings &settings) const;
    QString title(const QString &kind) const;

    Setup m_setup;
    QTimer m_timer;
    Host *m_host = nullptr;
    QString m_running;
    bool m_quitting = false;
    bool m_checked = false;
    // Kinds started or failed since the last check() call, so one check starts each at most once.
    QSet<QString> m_tried;
    QHash<QString, QString> m_waiting;
    QHash<QString, QString> m_failure;
    // When a kind was first seen waiting for its folder, for the kinds that never made a backup.
    QHash<QString, QDateTime> m_folderSince;
    // Kinds whose folder has been missing for 3 days of being due: the folder.
    QHash<QString, QString> m_folderItem;
    // Kinds that failed during this run of the app: only these are Needs you items (the status line also remembers an
    // earlier run's).
    QSet<QString> m_failedNow;

    static inline ScheduledBackups *s_instance = nullptr;
};
