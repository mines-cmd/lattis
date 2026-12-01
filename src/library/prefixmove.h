#pragma once

#include "uninstall.h"

#include <QString>
#include <QStringList>

#include <atomic>
#include <filesystem>
#include <functional>
#include <system_error>

// See docs/code/library.md.
namespace PrefixMove {

// Why a folder wasn't moved: the whole sentence, a few words for a list, and, where one file stopped it,
// what couldn't be done with which.
struct Failure
{
    Failure() = default;
    // Implicit, so a refusal that is only a sentence can be returned as it is.
    Failure(const QString &text, const QString &reason = {}, const QString &action = {}, const QString &file = {})
        : text(text), reason(reason), action(action), file(file)
    {
    }
    bool isEmpty() const { return text.isEmpty(); }

    QString text;
    QString reason;
    QString action;
    QString file;
};

// The drive operations a move depends on, so a test can make them fail. Measuring and comparing read the
// file system directly.
class Files
{
public:
    virtual ~Files() = default;

    // Whether `from` could be renamed to a place in `folder`, which exists. A guess: rename() has the last word.
    virtual bool sameDrive(const std::filesystem::path &from, const std::filesystem::path &folder) const;
    // Bytes free in `folder`; -1 when unknown.
    virtual qint64 freeSpace(const std::filesystem::path &folder) const;
    virtual std::error_code rename(const std::filesystem::path &from, const std::filesystem::path &to);
    virtual std::error_code makeFolder(const std::filesystem::path &folder);
    virtual std::error_code makeLink(const std::filesystem::path &target, const std::filesystem::path &at);
    // A new file with the same content, mode and times. `wrote` gets the size of each piece; false stops the copy.
    virtual std::error_code copyFile(const std::filesystem::path &from, const std::filesystem::path &to,
                                     const std::function<bool(qint64)> &wrote);
    // The folder and all in it; links are removed, never followed.
    virtual std::error_code removeTree(const std::filesystem::path &folder);
};

enum class Stage { Copying, Checking, Removing };

struct Progress
{
    Stage stage = Stage::Copying;
    // Bytes while copying, files while checking.
    qint64 done = 0;
    qint64 total = 0;
    QString file; // the one being copied, relative to the folder
    // Bytes in both stages.
    qint64 bytes = 0;
    qint64 totalBytes = 0;
};
using Report = std::function<void(const Progress &)>;

struct Size
{
    qint64 bytes = 0;
    qint64 files = 0;
    QString error; // why a part couldn't be read
};
Size measure(const QString &folder, const std::atomic_bool *cancel = nullptr);

// The nearest part of the path that exists.
QString existingPart(const QString &path);

// One prefix folder going to another place, by rename() or by copy(), place() and then removeSource().
class Move
{
public:
    // With keepSource the folder is only copied, and stays.
    Move(Files &files, const QString &from, const QString &to, bool keepSource = false);

    // Why it can't start: no folder to move, or a target that isn't free. Empty when it can.
    QString refusal() const { return check().text; }
    // The last rename(), copy() or place() that failed.
    const Failure &failure() const { return m_failure; }

    enum class Renamed { Yes, OtherDrive, Failed };
    Renamed rename(QString *error);

    struct Outcome
    {
        bool cancelled = false;
        QString error;
        bool ok() const { return !cancelled && error.isEmpty(); }
    };
    // Into a temporary folder beside the target, then compared with the source. On a failure or a
    // cancel the copy is removed.
    Outcome copy(const std::atomic_bool &cancel, const Report &report);
    // The copy takes the target's name.
    QString place();
    // Removes the copy that wasn't placed, and the parent folders made for it.
    void discard();
    // Undoes rename() or place(), as when the setting couldn't be written.
    QString takeBack();
    // What is left at the old place once the setting points at the new one: after a copy the folder goes
    // to the trash, after a rename only a link that led to it. Never deletes for good. The folder that is
    // still there when the trash refused it, else empty.
    QString removeSource(const Uninstall::Trash &trash);

private:
    Failure check() const;
    bool targetFree() const;
    Failure makeParents();
    void removeParents();

    Files &m_files;
    Failure m_failure;
    std::filesystem::path m_source;
    std::filesystem::path m_target;
    // The path asked for, when it is a link to the folder that moves.
    std::filesystem::path m_sourceLink;
    std::filesystem::path m_copy;
    QList<std::filesystem::path> m_madeParents;
    bool m_keepSource;
    bool m_targetWasThere = false;
    bool m_renamed = false;
    bool m_placed = false;
};
}
