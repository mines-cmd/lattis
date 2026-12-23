#pragma once

#include "applog.h"

#include <QByteArray>
#include <QString>

#include <atomic>

// The files in <logs>/launch, which games and launchers write themselves. See docs/code/core.md.
namespace GameLogs {
// Overwrites the secrets in a file with '*', in place and without changing its length, so the process
// still writing it is not disturbed. `stop` ends it early.
void mask(const QString &path, const std::atomic<bool> *stop = nullptr);

// Cuts a file past `maxBytes` down to its newest half. Left alone while another process has it open:
// that one's output would go on into the file replaced.
void trim(const QString &path, qint64 maxBytes = AppLog::kMaxBytes);

// The same masking of a log's text held in memory.
QByteArray masked(QByteArray bytes);

// Every log in `folder`: steam.log trimmed, the secrets of all masked.
void sweep(const QString &folder, const std::atomic<bool> *stop = nullptr);

inline const QString kSteamLog = QStringLiteral("steam.log");
}
