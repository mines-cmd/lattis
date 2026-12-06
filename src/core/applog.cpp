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
};

State &state()
{
    // Never deleted: messages can still arrive while static objects are destroyed.
    static State *s = new State;
    return *s;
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
        if (s.file.isOpen()) {
            const QByteArray line = formatLine(type, context.category, message);
            if (s.written + line.size() <= s.maxBytes) {
                writeBytes(s, line);
            } else {
                writeBytes(s, formatLine(QtWarningMsg, lcLog().categoryName(),
                                         QStringLiteral("log cut: the file reached its size limit; nothing more is "
                                                        "written to it until the next start")));
                s.file.close();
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
    if (!s.file.isOpen())
        return;
    writeBytes(s, "exited with " + QByteArray::number(exitCode) + '\n');
    s.file.close();
}

void close()
{
    State &s = state();
    if (s.installed)
        qInstallMessageHandler(s.previous);
    s.installed = false;
    const QMutexLocker lock(&s.mutex);
    s.file.close();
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
