#include "prefixbatch.h"
#include "runlogged.h"

#include <QFileInfo>
#include <QThread>
#include <QtConcurrentRun>

#include <algorithm>

PrefixBatch::PrefixBatch(PrefixMoveJob &job, QObject *parent)
    : QObject(parent)
    , m_job(job)
{
    connect(&m_job, &PrefixMoveJob::changed, this, &PrefixBatch::jobChanged);
    connect(&m_job, &PrefixMoveJob::finished, this, &PrefixBatch::jobFinished);
}

PrefixBatch::~PrefixBatch()
{
    // The job takes its own unfinished copy away; nothing here may start another.
    m_job.disconnect(this);
    if (m_cancelMeasure)
        m_cancelMeasure->store(true);
    for (QFuture<void> &measure : m_measures)
        measure.waitForFinished();
}

void PrefixBatch::measure(const QList<Item> &items)
{
    m_sizes.clear();
    runMeasure(items);
}

void PrefixBatch::runMeasure(const QList<Item> &items)
{
    if (m_cancelMeasure)
        m_cancelMeasure->store(true);
    m_cancelMeasure = std::make_shared<std::atomic_bool>(false);
    m_measures.removeIf([](const QFuture<void> &f) { return f.isFinished(); });

    QList<Item> walk;
    for (const Item &item : items) {
        if (item.state == State::Move)
            walk.append(item);
        else if (item.state == State::Assign)
            m_sizes.insert(item.id, 0.0);
    }
    m_unmeasured = int(walk.size());
    emit sizesChanged();
    emit changed();
    if (walk.isEmpty())
        return;
    m_measures.append(runLogged([this, walk, cancel = m_cancelMeasure] {
        for (const Item &item : walk) {
            while (PrefixMoveJob::held("adding", item.from) && !cancel->load())
                QThread::msleep(20);
            PrefixMove::Size size = PrefixMove::measure(item.from, cancel.get());
            // A rename may have taken the folder to its new place first.
            if ((!size.error.isEmpty() || !QFileInfo(item.from).isDir()) && QFileInfo(item.to).isDir())
                size = PrefixMove::measure(item.to, cancel.get());
            if (cancel->load())
                return;
            const double bytes = size.error.isEmpty() ? double(size.bytes) : -1.0;
            QMetaObject::invokeMethod(this, [this, id = item.id, bytes, cancel] {
                if (cancel != m_cancelMeasure)
                    return;
                m_sizes.insert(id, bytes);
                --m_unmeasured;
                emit sizesChanged();
                emit changed();
            }, Qt::QueuedConnection);
        }
    }));
}

void PrefixBatch::start(QList<Item> items, const Hooks &hooks)
{
    if (m_running)
        return;
    std::stable_partition(items.begin(), items.end(), [](const Item &i) { return i.state != State::Assign; });
    m_items = items;
    m_hooks = hooks;
    m_at = 0;
    m_fraction = 0;
    m_running = true;
    m_cancel = false;
    m_waiting = false;
    m_moved.clear();
    m_skipped.clear();
    m_left.clear();
    QList<Item> unknown;
    for (const Item &item : std::as_const(m_items)) {
        if (!m_sizes.contains(item.id))
            unknown.append(item);
    }
    if (!unknown.isEmpty())
        runMeasure(unknown);
    emit changed();
    QMetaObject::invokeMethod(this, &PrefixBatch::next, Qt::QueuedConnection);
}

void PrefixBatch::cancel()
{
    if (!cancellable())
        return;
    m_cancel = true;
    if (m_waiting)
        m_job.cancel();
    emit changed();
}

void PrefixBatch::next()
{
    if (!m_running || m_waiting)
        return;
    if (m_at >= m_items.size() || m_cancel) {
        end(m_at < m_items.size());
        return;
    }
    const Item listed = m_items.at(m_at);
    // A copy: a move that ends at once may end the batch, which drops m_hooks, while one of them runs.
    const Hooks hooks = m_hooks;
    m_item = hooks.check(listed.id);
    if (m_item.title.isEmpty())
        m_item.title = listed.title;
    if (m_item.from.isEmpty())
        m_item.from = listed.from;
    if (m_item.state == State::Blocked) {
        skip(m_item, {m_item.why, m_item.reason});
        advance();
    } else if (m_item.state == State::Assign) {
        if (const QString error = hooks.assign(m_item); !error.isEmpty())
            skip(m_item, {error, tr("Not saved")});
        else
            m_moved.append(QVariantMap{{QStringLiteral("id"), m_item.id}, {QStringLiteral("title"), m_item.title}});
        advance();
    } else {
        // Set first: a rename that fails is finished() before move() returns.
        m_waiting = true;
        if (const PrefixMove::Failure error = hooks.move(m_item); !error.isEmpty()) {
            m_waiting = false;
            skip(m_item, error);
            advance();
        }
    }
}

void PrefixBatch::jobChanged()
{
    if (!m_waiting || !m_job.running())
        return;
    const QString stage = m_job.stage();
    // While the unfinished copy is removed the bar stays where it was.
    if (stage == QLatin1String("copying"))
        m_fraction = qMax(0.0, m_job.progress());
    else if (stage != QLatin1String("removing"))
        m_fraction = 1;
    emit changed();
}

void PrefixBatch::jobFinished(const QVariantMap &result)
{
    if (!m_waiting)
        return;
    m_waiting = false;
    const QVariantMap game{{QStringLiteral("id"), m_item.id}, {QStringLiteral("title"), m_item.title}};
    if (result.value(QStringLiteral("cancelled")).toBool()) {
        end(true);
        return;
    }
    if (const QString error = result.value(QStringLiteral("error")).toString(); !error.isEmpty()) {
        skip(m_item, {error, result.value(QStringLiteral("reason")).toString(),
                      result.value(QStringLiteral("action")).toString(), result.value(QStringLiteral("file")).toString()});
    } else {
        m_moved.append(game);
        if (const QString left = result.value(QStringLiteral("left")).toString(); !left.isEmpty()) {
            QVariantMap row = game;
            row.insert(QStringLiteral("path"), m_hooks.written(left));
            m_left.append(row);
        }
    }
    advance();
}

void PrefixBatch::skip(const Item &item, const PrefixMove::Failure &why)
{
    m_skipped.append(QVariantMap{{QStringLiteral("id"), item.id},
                                 {QStringLiteral("title"), item.title},
                                 {QStringLiteral("why"), why.text},
                                 {QStringLiteral("reason"), why.reason.isEmpty() ? tr("Not moved") : why.reason},
                                 {QStringLiteral("action"), why.action},
                                 {QStringLiteral("file"), why.file},
                                 {QStringLiteral("from"), item.from.isEmpty() ? QString() : m_hooks.written(item.from)}});
}

// Through the event loop, so progress is drawn and cancel() can be pressed between two renames.
void PrefixBatch::advance()
{
    ++m_at;
    m_fraction = 0;
    if (m_at >= m_items.size()) {
        end(false);
        return;
    }
    emit changed();
    QMetaObject::invokeMethod(this, &PrefixBatch::next, Qt::QueuedConnection);
}

void PrefixBatch::end(bool cancelled)
{
    m_running = false;
    m_cancel = false;
    m_hooks = {};
    emit changed();
    emit finished({{QStringLiteral("cancelled"), cancelled},
                   {QStringLiteral("moved"), m_moved},
                   {QStringLiteral("skipped"), m_skipped},
                   {QStringLiteral("left"), m_left}});
}

QVariantList PrefixBatch::items() const
{
    QVariantList out;
    for (const Item &item : m_items)
        out.append(QVariantMap{{QStringLiteral("id"), item.id}, {QStringLiteral("title"), item.title}});
    return out;
}

double PrefixBatch::totalBytes() const
{
    double total = 0;
    for (const Item &item : m_items)
        total += sizeOf(item.id);
    return total;
}

double PrefixBatch::doneBytes() const
{
    double done = 0;
    for (int i = 0; i < m_at && i < m_items.size(); ++i)
        done += sizeOf(m_items.at(i).id);
    if (m_running && m_at < m_items.size())
        done += sizeOf(m_items.at(m_at).id) * m_fraction;
    return done;
}

double PrefixBatch::progress() const
{
    if (m_items.isEmpty())
        return 0;
    const double total = totalBytes();
    // Until every size is known, bytes would jump back as they come in.
    const bool sized = std::all_of(m_items.cbegin(), m_items.cend(), [this](const Item &i) {
        return m_sizes.value(i.id, -1.0).toDouble() >= 0;
    });
    if (sized && total > 0)
        return doneBytes() / total;
    return (qMin<qsizetype>(m_at, m_items.size()) + (m_running ? m_fraction : 0)) / double(m_items.size());
}
