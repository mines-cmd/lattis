#pragma once

#include <QByteArray>
#include <QtGlobal>

#include <atomic>
#include <memory>

// See docs/code/core.md.
namespace Watchdog {
inline constexpr qint64 kTickMs = 1000;
inline constexpr qint64 kFreezeMs = 5000;
inline constexpr qint64 kSleepGapMs = 10000;

// What the watchdog's thread decides each tick, from the clock alone (no thread, no signals), so
// a test drives it with a fake one.
class Tracker
{
public:
    struct Step {
        // Send the main thread a new ping, whose number is `ping`.
        bool post = false;
        quint64 ping = 0;
        bool froze = false;
        bool recovered = false;
        // Seconds the main thread was stuck, when it has just come back.
        qint64 seconds = 0;
        // The gap since the last tick was a sleep, not a freeze.
        bool slept = false;
    };

    // `answered` is the number of the last ping the main thread got back.
    Step tick(qint64 nowMs, quint64 answered);

private:
    qint64 m_last = -1;
    quint64 m_sent = 0;
    qint64 m_sentAt = 0;
    bool m_outstanding = false;
    bool m_frozen = false;
};

// Whether /proc/self/status says a debugger is attached.
bool underDebugger();

// Starts the thread, which pings the calling (main) thread. Call once, from the main thread, with
// the application running. The destructor of the handle stops and joins it.
class Handle
{
public:
    Handle();
    ~Handle();
    Handle(const Handle &) = delete;
    Handle &operator=(const Handle &) = delete;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
}
