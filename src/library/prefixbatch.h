#pragma once

#include "prefixmovejob.h"

#include <QFutureWatcher>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

#include <atomic>
#include <functional>
#include <memory>

// See docs/code/library.md.
class PrefixBatch : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Reached through Library.prefixBatch")

    Q_PROPERTY(bool running READ running NOTIFY changed)
    Q_PROPERTY(bool cancelling READ cancelling NOTIFY changed)
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY changed)
    // Which prefix runs, from 1, of how many, and its game's title.
    Q_PROPERTY(int index READ index NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    // {id, title} of every game, in the order they run.
    Q_PROPERTY(QVariantList items READ items NOTIFY changed)
    // {id, title}; skipped adds why, reason, action, file (as PrefixMove::Failure has them) and from (the
    // prefix that stayed), left adds path (the old folder the trash refused). Paths have "~".
    Q_PROPERTY(QVariantList moved READ moved NOTIFY changed)
    Q_PROPERTY(QVariantList skipped READ skipped NOTIFY changed)
    Q_PROPERTY(QVariantList left READ left NOTIFY changed)
    // The whole batch's bytes, from the sizes known so far, and how far it is from 0 to 1.
    Q_PROPERTY(double doneBytes READ doneBytes NOTIFY changed)
    Q_PROPERTY(double totalBytes READ totalBytes NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    // By game id; -1 for a prefix that couldn't be read. An id is absent until it's measured.
    Q_PROPERTY(QVariantMap sizes READ sizes NOTIFY sizesChanged)
    Q_PROPERTY(bool measuring READ measuring NOTIFY sizesChanged)

public:
    enum class State { Move, Assign, Blocked };

    // A game whose prefix could go to the default folder. Paths are absolute.
    struct Item
    {
        QString id;
        QString title;
        QString from; // empty when the game has no folder to name
        QString to;   // empty when blocked
        State state = State::Blocked;
        QString why;
        QString reason; // `why` in a few words
        bool madeHere = false;
        bool fromSteam = false;
        bool otherDrive = false;
    };

    struct Hooks
    {
        // The game as it is right now; a blocked one is skipped with its why.
        std::function<Item(const QString &id)> check;
        // Starts the job, whose finished() ends the item; an error means nothing started.
        std::function<PrefixMove::Failure(const Item &)> move;
        // Writes the new folder for a game that has no prefix yet.
        std::function<QString(const Item &)> assign;
        // A path as the results show it.
        std::function<QString(const QString &)> written;
    };

    explicit PrefixBatch(PrefixMoveJob &job, QObject *parent = nullptr);
    ~PrefixBatch() override;

    // Adds up each item's `from` off the main thread, one after another; a new call starts over.
    void measure(const QList<Item> &items);
    // Runs them in this order, those with no prefix yet last. Ends with finished(), never before it returns.
    void start(QList<Item> items, const Hooks &hooks);
    // Takes back the copy under way and starts no more.
    Q_INVOKABLE void cancel();

    bool running() const { return m_running; }
    bool cancelling() const { return m_running && m_cancel; }
    bool cancellable() const { return m_running && !m_cancel && (!m_waiting || m_job.cancellable()); }
    int index() const { return m_running ? m_at + 1 : 0; }
    int count() const { return int(m_items.size()); }
    QString current() const { return m_running ? m_items.value(m_at).title : QString(); }
    QVariantList items() const;
    QVariantList moved() const { return m_moved; }
    QVariantList skipped() const { return m_skipped; }
    QVariantList left() const { return m_left; }
    double doneBytes() const;
    double totalBytes() const;
    double progress() const;
    QVariantMap sizes() const { return m_sizes; }
    bool measuring() const { return m_unmeasured > 0; }

signals:
    void changed();
    void sizesChanged();
    // {cancelled (something was left undone by cancel()), moved, skipped, left}
    void finished(const QVariantMap &result);

private:
    void runMeasure(const QList<Item> &items);
    void next();
    void jobChanged();
    void jobFinished(const QVariantMap &result);
    void skip(const Item &item, const PrefixMove::Failure &why);
    void advance();
    void end(bool cancelled);
    double sizeOf(const QString &id) const { return qMax(0.0, m_sizes.value(id).toDouble()); }

    PrefixMoveJob &m_job;
    Hooks m_hooks;
    QList<Item> m_items;
    Item m_item; // the current one, as check() found it
    int m_at = 0;
    bool m_running = false;
    bool m_cancel = false;
    bool m_waiting = false; // on the job
    double m_fraction = 0;
    QVariantList m_moved;
    QVariantList m_skipped;
    QVariantList m_left;

    QVariantMap m_sizes;
    int m_unmeasured = 0;
    std::shared_ptr<std::atomic_bool> m_cancelMeasure;
    QList<QFuture<void>> m_measures;
};
