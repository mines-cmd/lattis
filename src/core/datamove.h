#pragma once

#include "datamover.h"
#include "paths.h"

#include <QElapsedTimer>
#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQmlIntegration>

#include <atomic>
#include <functional>

class QQmlEngine;
class QJSEngine;

// See docs/code/core.md.
class DataMove : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The data dir as shown (with "~").
    Q_PROPERTY(QString path READ path CONSTANT)
    // Why the data dir can't be moved from here, or empty.
    Q_PROPERTY(QString lockedText READ lockedText CONSTANT)
    // Where the data dir is a link to, as shown; empty when it is a folder.
    Q_PROPERTY(QString movedTo READ movedTo CONSTANT)
    // What it holds; -1 until measured.
    Q_PROPERTY(qint64 bytes READ bytes NOTIFY bytesChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(bool cancelling READ cancelling NOTIFY runningChanged)
    // "copying", "verifying" or "switching"; empty when idle.
    Q_PROPERTY(QString stage READ stage NOTIFY progressChanged)
    Q_PROPERTY(qint64 done READ done NOTIFY progressChanged)
    Q_PROPERTY(qint64 total READ total NOTIFY progressChanged)
    Q_PROPERTY(QString file READ file NOTIFY progressChanged)
    // Bytes a second, and seconds to go, from the last few seconds of the copy; -1 while unknown.
    Q_PROPERTY(qint64 bytesPerSecond READ bytesPerSecond NOTIFY progressChanged)
    Q_PROPERTY(qint64 secondsLeft READ secondsLeft NOTIFY progressChanged)
    // Whether Cancel still stops the move: not once it is switching to the new folder.
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY progressChanged)

public:
    // What keeps a move from starting: games running, or one of the app's own jobs.
    struct Busy
    {
        enum class Job { None, Install, SteamSync, PrefixMove };
        QStringList games; // titles
        Job job = Job::None;
        bool any() const { return !games.isEmpty() || job != Job::None; }
    };

    struct Setup
    {
        // The path the app uses.
        QString dataDir;
        QString home;
        // What keeps a move from starting now (a game, an install or a sync is running).
        std::function<Busy()> busy;
        // The app stops writing to the data dir while a move runs (true) and goes on after a failure (false).
        std::function<void(bool)> hold;
        // Starts the app again on the moved data, and quits this copy.
        std::function<void()> restart;
        // This run is on a temporary library, as the real one's drive isn't connected.
        bool temporary = false;
    };
    // Called once at startup; nothing is made until QML uses it.
    static void setup(const Setup &setup);
    static DataMove *instance();
    static DataMove *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit DataMove(const Setup &setup, QObject *parent = nullptr);
    ~DataMove() override;

    QString path() const { return m_path; }
    QString lockedText() const { return m_locked; }
    QString movedTo() const { return m_movedTo; }
    qint64 bytes() const { return m_bytes; }
    bool running() const { return m_watcher.isRunning(); }
    bool cancelling() const { return m_cancel.load(); }
    QString stage() const;
    qint64 done() const { return m_progress.done; }
    qint64 total() const { return m_progress.total; }
    QString file() const { return m_progress.file; }
    qint64 bytesPerSecond() const { return m_rate.perSecond(); }
    qint64 secondsLeft() const;
    bool cancellable() const;

    // Adds up what the data dir holds (bytesChanged).
    Q_INVOKABLE void measure();
    // Why a move can't start now, or empty: {lead, advice} ("Hades is running." and "Close it, then try again.").
    Q_INVOKABLE QVariantMap busy() const;
    // The same as one sentence, or empty.
    Q_INVOKABLE QString busyText() const;
    // What a move into `folder` would meet (checked(): ok, text, reason, target, bytes, needed, free, sameDrive).
    Q_INVOKABLE void check(const QString &folder);
    // Moves the data into <folder>/lattis. Returns why it can't start, or empty; finished() tells the end.
    Q_INVOKABLE QString start(const QString &folder);
    // What moving back to a real data dir would meet: checked("", result), as check() answers.
    Q_INVOKABLE void checkBack();
    // Moves the data back from where the link leads into the data dir. Returns why it can't start, or empty.
    Q_INVOKABLE QString startBack();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE QString sizeText(qint64 bytes) const;
    // A path as shown: the home folder as "~".
    Q_INVOKABLE QString shown(const QString &path) const { return Paths::tilde(path, m_setup.home); }
    // What the LATTIS_DATA_MOVE_TO and _START hooks ask for, once: {folder, start}.
    Q_INVOKABLE QVariantMap screenshotMove() const;
    // On a temporary library: whether the drive the real one is on is connected now (libraryChecked).
    Q_INVOKABLE void checkLibrary();
    // Starts the app again, which finds the real library. Only after libraryChecked(true).
    Q_INVOKABLE void reopen();

signals:
    void bytesChanged();
    void runningChanged();
    void progressChanged();
    void checked(const QString &folder, const QVariantMap &result);
    void libraryChecked(bool connected);
    // `error` is empty after a move that is done: the app restarts then. `leftAt` is the old data, when the
    // trash wouldn't take it.
    void finished(const QString &error, const QString &leftAt);

private:
    void onFinished();
    QString run(const std::function<DataMover::Result(DataMover::Files &, const QString &, const std::atomic_bool &,
                                                      const DataMover::Report &)> &job);
    QString lockReason() const;

    Setup m_setup;
    QString m_path;
    QString m_locked;
    QString m_movedTo;
    qint64 m_bytes = -1;
    DataMover::Progress m_progress;
    DataMover::Rate m_rate;
    QElapsedTimer m_clock;
    std::atomic_bool m_cancel = false;
    QFutureWatcher<DataMover::Result> m_watcher;
    QFutureWatcher<qint64> m_measure;
    QFutureWatcher<QVariantMap> m_check;
    QFutureWatcher<bool> m_library;

    static inline DataMove *s_instance = nullptr;
};
