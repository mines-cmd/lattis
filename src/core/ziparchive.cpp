#include "ziparchive.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QFile>

#include <archive.h>
#include <archive_entry.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <memory>

namespace ZipArchive {
namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("ZipArchive", text);
}

QString errorOf(struct archive *a)
{
    const char *text = archive_error_string(a);
    return text ? QString::fromLocal8Bit(text) : tr("Unknown error");
}
}

Writer::~Writer()
{
    abort();
}

bool Writer::open(const QString &path)
{
    abort();
    m_error.clear();
    // A report holds logs; the file starts owner-only (the user can loosen it afterwards).
    const int fd = ::open(QFile::encodeName(path).constData(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) {
        m_error = tr("Can't write %1: %2").arg(path, QString::fromLocal8Bit(strerror(errno)));
        return false;
    }
    ::fchmod(fd, 0600);
    m_archive = archive_write_new();
    archive_write_set_format_zip(m_archive);
    if (archive_write_open_fd(m_archive, fd) != ARCHIVE_OK) {
        m_error = tr("Can't write %1: %2").arg(path, errorOf(m_archive));
        archive_write_free(m_archive);
        m_archive = nullptr;
        ::close(fd);
        QFile::remove(path);
        return false;
    }
    m_fd = fd;
    m_path = path;
    return true;
}

bool Writer::addData(const QString &name, const QByteArray &data)
{
    if (!m_archive)
        return false;
    std::unique_ptr<archive_entry, decltype(&archive_entry_free)> entry(archive_entry_new(), archive_entry_free);
    archive_entry_set_pathname(entry.get(), name.toUtf8().constData());
    archive_entry_set_filetype(entry.get(), AE_IFREG);
    archive_entry_set_perm(entry.get(), 0644);
    archive_entry_set_size(entry.get(), data.size());
    archive_entry_set_mtime(entry.get(), QDateTime::currentSecsSinceEpoch(), 0);
    if (archive_write_header(m_archive, entry.get()) < ARCHIVE_WARN)
        return fail(tr("Can't write %1: %2").arg(name, errorOf(m_archive)));
    if (archive_write_data(m_archive, data.constData(), data.size()) != data.size())
        return fail(tr("Can't write %1: %2").arg(name, errorOf(m_archive)));
    return true;
}

bool Writer::finish()
{
    if (!m_archive)
        return false;
    if (archive_write_close(m_archive) != ARCHIVE_OK)
        return fail(tr("Can't write %1: %2").arg(m_path, errorOf(m_archive)));
    archive_write_free(m_archive);
    m_archive = nullptr;
    ::close(m_fd);
    m_fd = -1;
    m_path.clear();
    return true;
}

void Writer::abort()
{
    if (!m_archive)
        return;
    archive_write_free(m_archive);
    m_archive = nullptr;
    ::close(m_fd);
    m_fd = -1;
    QFile::remove(m_path);
    m_path.clear();
}

bool Writer::fail(const QString &error)
{
    m_error = error;
    abort();
    return false;
}

std::optional<QByteArray> read(const QString &path, const QString &name)
{
    std::unique_ptr<struct archive, decltype(&archive_read_free)> a(archive_read_new(), archive_read_free);
    archive_read_support_format_zip(a.get());
    if (archive_read_open_filename(a.get(), QFile::encodeName(path).constData(), 64 * 1024) != ARCHIVE_OK)
        return std::nullopt;
    archive_entry *entry = nullptr;
    while (archive_read_next_header(a.get(), &entry) == ARCHIVE_OK) {
        if (QByteArray(archive_entry_pathname(entry)) != name.toUtf8())
            continue;
        QByteArray data;
        char block[64 * 1024];
        la_ssize_t n;
        while ((n = archive_read_data(a.get(), block, sizeof block)) > 0)
            data.append(block, n);
        if (n < 0)
            return std::nullopt;
        return data;
    }
    return std::nullopt;
}
}
