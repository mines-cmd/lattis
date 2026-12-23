#pragma once

#include <QFutureWatcher>
#include <QtConcurrent>

#include "runlogged.h"

#include <deque>
#include <functional>

// See docs/code/core.md.

// Runs `work` on a worker thread and `done` with its result on `context`'s, then `next`.
template<typename Result, typename Work, typename Done>
void inBackground(QObject *context, Work work, Done done, std::function<void()> next = {})
{
    auto *watcher = new QFutureWatcher<Result>(context);
    QObject::connect(watcher, &QFutureWatcherBase::finished, context, [watcher, done, next] {
        done(watcher->result());
        watcher->deleteLater();
        if (next)
            next();
    });
    watcher->setFuture(runLogged(std::move(work)));
}

// inBackground() jobs run one at a time, in the order asked.
class BackgroundQueue
{
public:
    template<typename Result, typename Work, typename Done>
    void add(QObject *context, Work work, Done done)
    {
        m_jobs.push_back([this, context, work, done] {
            inBackground<Result>(context, work, done, [this] { startNext(); });
        });
        if (!m_running)
            startNext();
    }

private:
    void startNext()
    {
        m_running = !m_jobs.empty();
        if (!m_running)
            return;
        const auto job = std::move(m_jobs.front());
        m_jobs.pop_front();
        job();
    }

    std::deque<std::function<void()>> m_jobs;
    bool m_running = false;
};
