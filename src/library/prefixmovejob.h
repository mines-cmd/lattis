#pragma once

#include "prefixmove.h"

#include <QFutureWatcher>
#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <memory>

// See docs/code/library.md.
class PrefixMoveJob : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Reached through Library.prefixMove")

    Q_PROPERTY(bool running READ running NOTIFY changed)
    // What runs: only a copy (the source stays) or a move.
    Q_PROPERTY(bool copyOnly READ copyOnly NOTIFY changed)
    // "copying", "checking", "removing" (the unfinished copy), "trashing"; empty when idle.
    Q_PROPERTY(QString stage READ stage NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed) // 0 to 1; -1 = unknown
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString file READ file NOTIFY changed)
    // The bytes copied or checked so far, and of how many; 0 until they're added up.
    Q_PROPERTY(double doneBytes READ doneBytes NOTIFY changed)
    Q_PROPERTY(double totalBytes READ totalBytes NOTIFY changed)
    Q_PROPERTY(bool cancelling READ cancelling NOTIFY changed)
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY changed)
    // The folder measure() was asked about: its size as text (empty until known), and why the drive
    // it goes to has no room for it (empty when it has, or isn't asked).
    Q_PROPERTY(QString size READ size NOTIFY measured)
    Q_PROPERTY(QString noRoom READ noRoom NOTIFY measured)

public:
    struct Hooks
    {
        // Why the folder mustn't be put at its new place now; empty = it can.
        std::function<PrefixMove::Failure()> guard;
        // Writes what points at the new place. On an error the folder goes back.
        std::function<PrefixMove::Failure()> commit;
        Uninstall::Trash trash;
    };

    explicit PrefixMoveJob(QObject *parent = nullptr);
    ~PrefixMoveJob() override;

    // Adds up `from` off the main thread. With `to`, also whether its drive has room, which only a
    // move or copy to another drive needs.
    Q_INVOKABLE void measure(const QString &from, const QString &to, bool otherDrive);
    // Whether a move from `from` to `to` would be a rename.
    bool sameDrive(const QString &from, const QString &to) const;

    // The result comes as finished(), before this returns when a rename does it.
    void start(const QString &from, const QString &to, bool keepSource, const Hooks &hooks);
    Q_INVOKABLE void cancel();

    // Bytes free on the drive a folder at `to` would go to; -1 when unknown.
    qint64 freeSpace(const QString &to) const;
    // Whether LATTIS_PREFIX_HOLD names the stage, for the prefix at `from`.
    static bool held(const char *stage, const QString &from);

    // Tests stand in for the drive.
    void setFiles(std::shared_ptr<PrefixMove::Files> files) { m_files = std::move(files); }

    bool running() const { return m_move != nullptr; }
    bool copyOnly() const { return m_keepSource; }
    QString stage() const;
    double progress() const;
    QString status() const;
    QString file() const;
    double doneBytes() const { return double(m_progress.bytes); }
    double totalBytes() const { return double(m_progress.totalBytes); }
    bool cancelling() const { return running() && m_cancel->load(); }
    bool cancellable() const { return running() && !m_trashing && !m_cancel->load(); }
    QString size() const { return m_size; }
    QString noRoom() const { return m_noRoom; }

signals:
    void changed();
    void measured();
    // {ok, cancelled, error, reason, action, file (the error as PrefixMove::Failure has it),
    // left (the old folder the trash refused, absolute)}
    void finished(const QVariantMap &result);

private:
    void copied();
    void putInPlace();
    void trashSource();
    void end(const PrefixMove::Failure &failure, bool cancelled = false, const QString &left = {});

    std::shared_ptr<PrefixMove::Files> m_files;
    std::shared_ptr<PrefixMove::Move> m_move;
    std::shared_ptr<std::atomic_bool> m_cancel = std::make_shared<std::atomic_bool>(false);
    Hooks m_hooks;
    PrefixMove::Progress m_progress;
    QString m_from;
    bool m_keepSource = false;
    bool m_trashing = false;
    std::atomic_bool m_quit = false;
    QFutureWatcher<PrefixMove::Move::Outcome> m_copy;
    QFutureWatcher<QString> m_trash;

    std::shared_ptr<std::atomic_bool> m_cancelMeasure;
    QFutureWatcher<PrefixMove::Size> m_measure;
    QString m_measureTarget;
    bool m_measureRoom = false;
    QString m_size;
    QString m_noRoom;
};
