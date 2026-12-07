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
#include <cstring>
#include <execinfo.h>
#include <unistd.h>

Q_LOGGING_CATEGORY(lcLog, "lattis.log")

namespace AppLog {
namespace {
// The scale isn't known until a window shows, long after the header is written: it is put into
// this many bytes kept for it.
constexpr int kScaleWidth = 8;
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
        [[maybe_unused]] const auto written = write(fd, line, std::strlen(line));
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
        if (s.file.isOpen() && (fatal || !s.stopped)) {
            const QByteArray line = formatLine(type, context.category, message);
            if (fatal || s.written + line.size() <= s.maxBytes) {
                writeBytes(s, line);
            } else {
                writeBytes(s, formatLine(QtWarningMsg, lcLog().categoryName(),
                                         QStringLiteral("log cut: the file reached its size limit; only a crash is "
                                                        "written after this")));
                s.stopped = true;
            }
        }
    }
    s.previous(type, context, message);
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
    text += QStringLiteral("session: %1 · desktop: %2 · platform theme: %3 · scale ")
                .arg(orUnknown(qEnvironmentVariable("XDG_SESSION_TYPE")),
                     orUnknown(qEnvironmentVariable("XDG_CURRENT_DESKTOP")),
                     orUnknown(qEnvironmentVariable("QT_QPA_PLATFORMTHEME")));
    writeBytes(s, text.toUtf8());
    s.scaleAt = s.written;
    text = QStringLiteral("unknown").leftJustified(kScaleWidth) + QLatin1Char('\n');
    text += QStringLiteral("data dir: %1 (LATTIS_DATA: %2)\n")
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
    s.previous = qInstallMessageHandler(handle);
    s.installed = true;
}

void setScale(qreal scale)
{
    State &s = state();
    const QMutexLocker lock(&s.mutex);
    if (!s.file.isOpen())
        return;
    const QByteArray value = QByteArray::number(scale, 'g', 3).leftJustified(kScaleWidth, ' ', true);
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
    if (s.installed)
        qInstallMessageHandler(s.previous);
    s.installed = false;
    releaseCrashes();
    const QMutexLocker lock(&s.mutex);
    closeFile(s);
    s.path.clear();
    s.dir.clear();
}

void prune()
{
    static const QRegularExpression ours(QStringLiteral("^lattis-\\d{8}-\\d{6}(-\\d+)?\\.log$"));
    const QDir folder(dir());
    QStringList files = folder.entryList(QDir::Files).filter(ours);
    // Newest first, by the start time in the name; of two from one second, the one with a pid
    // came second.
    std::sort(files.begin(), files.end(), [](const QString &a, const QString &b) {
        const int order = a.left(kStampLength).compare(b.left(kStampLength));
        return order != 0 ? order > 0 : a.size() > b.size();
    });
    for (int i = kKeep; i < files.size(); ++i) {
        const QString path = folder.filePath(files.at(i));
        if (path != currentFile())
            QFile::remove(path);
    }
}
}
