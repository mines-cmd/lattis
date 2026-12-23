#include "applog.h"
#include "testfiles.h"

#include <QCoreApplication>
#include <QDir>
#include <QLoggingCategory>
#include <QMutex>
#include <QProcess>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTest>
#include <QTimeZone>

#include <csignal>
#include <thread>
#include <vector>

Q_LOGGING_CATEGORY(lcTest, "lattis.test")

namespace {
// What was installed before AppLog, in place of the default handler that prints to stderr.
QStringList passedOn;
QMutex passedOnMutex;

void record(QtMsgType, const QMessageLogContext &, const QString &message)
{
    const QMutexLocker lock(&passedOnMutex);
    passedOn.append(message);
}

QStringList linesOf(const QString &path)
{
    QStringList lines = QString::fromUtf8(readFile(path)).split(QLatin1Char('\n'));
    if (!lines.isEmpty() && lines.last().isEmpty())
        lines.removeLast();
    return lines;
}

const QString kTime = QStringLiteral("^\\d{2}:\\d{2}:\\d{2}\\.\\d{3} ");
constexpr int kHeaderLines = 4;
}

class AppLogTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QCoreApplication::setApplicationVersion(QStringLiteral("9.8.7"));
        QLoggingCategory::setFilterRules(QStringLiteral("lattis.test.debug=true"));
    }

    void init()
    {
        passedOn.clear();
        m_testHandler = qInstallMessageHandler(record);
    }

    void cleanup()
    {
        AppLog::close();
        qInstallMessageHandler(m_testHandler);
    }

    void headerAndLineFormat()
    {
        QTemporaryDir dir;
        const QDateTime started(QDate(2026, 12, 6), QTime(20, 46, 20));
        AppLog::install({dir.path(), AppLog::kMaxBytes, started});
        QCOMPARE(AppLog::dir(), dir.path());
        QCOMPARE(AppLog::currentFile(), dir.filePath(QStringLiteral("lattis-20261206-204620.log")));

        qCDebug(lcTest) << "one";
        qCInfo(lcTest) << "two";
        qCWarning(lcTest).noquote() << "three: ação";
        qCCritical(lcTest) << "four";
        qWarning("five");
        AppLog::setScale(1.25);
        qCInfo(lcTest) << "six";
        AppLog::finish(3);
        qCInfo(lcTest) << "after the end";

        const QStringList lines = linesOf(dir.filePath(QStringLiteral("lattis-20261206-204620.log")));
        QCOMPARE(lines.size(), kHeaderLines + 7);
        QVERIFY(lines.at(0).startsWith(QStringLiteral("Lattis 9.8.7")));
        QVERIFY(lines.at(0).contains(QStringLiteral(" · Qt %1 · ").arg(QString::fromLatin1(qVersion()))));
        QVERIFY(lines.at(0).contains(QStringLiteral(" · kernel ")));
        QVERIFY(lines.at(1).startsWith(QStringLiteral("session: ")));
        QVERIFY(lines.at(1).contains(QStringLiteral(" · desktop: ")));
        QVERIFY(lines.at(1).contains(QStringLiteral(" · platform theme: ")));
        QVERIFY(lines.at(1).contains(QStringLiteral(" · logs: standard · scale 1.25")));
        QVERIFY(lines.at(1).endsWith(QStringLiteral(" · scale 1.25")));
        QVERIFY(lines.at(2).startsWith(QStringLiteral("data dir: ")));
        QVERIFY(lines.at(2).contains(QStringLiteral("(LATTIS_DATA: ")));
        QVERIFY(QRegularExpression(QStringLiteral("^started: 2026-12-06 20:46:20 [+-]\\d{2}:\\d{2}$"))
                    .match(lines.at(3))
                    .hasMatch());

        const QStringList expected = {
            QStringLiteral("D lattis\\.test  one"),       QStringLiteral("I lattis\\.test  two"),
            QStringLiteral("W lattis\\.test  three: ação"), QStringLiteral("C lattis\\.test  four"),
            QStringLiteral("W default  five"),            QStringLiteral("I lattis\\.test  six"),
        };
        for (int i = 0; i < expected.size(); ++i) {
            const QString line = lines.at(kHeaderLines + i);
            QVERIFY2(QRegularExpression(kTime + expected.at(i) + QLatin1Char('$')).match(line).hasMatch(), qPrintable(line));
        }
        QCOMPARE(lines.last(), QStringLiteral("exited with 3"));
        // The handler before AppLog still gets every message, unchanged.
        QCOMPARE(passedOn, QStringList({"one", "two", "three: ação", "four", "five", "six", "after the end"}));
    }

    void verboseHeaderAndRules()
    {
        QTemporaryDir dir;
        AppLog::install({dir.path(), AppLog::kMaxBytes, QDateTime(QDate(2026, 12, 6), QTime(20, 46, 20))});
        const QString file = AppLog::currentFile();
        QVERIFY(!QLoggingCategory("lattis.verbosetest").isDebugEnabled());
        AppLog::setVerbose(true);
        QVERIFY(QLoggingCategory("lattis.verbosetest").isDebugEnabled());
        QVERIFY(QLoggingCategory("qt.qml.binding.removal").isInfoEnabled());
        QVERIFY(linesOf(file).at(1).contains(QStringLiteral(" · logs: detailed · scale ")));
        AppLog::setVerbose(false);
        QVERIFY(!QLoggingCategory("lattis.verbosetest").isDebugEnabled());
        QVERIFY(linesOf(file).at(1).contains(QStringLiteral(" · logs: standard · scale ")));
        AppLog::setVerbose(false);
        QCOMPARE(linesOf(file).size(), kHeaderLines);
        QLoggingCategory::setFilterRules(QStringLiteral("lattis.test.debug=true"));
    }

    void verboseExpires()
    {
        const QDateTime on(QDate(2026, 12, 23), QTime(10, 0), QTimeZone::UTC);
        QVERIFY(AppLog::verboseActive(on, on));
        QVERIFY(AppLog::verboseActive(on, on.addSecs(24 * 3600 - 1)));
        QVERIFY(!AppLog::verboseActive(on, on.addSecs(24 * 3600)));
        QVERIFY(!AppLog::verboseActive(on, on.addDays(30)));
        // A clock set back, or a time written by hand in the future, doesn't count.
        QVERIFY(!AppLog::verboseActive(on, on.addSecs(-1)));
        QVERIFY(!AppLog::verboseActive(QDateTime(), on));
    }

    void multiLineMessage()
    {
        QTemporaryDir dir;
        AppLog::install({dir.path()});
        const QString path = AppLog::currentFile();
        qCWarning(lcTest).noquote() << "first\nsecond\nthird\n";

        const QStringList lines = linesOf(path);
        QCOMPARE(lines.size(), kHeaderLines + 3);
        QVERIFY(lines.at(kHeaderLines).endsWith(QStringLiteral("W lattis.test  first")));
        QCOMPARE(lines.at(kHeaderLines + 1), QStringLiteral("    second"));
        QCOMPARE(lines.at(kHeaderLines + 2), QStringLiteral("    third"));
    }

    void severalThreads()
    {
        QTemporaryDir dir;
        AppLog::install({dir.path()});
        const QString path = AppLog::currentFile();
        constexpr int kThreads = 8;
        constexpr int kMessages = 200;
        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; ++t) {
            threads.emplace_back([t] {
                for (int i = 0; i < kMessages; ++i)
                    qCInfo(lcTest).noquote() << QStringLiteral("thread %1 message %2 end").arg(t).arg(i);
            });
        }
        for (std::thread &thread : threads)
            thread.join();

        const QStringList lines = linesOf(path).mid(kHeaderLines);
        QCOMPARE(lines.size(), kThreads * kMessages);
        const QRegularExpression whole(kTime + QStringLiteral("I lattis\\.test  thread \\d message \\d+ end$"));
        for (const QString &line : lines)
            QVERIFY2(whole.match(line).hasMatch(), qPrintable(line));
    }

    void sizeCap()
    {
        QTemporaryDir dir;
        constexpr qint64 kCap = 2000;
        AppLog::install({dir.path(), kCap});
        const QString path = AppLog::currentFile();
        for (int i = 0; i < 100; ++i)
            qCWarning(lcTest) << "a line that fills the file up" << i;
        const QByteArray full = readFile(path);
        qCCritical(lcTest) << "more";
        AppLog::finish(0);

        QCOMPARE(readFile(path), full);
        const QStringList lines = linesOf(path);
        QVERIFY(lines.last().contains(QStringLiteral("W lattis.log  log cut:")));
        QCOMPARE(lines.filter(QStringLiteral("log cut")).size(), 1);
        QVERIFY(full.size() - lines.last().toUtf8().size() - 1 <= kCap);
        QCOMPARE(passedOn.size(), 101);
    }

    void discard()
    {
        QTemporaryDir dir;
        AppLog::install({dir.path()});
        qCInfo(lcTest) << "before";
        AppLog::discard();
        QCOMPARE(AppLog::currentFile(), QString());
        qCInfo(lcTest) << "after";
        AppLog::finish(0);

        QVERIFY(QDir(dir.path()).isEmpty());
        QCOMPARE(passedOn, QStringList({"before", "after"}));
    }

    void lastRunCrashed_data()
    {
        QTest::addColumn<QByteArray>("content");
        QTest::addColumn<bool>("crashed");
        const QByteArray header = "header\n12:00:00.000 I lattis.test: hello\n";
        QTest::newRow("exited with 0") << header + "exited with 0\n" << false;
        QTest::newRow("no trailing newline") << header + "exited with 0" << false;
        QTest::newRow("exited with 1") << header + "exited with 1\n" << true;
        QTest::newRow("crashed") << header + "crashed: SIGSEGV\nlattis(+0x1)\n" << true;
        QTest::newRow("crashed then exit 0") << header + "crashed: SIGABRT\nexited with 0\n" << true;
        QTest::newRow("no last line") << header << true;
        QTest::newRow("empty file") << QByteArray() << true;
        QTest::newRow("cut by the cap") << header + "12:00:01.000 W lattis.log: stopped\n" << true;
    }

    void lastRunCrashed()
    {
        QFETCH(QByteArray, content);
        QFETCH(bool, crashed);
        QTemporaryDir dir;
        writeFile(dir.filePath(QStringLiteral("lattis-20261201-120000.log")), "exited with 1\n");
        writeFile(dir.filePath(QStringLiteral("lattis-20261202-120000.log")), content);
        QCOMPARE(AppLog::lastRunCrashed(dir.path()),
                 crashed ? QStringLiteral("lattis-20261202-120000.log") : QString());
    }

    void lastRunCrashedWithoutFiles()
    {
        QTemporaryDir dir;
        QCOMPARE(AppLog::lastRunCrashed(dir.path()), QString());
        writeFile(dir.filePath(QStringLiteral("notes.txt")), "x");
        QCOMPARE(AppLog::lastRunCrashed(dir.path()), QString());
        QCOMPARE(AppLog::lastRunCrashed(dir.filePath(QStringLiteral("missing"))), QString());
    }

    void lastRunCrashedIgnoresADiscardedRun()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath(QStringLiteral("lattis-20261201-120000.log")), "header\nexited with 0\n");
        // A second copy that found one running: its file is removed, so the run before it is judged.
        AppLog::install({dir.path(), AppLog::kMaxBytes, QDateTime(QDate(2026, 12, 2), QTime(12, 0))});
        AppLog::discard();
        AppLog::finish(0);
        QCOMPARE(AppLog::lastRunCrashed(dir.path()), QString());
    }

    void lastRunCrashedAfterAnUnfinishedRun()
    {
        QTemporaryDir dir;
        AppLog::install({dir.path(), AppLog::kMaxBytes, QDateTime(QDate(2026, 12, 2), QTime(12, 0))});
        const QString name = QFileInfo(AppLog::currentFile()).fileName();
        AppLog::close();
        QCOMPARE(AppLog::lastRunCrashed(dir.path()), name);
    }

    void pruning()
    {
        QTemporaryDir dir;
        // Older than every file below, as after the clock was set back: still not deleted.
        AppLog::install({dir.path(), AppLog::kMaxBytes, QDateTime(QDate(2020, 1, 1), QTime(0, 0))});
        const QString current = AppLog::currentFile();
        for (int i = 1; i <= 12; ++i)
            writeFile(dir.filePath(QStringLiteral("lattis-20261201-1200%1.log").arg(i, 2, 10, QLatin1Char('0'))), "x");
        writeFile(dir.filePath(QStringLiteral("lattis-20261201-120003-42.log")), "x");
        writeFile(dir.filePath(QStringLiteral("notes.txt")), "x");
        writeFile(dir.filePath(QStringLiteral("launch/lattis-20200101-000000.log")), "x");

        AppLog::prune();

        QStringList kept = {QStringLiteral("lattis-20200101-000000.log"), QStringLiteral("lattis-20261201-120003-42.log")};
        for (int i = 4; i <= 12; ++i)
            kept.append(QStringLiteral("lattis-20261201-1200%1.log").arg(i, 2, 10, QLatin1Char('0')));
        kept.append(QStringLiteral("notes.txt"));
        kept.sort();
        QStringList left = QDir(dir.path()).entryList(QDir::Files);
        left.sort();
        QCOMPARE(left, kept);
        QVERIFY(QFile::exists(current));
        QVERIFY(QFile::exists(dir.filePath(QStringLiteral("launch/lattis-20200101-000000.log"))));
    }

    void secondFileInTheSameSecond()
    {
        QTemporaryDir dir;
        const QDateTime started(QDate(2026, 12, 6), QTime(20, 46, 20));
        AppLog::install({dir.path(), AppLog::kMaxBytes, started});
        qCInfo(lcTest) << "the first copy";
        const QString first = AppLog::currentFile();
        const QByteArray before = readFile(first);

        AppLog::install({dir.path(), AppLog::kMaxBytes, started});
        QCOMPARE(AppLog::currentFile(),
                 dir.filePath(QStringLiteral("lattis-20261206-204620-%1.log").arg(QCoreApplication::applicationPid())));
        QCOMPARE(readFile(first), before);
    }

    void noWritableDirectory()
    {
        QTemporaryDir dir;
        writeFile(dir.filePath(QStringLiteral("file")), "x");
        AppLog::install({dir.filePath(QStringLiteral("file/logs"))});
        QCOMPARE(AppLog::currentFile(), QString());
        QCOMPARE(passedOn.size(), 1);
        QVERIFY(passedOn.first().startsWith(QStringLiteral("can't write a log file in ")));
        qCWarning(lcTest) << "still printed";
        AppLog::setScale(2);
        AppLog::finish(0);
        QCOMPARE(passedOn.size(), 2);
    }

    void crash_data()
    {
        QTest::addColumn<QString>("how");
        QTest::addColumn<int>("signal");
        QTest::addColumn<QString>("lastMessage");
        QTest::newRow("segfault") << QStringLiteral("segfault") << int(SIGSEGV) << QString();
        QTest::newRow("stack overflow") << QStringLiteral("overflow") << int(SIGSEGV) << QString();
        QTest::newRow("stack overflow on a worker thread") << QStringLiteral("thread-overflow") << int(SIGSEGV)
                                                           << QString();
        QTest::newRow("uncaught exception")
            << QStringLiteral("throw") << int(SIGABRT)
            << QStringLiteral("F lattis.log  terminate: uncaught std::runtime_error: the helper threw");
        // The line is in the file before the abort: it is unbuffered.
        QTest::newRow("qFatal") << QStringLiteral("fatal") << int(SIGABRT)
                                << QStringLiteral("F default  the helper gave up");
        QTest::newRow("after the size cut") << QStringLiteral("cut-segfault") << int(SIGSEGV)
                                            << QStringLiteral("only a crash is written after this");
        QTest::newRow("qFatal after the size cut") << QStringLiteral("cut-fatal") << int(SIGABRT)
                                                   << QStringLiteral("F default  the helper gave up");
        QTest::newRow("while exiting") << QStringLiteral("exit-segfault") << int(SIGSEGV)
                                       << QStringLiteral("exited with 0");
    }

    void crash()
    {
        QFETCH(QString, how);
        QFETCH(int, signal);
        QFETCH(QString, lastMessage);

        QTemporaryDir dir;
        QProcess helper;
        // A sanitizer build would report the crash itself and exit instead of dying by the signal.
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("ASAN_OPTIONS"),
                           QStringLiteral("handle_segv=0:handle_abort=0:detect_leaks=0"));
        helper.setProcessEnvironment(environment);
        helper.start(QStringLiteral(APPLOG_CRASHER), {how, dir.path()});
        QVERIFY(helper.waitForFinished());
        QCOMPARE(helper.exitStatus(), QProcess::CrashExit);
        QCOMPARE(helper.exitCode(), signal);

        const QStringList logs = QDir(dir.path()).entryList(QDir::Files);
        QCOMPARE(logs.size(), 1);
        const QStringList lines = linesOf(dir.filePath(logs.first()));
        const qsizetype at = lines.indexOf(signal == SIGSEGV ? QStringLiteral("crashed: SIGSEGV")
                                                             : QStringLiteral("crashed: SIGABRT"));
        QVERIFY2(at >= kHeaderLines, qPrintable(lines.join(QLatin1Char('\n'))));
        if (!lastMessage.isEmpty())
            QVERIFY2(lines.at(at - 1).endsWith(lastMessage), qPrintable(lines.at(at - 1)));

        // Past the size cut, the lines the file missed come before the backtrace: the ring's last
        // AppLog::kRingLines, oldest first, a long one cut to fit.
        const bool wasCut = how.startsWith(QLatin1String("cut-"));
        const QString ringTitle = QStringLiteral("last lines before the crash:");
        QCOMPARE(lines.count(ringTitle), wasCut ? 1 : 0);
        qsizetype framesAt = at + 1;
        if (wasCut) {
            QCOMPARE(lines.at(at + 1), ringTitle);
            const QStringList ring = lines.mid(at + 2, AppLog::kRingLines);
            QCOMPARE(ring.size(), AppLog::kRingLines);
            const QRegularExpression whole(kTime + QStringLiteral("[DIWCF] "));
            for (const QString &line : ring)
                QVERIFY2(whole.match(line).hasMatch(), qPrintable(line));
            // 300 numbered lines and the long one: the ring wrapped. A qFatal's line is in the file, not here.
            QVERIFY(ring.first().endsWith(QStringLiteral(" up 45")));
            QCOMPARE(ring.filter(QStringLiteral("fills the file up 299")).size(), 1);
            const QStringList longLine = ring.filter(QStringLiteral("a long line x"));
            QCOMPARE(longLine.size(), 1);
            QCOMPARE(longLine.first().size(), AppLog::kRingLineBytes - 1);
            QVERIFY(longLine.first().endsWith(QLatin1Char('x')));
            if (how == QLatin1String("cut-fatal")) {
                QVERIFY(ring.filter(lastMessage).isEmpty());
                QCOMPARE(lines.filter(lastMessage).size(), 1);
            }
            framesAt = at + 2 + AppLog::kRingLines;
        }

        // The rest is the backtrace, one frame a line, with offsets into the program.
        const QStringList frames = lines.mid(framesAt);
        QVERIFY(!frames.isEmpty());
        const QRegularExpression frame(QStringLiteral("\\[0x[0-9a-f]+\\]$"));
        for (const QString &line : frames)
            QVERIFY2(frame.match(line).hasMatch(), qPrintable(line));
        QVERIFY2(!frames.filter(QStringLiteral("applog_crasher(+0x")).isEmpty(),
                 qPrintable(frames.join(QLatin1Char('\n'))));
    }

private:
    QtMessageHandler m_testHandler = nullptr;
};

QTEST_GUILESS_MAIN(AppLogTest)
#include "applog_test.moc"
