#pragma once

#include <QDateTime>
#include <QString>

// See docs/code/core.md.
namespace AppLog {
inline constexpr qint64 kMaxBytes = 10 * 1024 * 1024;
inline constexpr int kKeep = 10;

struct Options {
    QString dir; // empty: dir()
    qint64 maxBytes = kMaxBytes;
    QDateTime started; // invalid: now
};

void install(const Options &options = {});
void setScale(qreal scale);
void finish(int exitCode);
void discard();
void close();
void prune();
QString dir();
QString currentFile();
}
