#include "watchdog.h"

#include "applog.h"

#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QLoggingCategory>
#include <QMutex>
#include <QThread>
#include <QWaitCondition>

#include <csignal>
#include <pthread.h>

Q_LOGGING_CATEGORY(lcWatchdog, "lattis.watchdog")

namespace Watchdog {
namespace {
// Not SIGRTMIN itself: glibc and Qt's own helpers may use the first of them.
int backtraceSignal()
{
    return SIGRTMIN + 1;
}

std::atomic<bool> backtraceWritten{false};

// Only async-signal-safe calls: it runs inside whatever the main thread was doing.
void writeMainBacktrace(int)
{
    AppLog::writeBacktrace("main thread backtrace:\n");
    backtraceWritten.store(true);
}
}

Tracker::Step Tracker::tick(qint64 nowMs, quint64 answered)
{
    Step step;
    const qint64 gap = m_last < 0 ? 0 : nowMs - m_last;
    m_last = nowMs;
    if (gap > kSleepGapMs) {
        // The machine slept, or the process was stopped: what was waiting for an answer says nothing.
        m_outstanding = false;
        m_frozen = false;
        step.slept = true;
    }
    if (m_outstanding && answered >= m_sent) {
        m_outstanding = false;
        if (m_frozen) {
            m_frozen = false;
            step.recovered = true;
            step.seconds = (nowMs - m_sentAt) / 1000;
        }
    }
    if (!m_outstanding) {
        m_outstanding = true;
        m_sent += 1;
        m_sentAt = nowMs;
        step.post = true;
        step.ping = m_sent;
    } else if (!m_frozen && nowMs - m_sentAt >= kFreezeMs) {
        m_frozen = true;
        step.froze = true;
        step.seconds = (nowMs - m_sentAt) / 1000;
    }
    return step;
}

bool underDebugger()
{
    QFile status(QStringLiteral("/proc/self/status"));
    if (!status.open(QIODevice::ReadOnly))
        return false;
    const QByteArrayList lines = status.readAll().split('\n');
    for (const QByteArray &line : lines) {
        if (line.startsWith("TracerPid:"))
            return line.mid(10).trimmed().toLongLong() != 0;
    }
    return false;
}

struct Handle::Impl : QThread {
    QMutex mutex;
    QWaitCondition wake;
    bool stopping = false;
    // Only a freeze that was written is followed by "responding again".
    bool reported = false;
    std::atomic<quint64> answered{0};
    pthread_t mainThread = pthread_self();
    QObject *context = QCoreApplication::instance();
    struct sigaction previous{};

    Impl()
    {
        // The first call loads libgcc, which the signal handler must not do.
        AppLog::writeBacktrace(nullptr);
        struct sigaction action{};
        action.sa_handler = writeMainBacktrace;
        action.sa_flags = SA_ONSTACK | SA_RESTART;
        sigemptyset(&action.sa_mask);
        sigaction(backtraceSignal(), &action, &previous);
        setObjectName(QStringLiteral("watchdog"));
    }

    ~Impl() override
    {
        {
            const QMutexLocker lock(&mutex);
            stopping = true;
        }
        wake.wakeAll();
        wait();
        sigaction(backtraceSignal(), &previous, nullptr);
    }

    void freeze(int seconds)
    {
        if (underDebugger())
            return;
        reported = true;
        qCWarning(lcWatchdog, "main thread not responding for %d s", seconds);
        backtraceWritten.store(false);
        if (pthread_kill(mainThread, backtraceSignal()) != 0)
            return;
        // The main thread writes it itself, if it can; not worth waiting long.
        for (int i = 0; i < 50 && !backtraceWritten.load(); ++i)
            msleep(10);
    }

    void run() override
    {
        AppLog::prepareThread();
        Tracker tracker;
        QElapsedTimer clock;
        clock.start();
        QMutexLocker lock(&mutex);
        while (!stopping) {
            const Tracker::Step step = tracker.tick(clock.elapsed(), answered.load());
            lock.unlock();
            if (step.slept)
                qCDebug(lcWatchdog, "the machine slept: watching from the start");
            if (step.recovered && reported) {
                reported = false;
                qCWarning(lcWatchdog, "main thread responding again after %lld s", step.seconds);
            }
            if (step.froze)
                freeze(int(step.seconds));
            if (step.post) {
                const quint64 ping = step.ping;
                QMetaObject::invokeMethod(context, [this, ping] { answered.store(ping); }, Qt::QueuedConnection);
            }
            lock.relock();
            if (!stopping)
                wake.wait(&mutex, kTickMs);
        }
    }
};

Handle::Handle() : m_impl(std::make_unique<Impl>())
{
    m_impl->start();
}

Handle::~Handle() = default;
}
