#include "gamelogs.h"

#include "atomicwrite.h"
#include "redact.h"

#include <QDir>
#include <QFile>

#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace GameLogs {
namespace {
constexpr qsizetype kChunk = 1024 * 1024;
// Read again after a chunk that ends inside a line, for a secret cut in two there.
constexpr qsizetype kOverlap = 4096;

// Cheap, and true for every line one of Redact's patterns can match: most lines are none.
bool mayHoldSecret(const QByteArray &line)
{
    if (line.contains('@') || (line.contains('?') && line.contains('=')))
        return true;
    const QByteArray lower = line.toLower();
    for (const char *word : {"password", "passwd", "token", "secret", "apikey", "api_key", "api-key", "cookie",
                             "caldera"}) {
        if (lower.contains(word))
            return true;
    }
    return false;
}

void maskLines(QByteArray &bytes)
{
    for (qsizetype from = 0; from < bytes.size();) {
        const qsizetype newline = bytes.indexOf('\n', from);
        const qsizetype to = newline < 0 ? bytes.size() : newline;
        const QByteArray line = bytes.mid(from, to - from);
        if (mayHoldSecret(line)) {
            // Latin-1 gives one character per byte, whatever the program wrote.
            QString text = QString::fromLatin1(line);
            Redact::mask(text);
            bytes.replace(from, line.size(), text.toLatin1());
        }
        from = to + 1;
    }
}

// Writes only the bytes that differ.
bool writeChanges(int fd, const QByteArray &before, const QByteArray &after, qint64 at)
{
    for (qsizetype i = 0; i < after.size();) {
        if (before.at(i) == after.at(i)) {
            ++i;
            continue;
        }
        qsizetype end = i + 1;
        while (end < after.size() && before.at(end) != after.at(end))
            ++end;
        if (::pwrite(fd, after.constData() + i, size_t(end - i), off_t(at + i)) != end - i)
            return false;
        i = end;
    }
    return true;
}

// Whether another process has the file open. Ours are left out: only the masking holds one.
bool heldOpen(const QByteArray &path)
{
    struct stat file{};
    if (::stat(path.constData(), &file) != 0)
        return false;
    const QString self = QString::number(::getpid());
    const QStringList processes = QDir(QStringLiteral("/proc")).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString &pid : processes) {
        if (pid == self || !pid.at(0).isDigit())
            continue;
        const QString folder = QStringLiteral("/proc/%1/fd").arg(pid);
        const QStringList descriptors = QDir(folder).entryList(QDir::AllEntries | QDir::System | QDir::NoDotAndDotDot);
        for (const QString &descriptor : descriptors) {
            struct stat open{};
            if (::stat(QFile::encodeName(folder + u'/' + descriptor).constData(), &open) == 0
                && open.st_dev == file.st_dev && open.st_ino == file.st_ino)
                return true;
        }
    }
    return false;
}
}

void mask(const QString &path, const std::atomic<bool> *stop)
{
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDWR | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return;
    struct stat info{};
    if (::fstat(fd, &info) == 0 && S_ISREG(info.st_mode)) {
        QByteArray chunk;
        for (qint64 at = 0; !(stop && *stop);) {
            chunk.resize(kChunk);
            const ssize_t read = ::pread(fd, chunk.data(), kChunk, off_t(at));
            if (read <= 0)
                break;
            const bool full = read == kChunk;
            const qsizetype newline = full ? chunk.lastIndexOf('\n') : -1;
            chunk.resize(newline < 0 ? read : newline + 1);
            QByteArray masked = chunk;
            maskLines(masked);
            // The end of the file as it is now; what is appended later is for the next time.
            if (!writeChanges(fd, chunk, masked, at) || !full)
                break;
            at += newline < 0 ? read - kOverlap : newline + 1;
        }
    }
    ::close(fd);
}

void trim(const QString &path, qint64 maxBytes)
{
    QFile file(path);
    if (file.size() <= maxBytes || heldOpen(QFile::encodeName(path)) || !file.open(QIODevice::ReadOnly)
        || !file.seek(file.size() - maxBytes / 2))
        return;
    QByteArray tail = file.readAll();
    file.close();
    const qsizetype newline = tail.indexOf('\n');
    if (newline >= 0 && newline + 1 < tail.size())
        tail.remove(0, newline + 1);
    // Before it is written, so an unfinished copy never holds a secret.
    maskLines(tail);
    writeAtomically(path, "[Lattis removed the older output]\n" + tail);
}

QByteArray masked(QByteArray bytes)
{
    maskLines(bytes);
    return bytes;
}

void sweep(const QString &folder, const std::atomic<bool> *stop)
{
    const QDir dir(folder);
    const QStringList files = dir.entryList({QStringLiteral("*.log")}, QDir::Files | QDir::NoSymLinks);
    for (const QString &name : files) {
        if (stop && *stop)
            return;
        if (name == kSteamLog)
            trim(dir.filePath(name));
        mask(dir.filePath(name), stop);
    }
}
}
