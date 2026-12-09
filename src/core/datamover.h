#pragma once

#include "uninstall.h"

#include <QString>

#include <atomic>
#include <filesystem>
#include <functional>
#include <system_error>
#include <vector>

// See docs/code/core.md.
namespace DataMover {

// The drive operations a move depends on, so a test can make them fail.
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
    // Only the link itself, never what it leads to.
    virtual std::error_code removeLink(const std::filesystem::path &link);
    // The folder and all in it; links inside are removed, never followed.
    virtual std::error_code removeTree(const std::filesystem::path &folder);
};

// What kept a move from happening or finishing.
enum class Reason {
    None,
    NoSource,        // the data dir isn't a folder (or a link to one)
    NoTarget,        // the folder to move into isn't there
    NotWritable,     // it can't be written to
    Inside,          // it is inside the data dir
    Taken,           // <target>/lattis exists
    HoldsLibrary,    // ...and is a library: the caller may offer to use it
    NoRoom,
    CopyFailed,      // the copy was stopped by a file or the drive
    VerifyFailed,    // the copy doesn't match; it was removed
    SwitchFailed,    // the data dir couldn't be replaced by the link; it is as it was
    Cancelled,
};

// Where the data goes, and whether it fits: what step 1 of a move finds out, also for the dialog.
struct Check
{
    Reason reason = Reason::None;
    QString text; // why not, as a sentence
    QString source; // the folder holding the data now (a link resolved)
    QString target; // <targetParent>/lattis
    qint64 bytes = 0; // what the data dir holds
    qint64 files = 0;
    qint64 needed = 0; // what the target drive needs: bytes and 10% more; 0 when a rename does it
    qint64 free = -1; // free there; -1 when unknown
    bool sameDrive = false; // a rename moves it
    bool ok() const { return reason == Reason::None; }
    // How much more room the drive needs: needed - free for NoRoom, else 0.
    qint64 shortBy() const { return reason == Reason::NoRoom && free >= 0 ? qMax<qint64>(needed - free, 0) : 0; }
};

enum class Stage { Copying, Verifying, Switching };

struct Progress
{
    Stage stage = Stage::Copying;
    // Bytes while copying; files while verifying.
    qint64 done = 0;
    qint64 total = 0;
    QString file; // the one being copied, relative to the data dir
};
using Report = std::function<void(const Progress &)>;

// How fast bytes are going, over the last few seconds, for the "time left" of a copy. Samples are (ms, bytes
// done so far); the rate is unknown until they span `kMinSpanMs`.
class Rate
{
public:
    static constexpr qint64 kWindowMs = 5000;
    static constexpr qint64 kMinSpanMs = 1000;

    void add(qint64 ms, qint64 done);
    void clear() { m_samples.clear(); }
    // Bytes per second, or -1 while unknown.
    qint64 perSecond() const;
    // Seconds until `total` bytes are done, or -1 while the rate is unknown or nothing moves.
    qint64 secondsLeft(qint64 done, qint64 total) const;

private:
    struct Sample
    {
        qint64 ms;
        qint64 done;
    };
    std::vector<Sample> m_samples;
};

struct Size
{
    qint64 bytes = 0;
    qint64 files = 0;
    QString error; // why a part couldn't be read
};
// What a folder holds; links aren't followed. Stops early (and returns what it has) once `cancel` is set.
Size measure(const QString &folder, const std::atomic_bool *cancel = nullptr);

// The folder's own name inside the target.
inline constexpr const char *kFolderName = "lattis";

// What move() would meet, without changing anything. `dataDir` is the path the app uses: a folder, or a link
// to one (a library that was moved before). `targetParent` is the folder to move into.
Check check(const Files &files, const QString &dataDir, const QString &targetParent);

struct Result
{
    Reason reason = Reason::None;
    QString error; // a sentence for the user
    QString target; // the folder the data is in now, once done
    // The old data, when it couldn't go to the trash: the folder that is still there.
    QString leftAt;
    bool copied = false; // a copy was made (else it was a rename)
    bool ok() const { return reason == Reason::None; }
    bool cancelled() const { return reason == Reason::Cancelled; }
};

// Moves what `dataDir` holds to <targetParent>/lattis and leaves `dataDir` a link to it:
//  - the same drive: the folder is renamed;
//  - another: copied beside the target, compared with the source, renamed into place, and then the old folder
//    is renamed to `<dataDir>.moving-<date>`, the link made, and the old folder given to `trash`.
// Blocks; run it on a worker thread. `report` is called from that thread. Until the old folder is renamed,
// a failure or a cancel leaves the data dir as it was and removes the copy. Quiescing (flushing every
// pending write, keeping the app from writing) is the caller's.
Result move(Files &files, const QString &dataDir, const QString &targetParent, const std::atomic_bool &cancel,
            const Report &report, const Uninstall::Trash &trash);

// What moveBack() would meet: `dataDir` must be a link to a folder. `source` is that folder, `target` the data
// dir, which becomes a real folder.
Check checkBack(const Files &files, const QString &dataDir);

// Moves the data back: `dataDir` (a link) becomes a real folder holding what the link led to.
//  - the same drive: the folder is renamed into the link's place;
//  - another: copied beside the link, compared with the source and renamed over the link, and then the old
//    folder (the one the link led to) is given to `trash`.
// As move(): blocks, `report` is called from the worker thread, a failure or a cancel before the switch leaves the
// link as it was.
Result moveBack(Files &files, const QString &dataDir, const std::atomic_bool &cancel, const Report &report,
                const Uninstall::Trash &trash);
}
