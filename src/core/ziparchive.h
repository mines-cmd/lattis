#pragma once

#include <QByteArray>
#include <QString>

#include <optional>

struct archive;

// A small zip writer for what the user attaches to an issue (see docs/code/core.md). Backups are tar.zst and
// have their own writer in backup/.
namespace ZipArchive {
class Writer
{
public:
    Writer() = default;
    ~Writer();
    Writer(const Writer &) = delete;
    Writer &operator=(const Writer &) = delete;

    // Creates `path` owner-only; false with error() set when it can't.
    bool open(const QString &path);
    bool addData(const QString &name, const QByteArray &data);
    bool finish();
    // Closes without finishing and removes the file.
    void abort();

    QString error() const { return m_error; }

private:
    bool fail(const QString &error);

    struct archive *m_archive = nullptr;
    QString m_path;
    int m_fd = -1;
    QString m_error;
};

// The contents of the entry called `name`; nullopt when the zip or the entry isn't there.
std::optional<QByteArray> read(const QString &path, const QString &name);
}
