#pragma once

#include <QDateTime>
#include <QString>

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

// `bytes` with every occurrence of `home` as a path (not as the start of a longer name) replaced by `~`.
QByteArray hideHome(QByteArray bytes, const QString &home);
}
