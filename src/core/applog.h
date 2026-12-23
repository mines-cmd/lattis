#pragma once

#include <QDateTime>
#include <QString>

#include <csignal>
#include <cstddef>
#include <memory>

// See docs/code/core.md.
namespace AppLog {
inline constexpr qint64 kMaxBytes = 10 * 1024 * 1024;
inline constexpr int kKeep = 10;
inline constexpr int kVerboseHours = 24;
inline constexpr int kRingLines = 256;
inline constexpr int kRingLineBytes = 512;
inline constexpr std::size_t kThreadStackBytes = 64 * 1024;

struct Options {
    QString dir; // empty: dir()
    qint64 maxBytes = kMaxBytes;
    QDateTime started; // invalid: now
};

void install(const Options &options = {});
void setScale(qreal scale);
// Debug lines of every lattis.* category and QML binding removals on or off, and the header's `verbose:` field.
// `QT_LOGGING_RULES` still wins, as Qt orders it. A no-op for the filter when nothing changed.
void setVerbose(bool on);
// Whether a `verbose_logs` turned on at `since` still holds at `now`: for kVerboseHours, never from the future.
bool verboseActive(const QDateTime &since, const QDateTime &now = QDateTime::currentDateTimeUtc());
void finish(int exitCode);
void discard();
void close();
void prune();
// The newest log's file name when that run didn't end with `exited with 0` or holds a `crashed:` line, else empty.
// Call it before install(), which makes the new file. `folder` empty: dir().
QString lastRunCrashed(const QString &folder = {});
QString dir();
QString currentFile();
// The calling thread's backtrace, under `title`, written to the log's file. Async-signal-safe, for a
// handler that runs on a thread the watchdog found stuck. A null title only loads what the first call
// needs, which a handler mustn't.
void writeBacktrace(const char *title);

namespace detail {
// Inline, so that code which starts threads needs no link to the log.
class ThreadStack
{
public:
    ThreadStack()
    {
        stack_t current{};
        // A sanitizer may have set one up already.
        if (sigaltstack(nullptr, &current) != 0 || !(current.ss_flags & SS_DISABLE))
            return;
        m_memory.reset(new char[kThreadStackBytes]);
        stack_t stack{};
        stack.ss_sp = m_memory.get();
        stack.ss_size = kThreadStackBytes;
        if (sigaltstack(&stack, nullptr) != 0)
            m_memory.reset();
    }
    ~ThreadStack()
    {
        if (!m_memory)
            return;
        stack_t off{};
        off.ss_flags = SS_DISABLE;
        sigaltstack(&off, nullptr);
    }
    ThreadStack(const ThreadStack &) = delete;
    ThreadStack &operator=(const ThreadStack &) = delete;

private:
    std::unique_ptr<char[]> m_memory;
};
}

inline void prepareThread()
{
    thread_local const detail::ThreadStack stack;
}
}
