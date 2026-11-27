#include "archiveunpacker.h"

#include <QCoreApplication>
#include <QFile>

#include <archive.h>
#include <archive_entry.h>

namespace {
QString tr(const char *text)
{
    return QCoreApplication::translate("ArchiveUnpacker", text);
}

QString archiveError(struct archive *a)
{
    return QString::fromLocal8Bit(archive_error_string(a));
}
}

void ArchiveUnpacker::Free::operator()(struct archive *a) const
{
    archive_read_free(a);
}

ArchiveUnpacker::ArchiveUnpacker(const QString &path, Formats formats, const std::atomic_bool *cancel)
    : m_archive(archive_read_new())
    , m_cancel(cancel)
{
    archive_read_support_filter_all(m_archive.get());
    if (formats == Formats::TarAndZip)
        archive_read_support_format_zip(m_archive.get());
    archive_read_support_format_tar(m_archive.get());
    if (archive_read_open_filename(m_archive.get(), QFile::encodeName(path).constData(), 64 * 1024) != ARCHIVE_OK)
        m_error = tr("Couldn't open the download: %1").arg(archiveError(m_archive.get()));
}

ArchiveUnpacker::~ArchiveUnpacker() = default;

bool ArchiveUnpacker::cancelRequested()
{
    m_cancelled = m_cancelled || (m_cancel && m_cancel->load());
    return m_cancelled;
}

bool ArchiveUnpacker::next()
{
    if (!m_error.isEmpty())
        return false;
    const int status = archive_read_next_header(m_archive.get(), &m_entry);
    if (status != ARCHIVE_OK && status != ARCHIVE_WARN) {
        if (status != ARCHIVE_EOF)
            m_error = tr("Couldn't read the download: %1").arg(archiveError(m_archive.get()));
        return false;
    }
    if (cancelRequested())
        return false;
    const QString path = QString::fromUtf8(archive_entry_pathname(m_entry));
    m_parts = path.split(u'/', Qt::SkipEmptyParts);
    if (path.startsWith(u'/') || m_parts.contains(QStringLiteral(".."))) {
        m_error = tr("The download holds a path that leads outside its folder, so it was not unpacked");
        return false;
    }
    return true;
}

bool ArchiveUnpacker::isFile() const
{
    return archive_entry_filetype(m_entry) == AE_IFREG;
}

bool ArchiveUnpacker::isSymlink() const
{
    return archive_entry_filetype(m_entry) == AE_IFLNK;
}

bool ArchiveUnpacker::isHardlink() const
{
    return archive_entry_hardlink(m_entry);
}

bool ArchiveUnpacker::hasLinkTarget() const
{
    return archive_entry_symlink(m_entry);
}

QString ArchiveUnpacker::linkTarget() const
{
    return QString::fromUtf8(archive_entry_symlink(m_entry));
}

qint64 ArchiveUnpacker::size() const
{
    return archive_entry_size(m_entry);
}

bool ArchiveUnpacker::copyTo(QFile &out, QString *reason, qint64 *total, qint64 totalLimit)
{
    char block[64 * 1024];
    for (;;) {
        if (cancelRequested())
            return false;
        const la_ssize_t n = archive_read_data(m_archive.get(), block, sizeof block);
        if (n == 0)
            return true;
        if (total)
            *total += qMax<la_ssize_t>(n, 0);
        const bool over = total && *total > totalLimit;
        if (n < 0 || over || out.write(block, n) != n) {
            *reason = n < 0 ? archiveError(m_archive.get()) : over ? tr("it is too large") : out.errorString();
            return false;
        }
    }
}
