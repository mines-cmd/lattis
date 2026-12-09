#include "datamover.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDate>
#include <QFile>

#include <algorithm>
#include <cerrno>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace DataMover {
namespace {
constexpr size_t kPiece = 1 << 20;
// The files whose content is compared byte for byte (by checksum) after a copy: the user's settings and keys.
constexpr const char *kChecked[] = {"settings.toml", "credentials.toml"};

QString tr(const char *text)
{
    return QCoreApplication::translate("DataMover", text);
}

fs::path toPath(const QString &path)
{
    return fs::path(QFile::encodeName(path).toStdString());
}

QString toString(const fs::path &path)
{
    return QFile::decodeName(path.c_str());
}

std::error_code lastError()
{
    return {errno, std::generic_category()};
}

bool present(const fs::path &path)
{
    struct stat info;
    return ::lstat(path.c_str(), &info) == 0;
}

bool isFolder(const fs::path &path)
{
    std::error_code ec;
    return fs::is_directory(path, ec);
}

bool isLink(const fs::path &path)
{
    std::error_code ec;
    return fs::is_symlink(path, ec);
}

bool within(const fs::path &path, const fs::path &folder)
{
    std::error_code ec;
    const fs::path inner = fs::weakly_canonical(path, ec);
    const fs::path outer = fs::weakly_canonical(folder, ec);
    const auto [stopped, unused] = std::mismatch(outer.begin(), outer.end(), inner.begin(), inner.end());
    return stopped == outer.end();
}

struct Entry
{
    fs::path relative;
    mode_t mode = 0;
    qint64 size = 0;
    fs::path link;
    timespec accessed{};
    timespec changed{};
};

QString problem(const std::error_code &ec, const fs::path &relative, const QString &what)
{
    if (ec.value() == ENOSPC || ec.value() == EDQUOT)
        return tr("No space left on the target drive.");
    const QString name = relative.empty() ? tr("the folder") : toString(relative);
    return what.arg(name, QString::fromStdString(ec.message()));
}

// Every folder, file and link below `root`, a folder before what it holds. Links aren't followed, and
// sockets and the like aren't listed. Returns why it stopped; empty for none (or a cancel).
QString walk(const fs::path &root, const std::atomic_bool *cancel, std::vector<Entry> *out)
{
    const QString reading = tr("Couldn't read %1: %2.");
    std::vector<fs::path> folders{fs::path()};
    while (!folders.empty()) {
        const fs::path folder = folders.back();
        folders.pop_back();
        std::error_code ec;
        fs::directory_iterator it(folder.empty() ? root : root / folder, ec);
        for (; !ec && it != fs::directory_iterator(); it.increment(ec)) {
            if (cancel && cancel->load())
                return {};
            Entry entry;
            entry.relative = folder / it->path().filename();
            struct stat info;
            if (::lstat(it->path().c_str(), &info) != 0)
                return problem(lastError(), entry.relative, reading);
            if (!S_ISDIR(info.st_mode) && !S_ISREG(info.st_mode) && !S_ISLNK(info.st_mode))
                continue;
            entry.mode = info.st_mode;
            entry.accessed = info.st_atim;
            entry.changed = info.st_mtim;
            if (S_ISREG(info.st_mode))
                entry.size = info.st_size;
            if (S_ISLNK(info.st_mode)) {
                entry.link = fs::read_symlink(it->path(), ec);
                if (ec)
                    return problem(ec, entry.relative, reading);
            }
            if (S_ISDIR(info.st_mode))
                folders.push_back(entry.relative);
            out->push_back(std::move(entry));
        }
        if (ec)
            return problem(ec, folder, reading);
    }
    return {};
}

void setModeAndTimes(const fs::path &path, mode_t mode, const timespec &accessed, const timespec &changed)
{
    // Best effort: a drive that keeps neither still holds the files.
    ::chmod(path.c_str(), mode & 07777);
    const timespec times[2] = {accessed, changed};
    ::utimensat(AT_FDCWD, path.c_str(), times, 0);
}

QByteArray checksum(const fs::path &file)
{
    QFile in(QString::fromStdString(file.string()));
    if (!in.open(QIODevice::ReadOnly))
        return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(&in);
    return hash.result();
}

Result failed(Reason reason, const QString &error)
{
    Result result;
    result.reason = reason;
    result.error = error;
    return result;
}

Result cancelled()
{
    return failed(Reason::Cancelled, tr("Cancelled."));
}

// A name beside `path` that isn't taken: <path>.moving-<date>, then -2, -3...
fs::path asideName(const fs::path &path)
{
    const std::string base = path.string() + ".moving-" + QDate::currentDate().toString(Qt::ISODate).toStdString();
    fs::path candidate = base;
    for (int n = 2; present(candidate); ++n)
        candidate = base + "-" + std::to_string(n);
    return candidate;
}

// Copies every entry under `source` into the new folder `copy`; what an entry's mode and times were are set
// last, so a read-only folder can still be filled.
Result copyTree(Files &files, const fs::path &source, const fs::path &copy, const std::vector<Entry> &entries,
                qint64 total, const std::atomic_bool &cancel, const Report &report)
{
    const QString copying = tr("Couldn't copy %1: %2.");
    if (const std::error_code ec = files.makeFolder(copy))
        return failed(Reason::CopyFailed, problem(ec, {}, copying));
    qint64 done = 0;
    for (const Entry &entry : entries) {
        if (cancel.load())
            return cancelled();
        const fs::path to = copy / entry.relative;
        std::error_code ec;
        if (S_ISDIR(entry.mode)) {
            ec = files.makeFolder(to);
        } else if (S_ISLNK(entry.mode)) {
            ec = files.makeLink(entry.link, to);
        } else {
            const QString name = toString(entry.relative);
            ec = files.copyFile(source / entry.relative, to, [&](qint64 piece) {
                done += piece;
                report({Stage::Copying, done, total, name});
                return !cancel.load();
            });
        }
        if (ec == std::errc::operation_canceled)
            return cancelled();
        if (ec)
            return failed(Reason::CopyFailed, problem(ec, entry.relative, copying));
        if (S_ISLNK(entry.mode)) {
            const timespec times[2] = {entry.accessed, entry.changed};
            ::utimensat(AT_FDCWD, to.c_str(), times, AT_SYMLINK_NOFOLLOW);
        }
    }
    // Deepest first, so a folder's time isn't changed again by what is set inside it.
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if (S_ISDIR(it->mode))
            setModeAndTimes(copy / it->relative, it->mode, it->accessed, it->changed);
    }
    struct stat root;
    if (::stat(source.c_str(), &root) == 0)
        setModeAndTimes(copy, root.st_mode, root.st_atim, root.st_mtim);
    return {};
}

// Whether the copy holds what the source does: the same entries, kinds, sizes and link targets, and the
// same checksum for the settings and the keys.
Result verify(const fs::path &source, const fs::path &copy, std::vector<Entry> sourceEntries,
              const std::atomic_bool &cancel, const Report &report)
{
    const auto mismatch = [](const QString &what) {
        return failed(Reason::VerifyFailed, tr("The copy doesn't match the original (%1).").arg(what));
    };
    std::vector<Entry> copied;
    if (const QString why = walk(copy, &cancel, &copied); !why.isEmpty())
        return failed(Reason::VerifyFailed, why);
    if (cancel.load())
        return cancelled();
    const auto byName = [](const Entry &a, const Entry &b) { return a.relative < b.relative; };
    std::sort(sourceEntries.begin(), sourceEntries.end(), byName);
    std::sort(copied.begin(), copied.end(), byName);
    if (sourceEntries.size() != copied.size())
        return mismatch(tr("%1 files, not %2").arg(copied.size()).arg(sourceEntries.size()));
    const qint64 total = qint64(sourceEntries.size());
    for (size_t i = 0; i < sourceEntries.size(); ++i) {
        const Entry &a = sourceEntries[i];
        const Entry &b = copied[i];
        if (a.relative != b.relative || (a.mode & S_IFMT) != (b.mode & S_IFMT) || a.size != b.size
            || a.link != b.link)
            return mismatch(toString(a.relative));
        if (cancel.load())
            return cancelled();
        report({Stage::Verifying, qint64(i + 1), total, toString(a.relative)});
    }
    for (const char *name : kChecked) {
        if (present(source / name) && checksum(source / name) != checksum(copy / name))
            return mismatch(QString::fromLatin1(name));
    }
    return {};
}
}

void Rate::add(qint64 ms, qint64 done)
{
    m_samples.push_back({ms, done});
    const auto old = std::find_if(m_samples.begin(), m_samples.end(), [ms](const Sample &s) { return ms - s.ms <= kWindowMs; });
    m_samples.erase(m_samples.begin(), old);
}

qint64 Rate::perSecond() const
{
    if (m_samples.size() < 2)
        return -1;
    const Sample &first = m_samples.front();
    const Sample &last = m_samples.back();
    const qint64 span = last.ms - first.ms;
    return span < kMinSpanMs ? -1 : (last.done - first.done) * 1000 / span;
}

qint64 Rate::secondsLeft(qint64 done, qint64 total) const
{
    const qint64 rate = perSecond();
    if (rate <= 0 || total <= 0)
        return -1;
    return (qMax<qint64>(total - done, 0) + rate - 1) / rate;
}

bool Files::sameDrive(const fs::path &from, const fs::path &folder) const
{
    struct stat a;
    struct stat b;
    return ::lstat(from.c_str(), &a) == 0 && ::stat(folder.c_str(), &b) == 0 && a.st_dev == b.st_dev;
}

qint64 Files::freeSpace(const fs::path &folder) const
{
    struct statvfs info;
    return ::statvfs(folder.c_str(), &info) == 0 ? qint64(info.f_bavail) * qint64(info.f_frsize) : -1;
}

std::error_code Files::rename(const fs::path &from, const fs::path &to)
{
    return ::rename(from.c_str(), to.c_str()) == 0 ? std::error_code() : lastError();
}

std::error_code Files::makeFolder(const fs::path &folder)
{
    return ::mkdir(folder.c_str(), 0700) == 0 ? std::error_code() : lastError();
}

std::error_code Files::makeLink(const fs::path &target, const fs::path &at)
{
    return ::symlink(target.c_str(), at.c_str()) == 0 ? std::error_code() : lastError();
}

std::error_code Files::copyFile(const fs::path &from, const fs::path &to, const std::function<bool(qint64)> &wrote)
{
    const int in = ::open(from.c_str(), O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (in < 0)
        return lastError();
    struct stat info;
    if (::fstat(in, &info) != 0) {
        const std::error_code ec = lastError();
        ::close(in);
        return ec;
    }
    const int out = ::open(to.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (out < 0) {
        const std::error_code ec = lastError();
        ::close(in);
        return ec;
    }
    std::error_code ec;
    std::vector<char> piece(kPiece);
    while (!ec) {
        const ssize_t got = ::read(in, piece.data(), piece.size());
        if (got == 0)
            break;
        if (got < 0) {
            if (errno != EINTR)
                ec = lastError();
            continue;
        }
        for (ssize_t done = 0; done < got;) {
            const ssize_t n = ::write(out, piece.data() + done, size_t(got - done));
            if (n < 0 && errno == EINTR)
                continue;
            if (n < 0) {
                ec = lastError();
                break;
            }
            done += n;
        }
        if (!ec && !wrote(got))
            ec = std::make_error_code(std::errc::operation_canceled);
    }
    if (!ec) {
        ::fchmod(out, info.st_mode & 07777);
        const timespec times[2] = {info.st_atim, info.st_mtim};
        ::futimens(out, times);
    }
    ::close(in);
    // A network or full drive may only say so now.
    if (::close(out) != 0 && !ec)
        ec = lastError();
    return ec;
}

std::error_code Files::removeLink(const fs::path &link)
{
    return ::unlink(link.c_str()) == 0 ? std::error_code() : lastError();
}

std::error_code Files::removeTree(const fs::path &folder)
{
    // A copied folder may be read-only, which would keep what it holds from being removed.
    if (!isLink(folder) && isFolder(folder)) {
        std::vector<Entry> entries;
        walk(folder, nullptr, &entries);
        for (const Entry &entry : entries) {
            if (S_ISDIR(entry.mode))
                ::chmod((folder / entry.relative).c_str(), (entry.mode & 07777) | S_IRWXU);
        }
        ::chmod(folder.c_str(), S_IRWXU);
    }
    std::error_code ec;
    fs::remove_all(folder, ec);
    return ec;
}

Size measure(const QString &folder, const std::atomic_bool *cancel)
{
    Size size;
    std::vector<Entry> entries;
    size.error = walk(toPath(folder), cancel, &entries);
    for (const Entry &entry : entries) {
        if (!S_ISDIR(entry.mode)) {
            size.bytes += entry.size;
            ++size.files;
        }
    }
    return size;
}

Check check(const Files &files, const QString &dataDir, const QString &targetParent)
{
    Check c;
    const auto refuse = [&c](Reason reason, const QString &text) {
        c.reason = reason;
        c.text = text;
        return c;
    };
    const fs::path data = toPath(dataDir);
    std::error_code ec;
    fs::path source = data;
    if (isLink(data)) {
        source = fs::canonical(data, ec);
        if (ec)
            return refuse(Reason::NoSource, tr("%1 leads nowhere.").arg(dataDir));
    }
    if (!isFolder(source))
        return refuse(Reason::NoSource, tr("%1 isn't a folder.").arg(dataDir));
    c.source = toString(source);

    const fs::path parent = toPath(targetParent);
    if (!isFolder(parent))
        return refuse(Reason::NoTarget, tr("%1 isn't a folder.").arg(targetParent));
    if (::access(parent.c_str(), W_OK | X_OK) != 0)
        return refuse(Reason::NotWritable, tr("Lattis can't write to %1.").arg(targetParent));
    const fs::path target = parent / kFolderName;
    c.target = toString(target);
    if (within(parent, source))
        return refuse(Reason::Inside, tr("The target can't be inside the data folder."));
    if (present(target)) {
        std::error_code same;
        if (fs::equivalent(target, source, same))
            return refuse(Reason::Taken, tr("Your library is stored in %1 already.").arg(c.target));
        // Never used or replaced: which of the two libraries wins is for the user to say, by moving one away.
        if (isFolder(target) && present(target / "library" / "library.toml"))
            return refuse(Reason::HoldsLibrary,
                          tr("%1 already holds a library. Choose another folder, or move or remove that one first.")
                              .arg(c.target));
        return refuse(Reason::Taken, tr("%1 already exists.").arg(c.target));
    }

    const Size size = measure(c.source);
    if (!size.error.isEmpty())
        return refuse(Reason::CopyFailed, size.error);
    c.bytes = size.bytes;
    c.files = size.files;
    c.sameDrive = files.sameDrive(source, parent);
    c.free = files.freeSpace(parent);
    if (!c.sameDrive) {
        c.needed = c.bytes + c.bytes / 10;
        if (c.free >= 0 && c.free < c.needed)
            return refuse(Reason::NoRoom, tr("There isn't enough room: %1 bytes are needed, %2 free.")
                                              .arg(c.needed)
                                              .arg(c.free));
    }
    return c;
}

Result move(Files &files, const QString &dataDir, const QString &targetParent, const std::atomic_bool &cancel,
            const Report &report, const Uninstall::Trash &trash)
{
    Check c = check(files, dataDir, targetParent);
    if (!c.ok())
        return failed(c.reason, c.text);

    const fs::path data = toPath(dataDir);
    const fs::path source = toPath(c.source);
    const fs::path target = toPath(c.target);
    const fs::path parent = target.parent_path();
    // A move again: the data dir is a link to the folder that holds the data.
    const bool wasLink = isLink(data);

    Result result;
    result.target = c.target;

    // Puts the link where the data dir was, undoing `undo` (what made the data dir vacant or the data
    // elsewhere) when it can't be made.
    const auto link = [&](const std::function<void()> &undo, fs::path *aside) -> Result {
        report({Stage::Switching, 0, 0, {}});
        *aside = asideName(data);
        if (const std::error_code ec = files.rename(data, *aside)) {
            undo();
            return failed(Reason::SwitchFailed,
                          tr("Couldn't replace %1: %2.").arg(dataDir, QString::fromStdString(ec.message())));
        }
        if (const std::error_code ec = files.makeLink(target, data)) {
            files.rename(*aside, data);
            undo();
            return failed(Reason::SwitchFailed,
                          tr("Couldn't link %1 to %2: %3.").arg(dataDir, c.target, QString::fromStdString(ec.message())));
        }
        return {};
    };

    if (c.sameDrive) {
        const std::error_code ec = files.rename(source, target);
        if (!ec) {
            // A renamed data dir leaves nothing at its path, so there is nothing to put aside; a link is
            // replaced.
            fs::path aside;
            const auto back = [&] { files.rename(target, source); };
            if (wasLink) {
                if (Result r = link(back, &aside); !r.ok())
                    return r;
                files.removeLink(aside);
            } else {
                if (const std::error_code linked = files.makeLink(target, data)) {
                    back();
                    return failed(Reason::SwitchFailed, tr("Couldn't link %1 to %2: %3.")
                                                            .arg(dataDir, c.target, QString::fromStdString(linked.message())));
                }
            }
            return result;
        }
        if (ec.value() != EXDEV)
            return failed(Reason::SwitchFailed,
                          tr("Couldn't move the folder: %1.").arg(QString::fromStdString(ec.message())));
        // Another subvolume or a bind mount, which look like the same drive: it needs room after all.
        const qint64 needed = c.bytes + c.bytes / 10;
        const qint64 free = files.freeSpace(parent);
        if (free >= 0 && free < needed)
            return failed(Reason::NoRoom, tr("There isn't enough room: %1 bytes are needed, %2 free.")
                                              .arg(needed)
                                              .arg(free));
    }

    result.copied = true;
    const fs::path copy = parent / (std::string(kFolderName) + ".copying");
    // Left by a move that was killed; the name is ours.
    if (present(copy))
        files.removeTree(copy);
    const auto discard = [&] { files.removeTree(copy); };

    std::vector<Entry> entries;
    if (const QString why = walk(source, &cancel, &entries); !why.isEmpty())
        return failed(Reason::CopyFailed, why);
    if (cancel.load())
        return cancelled();
    if (Result r = copyTree(files, source, copy, entries, c.bytes, cancel, report); !r.ok()) {
        discard();
        return r;
    }
    if (Result r = verify(source, copy, entries, cancel, report); !r.ok()) {
        discard();
        return r;
    }
    if (cancel.load()) {
        discard();
        return cancelled();
    }
    if (const std::error_code ec = files.rename(copy, target)) {
        discard();
        return failed(Reason::CopyFailed,
                      tr("Couldn't put the copy in place: %1.").arg(QString::fromStdString(ec.message())));
    }

    // From here the move can't be cancelled.
    fs::path aside;
    if (Result r = link([&] { files.removeTree(target); }, &aside); !r.ok())
        return r;

    // What is left of the old place: the folder itself, or (for a move again) the link aside and the folder
    // it led to.
    fs::path old = aside;
    if (wasLink) {
        files.removeLink(aside);
        old = source;
    }
    report({Stage::Switching, 0, 0, {}});
    QString error;
    if (!trash(toString(old), &error))
        result.leftAt = toString(old);
    return result;
}

Check checkBack(const Files &files, const QString &dataDir)
{
    Check c;
    const auto refuse = [&c](Reason reason, const QString &text) {
        c.reason = reason;
        c.text = text;
        return c;
    };
    const fs::path data = toPath(dataDir);
    c.target = dataDir;
    if (!isLink(data))
        return refuse(Reason::NoSource, tr("%1 isn't a link: the library is there already.").arg(dataDir));
    std::error_code ec;
    const fs::path source = fs::canonical(data, ec);
    if (ec || !isFolder(source))
        return refuse(Reason::NoSource, tr("%1 leads nowhere.").arg(dataDir));
    c.source = toString(source);

    const fs::path parent = data.parent_path();
    if (!isFolder(parent) || ::access(parent.c_str(), W_OK | X_OK) != 0)
        return refuse(Reason::NotWritable, tr("Lattis can't write to %1.").arg(toString(parent)));

    const Size size = measure(c.source);
    if (!size.error.isEmpty())
        return refuse(Reason::CopyFailed, size.error);
    c.bytes = size.bytes;
    c.files = size.files;
    c.sameDrive = files.sameDrive(source, parent);
    c.free = files.freeSpace(parent);
    if (!c.sameDrive) {
        c.needed = c.bytes + c.bytes / 10;
        if (c.free >= 0 && c.free < c.needed)
            return refuse(Reason::NoRoom, tr("There isn't enough room: %1 bytes are needed, %2 free.")
                                              .arg(c.needed)
                                              .arg(c.free));
    }
    return c;
}

Result moveBack(Files &files, const QString &dataDir, const std::atomic_bool &cancel, const Report &report,
                const Uninstall::Trash &trash)
{
    Check c = checkBack(files, dataDir);
    if (!c.ok())
        return failed(c.reason, c.text);

    const fs::path data = toPath(dataDir);
    const fs::path source = toPath(c.source);
    Result result;
    result.target = dataDir;

    // The link goes aside and the folder takes its place; the link comes back if that can't be done.
    const auto swap = [&](const fs::path &folder, const std::function<void()> &undo) -> Result {
        report({Stage::Switching, 0, 0, {}});
        const fs::path aside = asideName(data);
        if (const std::error_code ec = files.rename(data, aside)) {
            undo();
            return failed(Reason::SwitchFailed,
                          tr("Couldn't replace %1: %2.").arg(dataDir, QString::fromStdString(ec.message())));
        }
        if (const std::error_code ec = files.rename(folder, data)) {
            files.rename(aside, data);
            undo();
            return failed(Reason::SwitchFailed,
                          tr("Couldn't put the folder back at %1: %2.").arg(dataDir, QString::fromStdString(ec.message())));
        }
        files.removeLink(aside);
        return {};
    };

    if (c.sameDrive) {
        // Beside the link first, so that the link is replaced in one rename.
        const fs::path moved = asideName(data.parent_path() / (data.filename().string() + ".back"));
        const std::error_code ec = files.rename(source, moved);
        if (!ec) {
            if (Result r = swap(moved, [&] { files.rename(moved, source); }); !r.ok())
                return r;
            return result;
        }
        if (ec.value() != EXDEV)
            return failed(Reason::SwitchFailed,
                          tr("Couldn't move the folder: %1.").arg(QString::fromStdString(ec.message())));
        const qint64 needed = c.bytes + c.bytes / 10;
        const qint64 free = files.freeSpace(data.parent_path());
        if (free >= 0 && free < needed)
            return failed(Reason::NoRoom, tr("There isn't enough room: %1 bytes are needed, %2 free.")
                                              .arg(needed)
                                              .arg(free));
    }

    result.copied = true;
    const fs::path copy = data.parent_path() / (data.filename().string() + ".copying");
    if (present(copy))
        files.removeTree(copy);
    const auto discard = [&] { files.removeTree(copy); };

    std::vector<Entry> entries;
    if (const QString why = walk(source, &cancel, &entries); !why.isEmpty())
        return failed(Reason::CopyFailed, why);
    if (cancel.load())
        return cancelled();
    if (Result r = copyTree(files, source, copy, entries, c.bytes, cancel, report); !r.ok()) {
        discard();
        return r;
    }
    if (Result r = verify(source, copy, entries, cancel, report); !r.ok()) {
        discard();
        return r;
    }
    if (cancel.load()) {
        discard();
        return cancelled();
    }

    // From here the move can't be cancelled.
    if (Result r = swap(copy, discard); !r.ok())
        return r;
    report({Stage::Switching, 0, 0, {}});
    QString error;
    if (!trash(c.source, &error))
        result.leftAt = c.source;
    return result;
}
}
