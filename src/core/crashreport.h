#pragma once

#include <QDateTime>
#include <QString>

#include <functional>

// See docs/code/core.md.
namespace CrashReport {
inline constexpr int kKeep = 5;

struct Options {
    QString logDir;  // empty: AppLog::dir()
    QString log;     // the run to report: its log's path (this run's, or the crashed one's)
    QString home;    // empty: the user's home folder
    QDateTime now;   // invalid: now; names the zip
};

struct Result {
    QString path;
    QString error;
};

// Writes <logDir>/lattis-report-<date>-<time>.zip: the log, the run before it, and the launch logs written since
// that run started, each with its secrets masked and the home folder as `~`. Then keeps the newest kKeep reports.
// Blocks on disk: call it off the main thread.
Result make(const Options &options);

// Opens the file manager with `path` selected (org.freedesktop.FileManager1.ShowItems), or calls `fallback` with
// its folder when the file manager can't. Returns at once; needs the event loop.
void reveal(const QString &path, std::function<void(const QString &folder)> fallback);

// `bytes` with every occurrence of `home` as a path (not as the start of a longer name) replaced by `~`.
QByteArray hideHome(QByteArray bytes, const QString &home);
}
