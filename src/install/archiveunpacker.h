#pragma once

#include <QString>
#include <QStringList>

#include <atomic>
#include <memory>

class QFile;
struct archive;
struct archive_entry;

// See docs/code/install.md.

// Walks a downloaded archive entry by entry, for the unpackers: what they keep and how large it may be is theirs. An
// entry whose path leads outside the archive's folder stops the walk.
class ArchiveUnpacker
{
public:
    enum class Formats { Tar, TarAndZip };

    ArchiveUnpacker(const QString &path, Formats formats, const std::atomic_bool *cancel);
    ~ArchiveUnpacker();

    // Moves to the next entry. False at the end, on a cancel (cancelled()) or on a problem (error()).
    bool next();
    bool cancelled() const { return m_cancelled; }
    QString error() const { return m_error; }

    // The entry's path, split at "/".
    const QStringList &parts() const { return m_parts; }
    bool isFile() const;
    bool isSymlink() const;
    bool isHardlink() const;
    // A symlink entry that names its target.
    bool hasLinkTarget() const;
    QString linkTarget() const;
    qint64 size() const; // as the archive's header has it

    // Writes the entry's bytes to `out`. False on a cancel, or on a failure that `reason` then names. `total` counts
    // the bytes over several entries and fails once it passes `totalLimit`.
    bool copyTo(QFile &out, QString *reason, qint64 *total = nullptr, qint64 totalLimit = 0);

private:
    struct Free
    {
        void operator()(struct archive *a) const;
    };

    bool cancelRequested();

    std::unique_ptr<struct archive, Free> m_archive;
    struct archive_entry *m_entry = nullptr;
    const std::atomic_bool *m_cancel;
    QStringList m_parts;
    QString m_error;
    bool m_cancelled = false;
};
