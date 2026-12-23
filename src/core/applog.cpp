#include "applog.h"

#include "apppaths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QMutex>
#include <QRegularExpression>
#include <QSysInfo>

#include <algorithm>
#include <array>
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <cxxabi.h>
#include <exception>
#include <execinfo.h>
#include <typeinfo>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcLog, "lattis.log")

namespace AppLog {
namespace {
// The header's fields that are only known after it is written (the settings once they are read, the scale once a
// window shows) are overwritten in place, so each value has one width: that of "1.25", and of the two words.
const QByteArray kScaleUnknown = "none";
const QByteArray kLogsStandard = "standard";
const QByteArray kLogsDetailed = "detailed";
// "lattis-yyyyMMdd-HHmmss"
constexpr int kStampLength = 22;

struct State {
    QMutex mutex;
    QFile file;
    QString dir;
    QString path;
    QtMessageHandler previous = nullptr;
    bool installed = false;
    qint64 written = 0;
    qint64 maxBytes = kMaxBytes;
    qint64 scaleAt = 0;
    qint64 verboseAt = 0;
    // No more ordinary messages. The file stays open, for a crash.
    bool stopped = false;
};

State &state()
{
    // Never deleted: messages can still arrive while static objects are destroyed.
    static State *s = new State;
    return *s;
}

// The file's descriptor for the signal handler, which can't take the mutex or touch the QFile.
std::atomic<int> crashFd{-1};

// The last lines, written under the mutex and read by the signal handler without it, as the
// crashing thread may hold it: a line being written at that moment can come out garbled.
char ring[kRingLines][kRingLineBytes];
int ringLength[kRingLines];
std::atomic<quint64> ringTotal{0};
// Set by the size cap (not by finish()): only then are the ring's lines missing from the file.
std::atomic<bool> cut{false};

void remember(const QByteArray &line)
{
    const quint64 total = ringTotal.load(std::memory_order_relaxed);
    char *slot = ring[total % kRingLines];
    int length = int(std::min<qsizetype>(line.size(), kRingLineBytes));
    std::memcpy(slot, line.constData(), size_t(length));
    if (slot[length - 1] != '\n')
        slot[length - 1] = '\n';
    ringLength[total % kRingLines] = length;
    ringTotal.store(total + 1, std::memory_order_release);
}

void writeAll(int fd, const char *bytes, size_t size)
{
    while (size > 0) {
        const ssize_t written = write(fd, bytes, size);
        if (written <= 0)
            return;
        bytes += written;
        size -= size_t(written);
    }
}

void writeRing(int fd)
{
    static constexpr char kTitle[] = "last lines before the crash:\n";
    writeAll(fd, kTitle, sizeof kTitle - 1);
    const quint64 total = ringTotal.load(std::memory_order_acquire);
    const quint64 count = std::min<quint64>(total, kRingLines);
    for (quint64 i = total - count; i < total; ++i) {
        const int at = int(i % kRingLines);
        writeAll(fd, ring[at], size_t(std::clamp(ringLength[at], 0, kRingLineBytes)));
    }
}

constexpr std::array kCrashSignals{SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT};
std::array<struct sigaction, kCrashSignals.size()> previousActions;
bool catching = false;

const char *crashLine(int signal)
{
    switch (signal) {
    case SIGSEGV: return "crashed: SIGSEGV\n";
    case SIGBUS: return "crashed: SIGBUS\n";
    case SIGFPE: return "crashed: SIGFPE\n";
    case SIGILL: return "crashed: SIGILL\n";
    default: return "crashed: SIGABRT\n";
    }
}

// Only async-signal-safe calls here: the crash may have happened inside malloc or under a lock.
void crashed(int signal)
{
    const int fd = crashFd.load();
    if (fd >= 0) {
        const char *line = crashLine(signal);
        writeAll(fd, line, std::strlen(line));
        if (cut.load())
            writeRing(fd);
        void *frames[64];
        backtrace_symbols_fd(frames, backtrace(frames, std::size(frames)), fd);
    }
    // The default action again (or a sanitizer's own handler), so the core dump and the exit
    // status are what they would have been.
    for (size_t i = 0; i < kCrashSignals.size(); ++i) {
        if (kCrashSignals[i] == signal)
            sigaction(signal, &previousActions[i], nullptr);
    }
    raise(signal);
}

void catchCrashes()
{
    // A stack overflow leaves no stack to run the handler on. This covers the calling (main)
    // thread; a sanitizer that already set one up keeps it.
    static char handlerStack[64 * 1024];
    stack_t current{};
    if (sigaltstack(nullptr, &current) == 0 && (current.ss_flags & SS_DISABLE)) {
        stack_t stack{};
        stack.ss_sp = handlerStack;
        stack.ss_size = sizeof handlerStack;
        sigaltstack(&stack, nullptr);
    }
    // The first call loads libgcc, which a signal handler must not do.
    void *frame = nullptr;
    backtrace(&frame, 1);

    struct sigaction action{};
    action.sa_handler = crashed;
    action.sa_flags = SA_ONSTACK;
    sigemptyset(&action.sa_mask);
    for (size_t i = 0; i < kCrashSignals.size(); ++i)
        sigaction(kCrashSignals[i], &action, &previousActions[i]);
    catching = true;
}

void releaseCrashes()
{
    if (!catching)
        return;
    for (size_t i = 0; i < kCrashSignals.size(); ++i)
        sigaction(kCrashSignals[i], &previousActions[i], nullptr);
    catching = false;
}

void closeFile(State &s)
{
    crashFd = -1;
    s.file.close();
}

// Unbuffered, so a line is in the file even if the app hangs or dies right after it.
void writeBytes(State &s, const QByteArray &bytes)
{
    s.file.write(bytes);
    s.written += bytes.size();
}

QByteArray formatLine(QtMsgType type, const char *category, const QString &message)
{
    char level = 'D';
    switch (type) {
    case QtDebugMsg: level = 'D'; break;
    case QtInfoMsg: level = 'I'; break;
    case QtWarningMsg: level = 'W'; break;
    case QtCriticalMsg: level = 'C'; break;
    case QtFatalMsg: level = 'F'; break;
    }
    QString text = message;
    while (text.endsWith(QLatin1Char('\n')))
        text.chop(1);
    text.replace(QLatin1Char('\n'), QLatin1String("\n    "));

    QByteArray line = QTime::currentTime().toString(QStringLiteral("HH:mm:ss.zzz")).toLatin1();
    line += ' ';
    line += level;
    line += ' ';
    line += category ? category : "default";
    line += "  ";
    line += text.toUtf8();
    line += '\n';
    return line;
}

void handle(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    State &s = state();
    {
        const QMutexLocker lock(&s.mutex);
        // A qFatal is the start of a crash, which is written whatever came before.
        const bool fatal = type == QtFatalMsg;
        if (s.file.isOpen()) {
            const QByteArray line = formatLine(type, context.category, message);
            // Past the cut the ring holds what the file missed; a qFatal is written to it, so it isn't repeated there.
            if (!(fatal && s.stopped))
                remember(line);
            if (fatal || (!s.stopped && s.written + line.size() <= s.maxBytes)) {
                writeBytes(s, line);
            } else if (!s.stopped) {
                writeBytes(s, formatLine(QtWarningMsg, lcLog().categoryName(),
                                         QStringLiteral("log cut: the file reached its size limit; only a crash is "
                                                        "written after this")));
                s.stopped = true;
                cut = true;
            }
        }
    }
    s.previous(type, context, message);
}

std::terminate_handler previousTerminate = nullptr;

QString typeName(const std::type_info *type)
{
    if (!type)
        return QStringLiteral("unknown");
    int status = 0;
    char *demangled = abi::__cxa_demangle(type->name(), nullptr, nullptr, &status);
    const QString name = QString::fromLatin1(status == 0 && demangled ? demangled : type->name());
    std::free(demangled);
    return name;
}

[[noreturn]] void terminated()
{
    QString line = QStringLiteral("terminate: called without an exception");
    if (const std::exception_ptr exception = std::current_exception()) {
        const QString type = typeName(abi::__cxa_current_exception_type());
        QString what = QStringLiteral("unknown");
        try {
            std::rethrow_exception(exception);
        } catch (const std::exception &e) {
            what = QString::fromUtf8(e.what());
        } catch (...) {
        }
        line = QStringLiteral("terminate: uncaught %1: %2").arg(type, what);
    }
    // Written like a qFatal, so it reaches the file even past the size cap.
    qCFatal(lcLog, "%s", qUtf8Printable(line));
    std::abort();
}

QString orUnknown(const QString &value)
{
    return value.isEmpty() ? QStringLiteral("unknown") : value;
}

void writeHeader(State &s, const QDateTime &started)
{
    const QString appImage = qEnvironmentVariableIsEmpty("APPIMAGE") ? QString() : QStringLiteral(" (AppImage)");
    QString text = QStringLiteral("Lattis %1%2 · Qt %3 · %4 · kernel %5\n")
                       .arg(QCoreApplication::applicationVersion(), appImage, QString::fromLatin1(qVersion()),
                            QSysInfo::prettyProductName(), QSysInfo::kernelVersion().section(QLatin1Char('-'), 0, 0));
    text += QStringLiteral("session: %1 · desktop: %2 · platform theme: %3 · logs: ")
                .arg(orUnknown(qEnvironmentVariable("XDG_SESSION_TYPE")),
                     orUnknown(qEnvironmentVariable("XDG_CURRENT_DESKTOP")),
                     orUnknown(qEnvironmentVariable("QT_QPA_PLATFORMTHEME")));
    writeBytes(s, text.toUtf8());
    s.verboseAt = s.written;
    writeBytes(s, kLogsStandard);
    writeBytes(s, QByteArray(" · scale "));
    s.scaleAt = s.written;
    writeBytes(s, kScaleUnknown);
    text = QStringLiteral("\ndata dir: %1 (LATTIS_DATA: %2)\n")
                .arg(AppPaths::dataDir(),
                     qEnvironmentVariableIsEmpty("LATTIS_DATA") ? QStringLiteral("no") : QStringLiteral("yes"));
    text += QStringLiteral("started: %1\n").arg(started.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss ttt")));
    writeBytes(s, text.toUtf8());
}

bool openNew(QFile &file, const QString &path)
{
    file.setFileName(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly | QIODevice::Unbuffered);
}

// Newest first, by the start time in the name; of two from one second, the one with a pid came second.
QStringList logFiles(const QDir &folder)
{
    static const QRegularExpression ours(QStringLiteral("^lattis-\\d{8}-\\d{6}(-\\d+)?\\.log$"));
    QStringList files = folder.entryList(QDir::Files).filter(ours);
    std::sort(files.begin(), files.end(), [](const QString &a, const QString &b) {
        const int order = a.left(kStampLength).compare(b.left(kStampLength));
        return order != 0 ? order > 0 : a.size() > b.size();
    });
    return files;
}
}

void writeBacktrace(const char *title)
{
    void *frames[64];
    const int count = backtrace(frames, std::size(frames));
    const int fd = crashFd.load();
    if (!title || fd < 0)
        return;
    writeAll(fd, title, std::strlen(title));
    backtrace_symbols_fd(frames, count, fd);
}

QString dir()
{
    const State &s = state();
    return s.dir.isEmpty() ? AppPaths::stateDir() + QStringLiteral("/logs") : s.dir;
}

QString currentFile()
{
    return state().path;
}

void install(const Options &options)
{
    close();
    State &s = state();
    s.dir = options.dir;
    s.maxBytes = options.maxBytes;
    s.written = 0;
    s.stopped = false;
    cut = false;
    ringTotal = 0;
    const QDateTime started = options.started.isValid() ? options.started : QDateTime::currentDateTime();

    const QString folder = dir();
    QDir().mkpath(folder);
    const QString stem = folder + QStringLiteral("/lattis-") + started.toString(QStringLiteral("yyyyMMdd-HHmmss"));
    bool opened = openNew(s.file, stem + QStringLiteral(".log"));
    // Another copy, on another data dir, started in the same second.
    if (!opened && QFile::exists(s.file.fileName()))
        opened = openNew(s.file, stem + QStringLiteral("-%1.log").arg(QCoreApplication::applicationPid()));
    if (!opened) {
        qCWarning(lcLog).noquote() << "can't write a log file in" << folder << "-" << s.file.errorString()
                                   << "- messages only go to stderr";
        return;
    }
    s.path = s.file.fileName();
    writeHeader(s, started);
    crashFd = s.file.handle();
    catchCrashes();
    previousTerminate = std::set_terminate(terminated);
    s.previous = qInstallMessageHandler(handle);
    s.installed = true;
}

bool verboseActive(const QDateTime &since, const QDateTime &now)
{
    if (!since.isValid())
        return false;
    const qint64 age = since.secsTo(now);
    return age >= 0 && age < qint64(kVerboseHours) * 3600;
}

void setVerbose(bool on)
{
    // Rules replace the ones this function set before; QT_LOGGING_RULES is applied after them, so it wins.
    QLoggingCategory::setFilterRules(on ? QStringLiteral("lattis.*.debug=true\nqt.qml.binding.removal.info=true\n")
                                        : QString());
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    if (!s.file.isOpen())
        return;
    const QByteArray value = on ? kLogsDetailed : kLogsStandard;
    [[maybe_unused]] const auto written = pwrite(s.file.handle(), value.constData(), value.size(), s.verboseAt);
}

void setScale(qreal scale)
{
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    if (!s.file.isOpen())
        return;
    const QByteArray value = QByteArray::number(scale, 'f', 2).leftJustified(kScaleUnknown.size(), ' ', true);
    // pwrite leaves the file position at the end, where the next line goes.
    [[maybe_unused]] const auto written = pwrite(s.file.handle(), value.constData(), value.size(), s.scaleAt);
}

void finish(int exitCode)
{
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    if (!s.file.isOpen() || s.stopped)
        return;
    writeBytes(s, "exited with " + QByteArray::number(exitCode) + '\n');
    s.stopped = true;
}

void discard()
{
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    if (!s.file.isOpen())
        return;
    closeFile(s);
    s.file.remove();
    s.path.clear();
}

void close()
{
    State &s = state();
    if (s.installed) {
        qInstallMessageHandler(s.previous);
        std::set_terminate(previousTerminate);
    }
    s.installed = false;
    releaseCrashes();
    const QMutexLocker lock(&s.mutex);
    closeFile(s);
    s.path.clear();
    s.dir.clear();
}

QString lastRunCrashed(const QString &folder)
{
    const QDir logs(folder.isEmpty() ? dir() : folder);
    const QStringList files = logFiles(logs);
    if (files.isEmpty())
        return {};
    QFile file(logs.filePath(files.constFirst()));
    if (!file.open(QIODevice::ReadOnly))
        return {};
    const QByteArray text = file.readAll();
    const QByteArray trimmed = text.trimmed();
    const bool clean = trimmed.mid(trimmed.lastIndexOf('\n') + 1) == "exited with 0";
    const bool crashLine = text.startsWith("crashed: ") || text.contains("\ncrashed: ");
    return clean && !crashLine ? QString() : files.constFirst();
}

void prune()
{
    const QDir folder(dir());
    const QStringList files = logFiles(folder);
    for (int i = kKeep; i < files.size(); ++i) {
        const QString path = folder.filePath(files.at(i));
        if (path != currentFile())
            QFile::remove(path);
    }
}
}
