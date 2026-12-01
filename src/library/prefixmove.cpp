#include "prefixmove.h"

#include <QCoreApplication>
#include <QFile>

#include <cerrno>
#include <cstring>
#include <optional>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace PrefixMove {
namespace {
constexpr size_t kPiece = 1 << 20;

QString tr(const char *text)
{
    return QCoreApplication::translate("PrefixMove", text);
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

fs::path existing(fs::path path)
{
    while (!present(path) && path.has_relative_path())
        path = path.parent_path();
    return path;
}

bool isFolder(const fs::path &path)
{
    std::error_code ec;
    return fs::is_directory(path, ec);
}

bool emptyFolder(const fs::path &path)
{
    std::error_code ec;
    return fs::is_empty(path, ec) && !ec;
}

fs::path resolved(const fs::path &path)
{
    std::error_code ec;
    if (!fs::is_symlink(path, ec) || !isFolder(path))
        return path;
    const fs::path real = fs::canonical(path, ec);
    return ec ? path : real;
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

QString shortReason(const std::error_code &ec)
{
    switch (ec.value()) {
    case EACCES:
    case EPERM:
        return tr("Permission denied");
    case ENOSPC:
    case EDQUOT:
        return tr("Not enough room");
    case EBUSY:
    case ETXTBSY:
        return tr("In use");
    case EROFS:
        return tr("Read-only drive");
    case ENOENT:
        return tr("File gone");
    case ENODEV:
    case ENXIO:
    case EIO:
    case ESTALE:
    case ENOTCONN:
    case ENOMEDIUM:
        return tr("Drive went away");
    default:
        return QString::fromStdString(ec.message());
    }
}

Failure noRoom()
{
    return {tr("No space left on that drive."), tr("Not enough room")};
}

Failure driveGone()
{
    return {tr("The drive went away."), tr("Drive went away")};
}

Failure targetTaken(const fs::path &target)
{
    return {tr("%1 isn't empty.").arg(toString(target)), tr("Target not empty")};
}

Failure problem(const std::error_code &ec, const fs::path &relative, bool reading)
{
    switch (ec.value()) {
    case ENOSPC:
    case EDQUOT:
        return noRoom();
    case ENODEV:
    case ENXIO:
    case EIO:
    case ESTALE:
    case ENOTCONN:
    case ENOMEDIUM:
        return driveGone();
    default:
        break;
    }
    const QString what = relative.empty() ? tr("the folder") : toString(relative);
    const QString text = reading && (ec.value() == EACCES || ec.value() == EPERM)
        ? tr("Couldn't read %1: permission denied.").arg(what)
        : (reading ? tr("Couldn't read %1: %2.") : tr("Couldn't copy %1: %2."))
              .arg(what, QString::fromStdString(ec.message()));
    if (relative.empty())
        return {text, shortReason(ec)};
    return {text, shortReason(ec), reading ? tr("Couldn't read") : tr("Couldn't copy"), what};
}

// Every folder, file and link below `root`, a folder before what it holds. Links aren't followed, and
// sockets and the like aren't listed.
Failure walk(const fs::path &root, const std::atomic_bool *cancel, std::vector<Entry> *out)
{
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
                return problem(lastError(), entry.relative, true);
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
                    return problem(ec, entry.relative, true);
            }
            if (S_ISDIR(info.st_mode))
                folders.push_back(entry.relative);
            out->push_back(std::move(entry));
        }
        if (ec)
            return problem(ec, folder, true);
    }
    return {};
}

void setModeAndTimes(const fs::path &folder, mode_t mode, const timespec &accessed, const timespec &changed)
{
    // Best effort: a drive that keeps neither still holds the files.
    ::chmod(folder.c_str(), mode & 07777);
    const timespec times[2] = {accessed, changed};
    ::utimensat(AT_FDCWD, folder.c_str(), times, 0);
}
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
    return ::mkdir(folder.c_str(), 0777) == 0 ? std::error_code() : lastError();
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

std::error_code Files::removeTree(const fs::path &folder)
{
    // A copied folder may be read-only, which would keep what it holds from being removed.
    std::vector<Entry> entries;
    walk(folder, nullptr, &entries);
    for (const Entry &entry : entries) {
        if (S_ISDIR(entry.mode))
            ::chmod((folder / entry.relative).c_str(), (entry.mode & 07777) | S_IRWXU);
    }
    if (present(folder) && isFolder(folder))
        ::chmod(folder.c_str(), S_IRWXU);
    std::error_code ec;
    fs::remove_all(folder, ec);
    return ec;
}

Size measure(const QString &folder, const std::atomic_bool *cancel)
{
    Size size;
    std::vector<Entry> entries;
    size.error = walk(toPath(folder), cancel, &entries).text;
    for (const Entry &entry : entries) {
        if (!S_ISDIR(entry.mode)) {
            size.bytes += entry.size;
            ++size.files;
        }
    }
    return size;
}

QString existingPart(const QString &path)
{
    return toString(existing(toPath(path)));
}

Move::Move(Files &files, const QString &from, const QString &to, bool keepSource)
    : m_files(files)
    , m_source(resolved(toPath(from)))
    , m_target(resolved(toPath(to)))
    , m_keepSource(keepSource)
{
    if (m_source != toPath(from))
        m_sourceLink = toPath(from);
    m_targetWasThere = present(m_target);
}

Failure Move::check() const
{
    if (!isFolder(m_source))
        return {tr("%1 isn't there.").arg(toString(m_source)), tr("Folder gone")};
    if (within(m_target, m_source) || within(m_source, m_target))
        return {tr("A prefix can't be moved into itself."), tr("Can't move into itself")};
    if (!targetFree())
        return targetTaken(m_target);
    return {};
}

bool Move::targetFree() const
{
    std::error_code ec;
    return !present(m_target) || (!fs::is_symlink(m_target, ec) && isFolder(m_target) && emptyFolder(m_target));
}

Failure Move::makeParents()
{
    QList<fs::path> missing;
    for (fs::path path = m_target.parent_path(); !present(path) && path.has_relative_path(); path = path.parent_path())
        missing.prepend(path);
    for (const fs::path &path : std::as_const(missing)) {
        if (const std::error_code ec = m_files.makeFolder(path)) {
            removeParents();
            return {tr("Couldn't create %1: %2.").arg(toString(path), QString::fromStdString(ec.message())),
                    shortReason(ec), tr("Couldn't create"), toString(path)};
        }
        m_madeParents.append(path);
    }
    return {};
}

void Move::removeParents()
{
    // Only while empty.
    for (auto it = m_madeParents.crbegin(); it != m_madeParents.crend(); ++it)
        ::rmdir(it->c_str());
    m_madeParents.clear();
}

Move::Renamed Move::rename(QString *error)
{
    if (m_keepSource)
        return Renamed::OtherDrive;
    const auto failed = [this, error](const Failure &why) {
        m_failure = why;
        *error = why.text;
        return Renamed::Failed;
    };
    error->clear();
    if (const Failure why = check(); !why.isEmpty())
        return failed(why);
    if (!m_files.sameDrive(m_source, existing(m_target.parent_path())))
        return Renamed::OtherDrive;
    if (const Failure why = makeParents(); !why.isEmpty())
        return failed(why);
    const std::error_code ec = m_files.rename(m_source, m_target);
    if (ec) {
        removeParents();
        // Another subvolume or a bind mount, which look like the same drive.
        if (ec.value() == EXDEV)
            return Renamed::OtherDrive;
        return failed({tr("Couldn't move the folder: %1.").arg(QString::fromStdString(ec.message())),
                       shortReason(ec)});
    }
    m_renamed = true;
    return Renamed::Yes;
}

Move::Outcome Move::copy(const std::atomic_bool &cancel, const Report &report)
{
    if (const Failure why = check(); !why.isEmpty()) {
        m_failure = why;
        return {false, why.text};
    }

    Progress progress;
    const auto failed = [&](const Failure &why) {
        if (!m_copy.empty()) {
            progress.stage = Stage::Removing;
            progress.file.clear();
            report(progress);
        }
        discard();
        // A cancel stops a copy with an error of its own.
        if (cancel.load())
            return Outcome{true, {}};
        m_failure = why;
        return Outcome{false, why.text};
    };
    // A drive pulled out answers with whatever its file system makes of it.
    const auto why = [&](const std::error_code &ec, const fs::path &relative) {
        if (!present(m_source) || !present(m_copy))
            return driveGone();
        const fs::path from = m_source / relative;
        const bool reading = present(from) && !fs::is_symlink(fs::symlink_status(from))
            && ::access(from.c_str(), R_OK) != 0;
        return problem(ec, relative, reading);
    };

    std::vector<Entry> entries;
    if (const Failure error = walk(m_source, &cancel, &entries); !error.isEmpty())
        return failed(error);
    if (cancel.load())
        return failed({});
    for (const Entry &entry : entries)
        progress.total += entry.size;
    progress.totalBytes = progress.total;

    const qint64 room = m_files.freeSpace(existing(m_target.parent_path()));
    if (room >= 0 && room < progress.total)
        return failed(noRoom());
    if (const Failure error = makeParents(); !error.isEmpty())
        return failed(error);

    struct stat root;
    if (::stat(m_source.c_str(), &root) != 0)
        return failed(problem(lastError(), {}, true));
    for (int n = 1; m_copy.empty(); ++n) {
        fs::path temporary = m_target;
        temporary += n == 1 ? std::string(".lattis-copy") : ".lattis-copy-" + std::to_string(n);
        const std::error_code ec = m_files.makeFolder(temporary);
        if (!ec)
            m_copy = temporary;
        else if (ec.value() != EEXIST || n >= 100)
            return failed(problem(ec, {}, false));
    }

    report(progress);
    for (const Entry &entry : entries) {
        if (cancel.load())
            return failed({});
        const fs::path to = m_copy / entry.relative;
        std::error_code ec;
        if (S_ISDIR(entry.mode)) {
            ec = m_files.makeFolder(to);
        } else if (S_ISLNK(entry.mode)) {
            ec = m_files.makeLink(entry.link, to);
        } else {
            progress.file = toString(entry.relative);
            ec = m_files.copyFile(m_source / entry.relative, to, [&](qint64 bytes) {
                progress.done += bytes;
                progress.bytes = progress.done;
                report(progress);
                return !cancel.load();
            });
        }
        if (ec)
            return failed(why(ec, entry.relative));
    }
    // Last, deepest first: writing into a folder changes its time, and a read-only one takes nothing.
    for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
        if (S_ISDIR(it->mode))
            setModeAndTimes(m_copy / it->relative, it->mode, it->accessed, it->changed);
    }
    setModeAndTimes(m_copy, root.st_mode, root.st_atim, root.st_mtim);

    std::vector<Entry> originals;
    if (const Failure error = walk(m_source, &cancel, &originals); !error.isEmpty())
        return failed(error);
    progress = {Stage::Checking, 0, 0, {}};
    for (const Entry &entry : originals) {
        progress.total += S_ISDIR(entry.mode) ? 0 : 1;
        progress.totalBytes += entry.size;
    }
    qint64 missing = 0;
    qint64 different = 0;
    for (const Entry &entry : originals) {
        if (cancel.load())
            return failed({});
        const fs::path copied = m_copy / entry.relative;
        struct stat info;
        if (::lstat(copied.c_str(), &info) != 0 || (info.st_mode & S_IFMT) != (entry.mode & S_IFMT)) {
            ++missing;
        } else if (S_ISREG(entry.mode)) {
            different += info.st_size != entry.size;
        } else if (S_ISLNK(entry.mode)) {
            std::error_code ec;
            missing += fs::read_symlink(copied, ec) != entry.link;
        }
        if (!S_ISDIR(entry.mode)) {
            ++progress.done;
            progress.bytes += entry.size;
            report(progress);
        }
    }
    const auto mismatch = [&](const QString &text) { return failed({text, tr("Copy doesn't match")}); };
    if (missing > 0) {
        return mismatch(missing == 1 ? tr("The copy doesn't match the original: 1 file is missing.")
                                     : tr("The copy doesn't match the original: %1 files are missing.").arg(missing));
    }
    if (different > 0) {
        return mismatch(different == 1
                            ? tr("The copy doesn't match the original: 1 file differs in size.")
                            : tr("The copy doesn't match the original: %1 files differ in size.").arg(different));
    }
    if (cancel.load())
        return failed({});
    return {};
}

QString Move::place()
{
    // rename() would replace an empty folder only, but say why rather than "directory not empty".
    Failure why = targetFree() ? Failure() : targetTaken(m_target);
    if (why.isEmpty()) {
        if (const std::error_code ec = m_files.rename(m_copy, m_target)) {
            why = {tr("Couldn't put the copy in place: %1.").arg(QString::fromStdString(ec.message())),
                   shortReason(ec)};
        }
    }
    if (!why.isEmpty()) {
        discard();
        m_failure = why;
        return why.text;
    }
    m_copy.clear();
    m_placed = true;
    return {};
}

void Move::discard()
{
    if (!m_copy.empty())
        m_files.removeTree(m_copy);
    m_copy.clear();
    removeParents();
}

QString Move::takeBack()
{
    if (m_renamed) {
        if (const std::error_code ec = m_files.rename(m_target, m_source))
            return tr("The folder couldn't be moved back and is now in %1.").arg(toString(m_target));
    } else if (m_placed) {
        // The source is untouched: this removes the copy alone.
        m_files.removeTree(m_target);
    } else {
        return {};
    }
    m_renamed = false;
    m_placed = false;
    if (m_targetWasThere) {
        m_files.makeFolder(m_target);
        m_madeParents.clear();
    } else {
        removeParents();
    }
    return {};
}

QString Move::removeSource(const Uninstall::Trash &trash)
{
    if (m_keepSource || (!m_renamed && !m_placed))
        return {};
    if (m_placed) {
        const Uninstall::Removal removal = Uninstall::remove(toString(m_source), false, trash);
        if (!removal.error.isEmpty() || removal.needsPermanent)
            return toString(m_source);
    }
    std::error_code ec;
    if (!m_sourceLink.empty() && fs::is_symlink(m_sourceLink, ec) && !fs::exists(m_sourceLink, ec))
        ::unlink(m_sourceLink.c_str());
    return {};
}
}
