#include "crashreport.h"
#include "applog.h"
#include "gamelogs.h"
#include "ziparchive.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

namespace CrashReport {
namespace {
// What a launch log keeps in a report: its newest part, which is the run the report is about.
constexpr qint64 kLaunchLogBytes = 1024 * 1024;
constexpr int kStampLength = 22; // lattis-YYYYMMDD-HHMMSS

QStringList sortedNewestFirst(QStringList files)
{
    std::sort(files.begin(), files.end(), [](const QString &a, const QString &b) {
        const int order = a.left(kStampLength).compare(b.left(kStampLength));
        return order != 0 ? order > 0 : a.size() > b.size();
    });
    return files;
}

QByteArray readTail(const QString &path, qint64 limit)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    if (limit > 0 && file.size() > limit)
        file.seek(file.size() - limit);
    return file.readAll();
}

bool nameChar(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '-'
        || c == '.';
}
}

QByteArray hideHome(QByteArray bytes, const QString &home)
{
    QByteArray folder = QFile::encodeName(home);
    while (folder.size() > 1 && folder.endsWith('/'))
        folder.chop(1);
    if (folder.size() < 2)
        return bytes;
    qsizetype from = 0;
    while ((from = bytes.indexOf(folder, from)) >= 0) {
        const qsizetype end = from + folder.size();
        if (end < bytes.size() && nameChar(bytes.at(end))) {
            from = end;
            continue;
        }
        bytes.replace(from, folder.size(), "~");
        ++from;
    }
    return bytes;
}

Result make(const Options &options)
{
    const QString logDir = options.logDir.isEmpty() ? AppLog::dir() : options.logDir;
    const QString home = options.home.isEmpty() ? QDir::homePath() : options.home;
    const QDateTime now = options.now.isValid() ? options.now : QDateTime::currentDateTime();
    const QString log = options.log.isEmpty() ? AppLog::currentFile() : options.log;
    if (!QFileInfo::exists(log))
        return {{}, QObject::tr("The log %1 doesn't exist").arg(QFileInfo(log).fileName())};

    static const QRegularExpression ours(QStringLiteral("^lattis-\\d{8}-\\d{6}(-\\d+)?\\.log$"));
    const QDir folder(logDir);
    const QString logName = QFileInfo(log).fileName();
    const QStringList logs = sortedNewestFirst(folder.entryList(QDir::Files).filter(ours));
    QString before;
    for (const QString &name : logs) {
        if (name.left(kStampLength) < logName.left(kStampLength)) {
            before = name;
            break;
        }
    }

    // The launch logs of those runs: written since the earlier one started.
    const QString oldest = before.isEmpty() ? logName : before;
    const QDateTime since = QDateTime::fromString(oldest.mid(7, 15), QStringLiteral("yyyyMMdd-HHmmss"));

    const QString zip = folder.filePath(
        QStringLiteral("lattis-report-%1.zip").arg(now.toString(QStringLiteral("yyyyMMdd-HHmmss"))));
    ZipArchive::Writer writer;
    if (!writer.open(zip))
        return {{}, writer.error()};
    const auto add = [&](const QString &name, const QByteArray &bytes) {
        return writer.addData(name, hideHome(GameLogs::masked(bytes), home));
    };
    bool ok = add(logName, readTail(log, 0));
    if (ok && !before.isEmpty())
        ok = add(before, readTail(folder.filePath(before), 0));
    if (ok) {
        const QDir launch(folder.filePath(QStringLiteral("launch")));
        for (const QFileInfo &info : launch.entryInfoList({QStringLiteral("*.log")}, QDir::Files | QDir::NoSymLinks,
                                                          QDir::Name)) {
            if (since.isValid() && info.lastModified() < since)
                continue;
            if (!add(QStringLiteral("launch/") + info.fileName(), readTail(info.filePath(), kLaunchLogBytes))) {
                ok = false;
                break;
            }
        }
    }
    if (!ok || !writer.finish())
        return {{}, writer.error()};

    static const QRegularExpression reports(QStringLiteral("^lattis-report-\\d{8}-\\d{6}\\.zip$"));
    QStringList old = folder.entryList(QDir::Files, QDir::Name | QDir::Reversed).filter(reports);
    for (qsizetype i = kKeep; i < old.size(); ++i)
        QFile::remove(folder.filePath(old.at(i)));
    return {zip, {}};
}

void reveal(const QString &path, std::function<void(const QString &folder)> fallback)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("/org/freedesktop/FileManager1"),
        QStringLiteral("org.freedesktop.FileManager1"), QStringLiteral("ShowItems"));
    message << QStringList{QUrl::fromLocalFile(path).toString()} << QString();
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message, 3000));
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, watcher,
                     [watcher, path, fallback = std::move(fallback)] {
                         watcher->deleteLater();
                         if (watcher->isError() && fallback)
                             fallback(QFileInfo(path).absolutePath());
                     });
}
}
