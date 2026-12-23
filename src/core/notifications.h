#pragma once

#include "notificationlogic.h"

#include <QFileInfo>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <functional>

class General;
class QJSEngine;
class QQmlEngine;

// Outside the class: a nested struct's default initializers can't be used by the class's own members.
struct NotificationsSetup
{
    General *general = nullptr;
    // core/ can't include library/: how many items the library has for Needs you (Steam or Heroic waiting,
    // read-only), and the object whose steamWaitingChanged() and heroicWaitingChanged() say it may change.
    QObject *libraryObject = nullptr;
    std::function<int()> libraryNeeds;
    QString stateDir;
    // The log the last run left without a clean end (full path), for the Needs you item; empty for none.
    QString crashedLog;
};

// See docs/code/core.md.
class Notifications : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The items under Needs you: Steam or Heroic waiting to close, a read-only library, each serious problem.
    Q_PROPERTY(int needsCount READ needsCount NOTIFY changed)
    // Lattis's update (when it's worth showing) and each of the others waiting.
    Q_PROPERTY(int updatesCount READ updatesCount NOTIFY changed)
    Q_PROPERTY(bool updatesWaiting READ updatesWaiting NOTIFY changed)
    // The Imports with a notice to show.
    Q_PROPERTY(int importCount READ importCount NOTIFY changed)
    // The Steam friends with messages not read yet (Messages section).
    Q_PROPERTY(int messagesCount READ messagesCount NOTIFY changed)
    // Newest first: {steamId, name, avatar (a URL), text, count, when}.
    Q_PROPERTY(QVariantList messages READ messages NOTIFY messagesChanged)
    // Scheduled backups that failed or wait for their folder, under Needs you: {key, kind, title, detail, retry}.
    Q_PROPERTY(QVariantList backupFailures READ backupFailures NOTIFY backupFailuresChanged)
    // The log of the last run that closed unexpectedly (file name, and full path), under Needs you until dismissed;
    // empty for none. Not stored: the next start judges this run.
    Q_PROPERTY(QString crashedLogName READ crashedLogName NOTIFY crashedLogChanged)
    Q_PROPERTY(QString crashedLogPath READ crashedLogPath NOTIFY crashedLogChanged)
    Q_PROPERTY(QString tooltip READ tooltip NOTIFY changed)
    // "toolbar", "rail" or "logo": where the bell is, whatever the user chose (General's bellPlace).
    Q_PROPERTY(QString place READ place NOTIFY placeChanged)
    // Why the bell isn't where the user chose, or empty.
    Q_PROPERTY(QString placeNote READ placeNote NOTIFY placeChanged)
    // Newest first: {id, kind, icon, title, strong, detail, at, notesRef, notes, notesUrl}.
    Q_PROPERTY(QVariantList recent READ recent NOTIFY recentChanged)

public:
    using Setup = NotificationsSetup;

    // Nothing is touched before the singleton is made, which the window does after its first frame.
    static void setup(const Setup &setup) { s_setup = setup; }
    static Notifications *instance();
    static Notifications *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit Notifications(const Setup &setup, QObject *parent = nullptr);

    int needsCount() const { return m_needs; }
    int updatesCount() const { return m_updates; }
    bool updatesWaiting() const { return m_updates > 0; }
    int importCount() const { return m_imports; }
    int messagesCount() const { return int(m_messages.size()); }
    QVariantList messages() const { return m_messages; }
    QVariantList backupFailures() const { return m_backupFailures; }
    QString crashedLogPath() const { return m_crashDismissed ? QString() : m_setup.crashedLog; }
    QString crashedLogName() const { return QFileInfo(crashedLogPath()).fileName(); }
    QString tooltip() const;
    QString place() const;
    QString placeNote() const;
    QVariantList recent() const;

    // Shows these counts instead of the real ones, for the screenshot hook (LATTIS_NOTIFICATIONS): negative
    // keeps the real one.
    Q_INVOKABLE void setSample(int needs, int updates, int imports);

    // Adds a finished event under Recent: {kind, icon, image, title, strong, detail, notesRef, notes, notesUrl}. Gives its id.
    Q_INVOKABLE QString addRecent(const QVariantMap &entry);
    Q_INVOKABLE void dismissRecent(const QString &id);
    Q_INVOKABLE void clearRecent();
    // "Just now", "2 min ago", "1 h ago" or "Yesterday" for a Recent entry's `at`.
    Q_INVOKABLE QString when(qint64 atMs) const;
    // When updates were last checked, for "Checked for updates <this>": "just now", "5 min ago"...; empty when never.
    // Reads the two small files the checks leave, so call it when the answer is shown, not on every change.
    Q_INVOKABLE QString checkedText() const;

    // core/ can't include steam/: the Steam messages' list is handed in whenever it changes. Rows are {steamId, name, avatar, text, count, at (ms)}.
    void setMessages(const QVariantList &rows);
    // backup/ is handed in: the schedule's Needs you items, whenever they change.
    void setBackupFailures(const QVariantList &rows);
    // The item's Try again; the schedule listens.
    Q_INVOKABLE void retryBackup(const QString &kind) { emit backupRetryRequested(kind); }
    // The crash item's ✕: gone until the next start judges this run.
    Q_INVOKABLE void dismissCrash();
    // The crash item's Copy report: whatever listens to crashReportRequested makes the report.
    Q_INVOKABLE void copyCrashReport() { emit crashReportRequested(crashedLogPath()); }
    // Hides a friend's row until they write again; the Steam side does it (messageDismissed).
    Q_INVOKABLE void dismissMessage(const QString &steamId) { emit messageDismissed(steamId); }
    // Asks the Steam side to poll now, which a changed Friend messages or Show message text switch needs.
    Q_INVOKABLE void pollMessages() { emit messagesPollRequested(); }

signals:
    void changed();
    void messagesChanged();
    void backupFailuresChanged();
    void backupRetryRequested(const QString &kind);
    void crashedLogChanged();
    // Copy report was pressed on the crash item, with the crashed run's log path.
    void crashReportRequested(const QString &logPath);
    // The user hid a friend's row until they write again.
    void messageDismissed(const QString &steamId);
    void messagesPollRequested();
    void placeChanged();
    void recentChanged();
    // A new item appeared under Needs you (the bell swings).
    void needsYouArrived();

private slots:
    void refresh();

private:
    void saveRecent();

    static inline Setup s_setup;
    Setup m_setup;
    int m_needs = 0;
    int m_updates = 0;
    int m_imports = 0;
    bool m_crashDismissed = false;
    QVariantList m_messages;
    QVariantList m_backupFailures;
    int m_sampleNeeds = -1;
    int m_sampleUpdates = -1;
    int m_sampleImports = -1;
    RecentStore m_recent;
};
