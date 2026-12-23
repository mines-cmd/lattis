#include "watchdog.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

using Watchdog::Tracker;

class WatchdogTest : public QObject
{
    Q_OBJECT

private slots:
    void answeredPingsNeverFreeze()
    {
        Tracker tracker;
        quint64 answered = 0;
        for (qint64 now = 0; now < 60000; now += 1000) {
            const Tracker::Step step = tracker.tick(now, answered);
            QVERIFY(!step.froze);
            QVERIFY(!step.recovered);
            QVERIFY(step.post);
            answered = step.ping;
        }
    }

    void freezeIsReportedOnceThenRecovers()
    {
        Tracker tracker;
        quint64 answered = 0;
        Tracker::Step step = tracker.tick(0, answered);
        QVERIFY(step.post);
        QCOMPARE(step.ping, quint64(1));
        // Never answered: nothing new to post, and the freeze comes at 5 s, once.
        int froze = 0;
        for (qint64 now = 1000; now <= 8000; now += 1000) {
            step = tracker.tick(now, answered);
            QVERIFY(!step.post);
            if (step.froze) {
                ++froze;
                QCOMPARE(now, qint64(5000));
                QCOMPARE(step.seconds, qint64(5));
            }
        }
        QCOMPARE(froze, 1);
        // It comes back at 9 s: said once, and asked again at once.
        step = tracker.tick(9000, 1);
        QVERIFY(step.recovered);
        QCOMPARE(step.seconds, qint64(9));
        QVERIFY(step.post);
        QCOMPARE(step.ping, quint64(2));
        step = tracker.tick(10000, 2);
        QVERIFY(!step.recovered);
        QVERIFY(!step.froze);
    }

    void aSecondFreezeIsReportedAgain()
    {
        Tracker tracker;
        tracker.tick(0, 0);
        for (qint64 now = 1000; now <= 5000; now += 1000)
            tracker.tick(now, 0);
        QVERIFY(tracker.tick(6000, 1).recovered);
        for (qint64 now = 7000; now < 11000; now += 1000)
            QVERIFY(!tracker.tick(now, 1).froze);
        QVERIFY(tracker.tick(11000, 1).froze);
    }

    void aGapOfMoreThanTenSecondsIsASleepNotAFreeze()
    {
        Tracker tracker;
        tracker.tick(0, 0);
        tracker.tick(1000, 0);
        // The machine slept for an hour: no freeze, and the old ping is forgotten.
        Tracker::Step step = tracker.tick(3600000, 0);
        QVERIFY(step.slept);
        QVERIFY(!step.froze);
        QVERIFY(!step.recovered);
        QVERIFY(step.post);
        QCOMPARE(step.ping, quint64(2));
        step = tracker.tick(3601000, 2);
        QVERIFY(!step.froze);
        QVERIFY(!step.recovered);
    }

    void aSleepDuringAFreezeIsNotReportedAsRecovery()
    {
        Tracker tracker;
        tracker.tick(0, 0);
        for (qint64 now = 1000; now <= 6000; now += 1000)
            tracker.tick(now, 0);
        const Tracker::Step step = tracker.tick(100000, 1);
        QVERIFY(step.slept);
        QVERIFY(!step.recovered);
    }

    // The real thing: a child process whose main thread sleeps for 6 s.
    void blockedMainThreadIsLogged()
    {
        QTemporaryDir dir;
        QProcess helper;
        helper.start(QStringLiteral(WATCHDOG_HANG), {QStringLiteral("6"), dir.path()});
        QVERIFY(helper.waitForFinished(30000));
        QCOMPARE(helper.exitStatus(), QProcess::NormalExit);

        const QStringList logs = QDir(dir.path()).entryList(QDir::Files);
        QCOMPARE(logs.size(), 1);
        QFile file(dir.filePath(logs.first()));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QString text = QString::fromUtf8(file.readAll());
        QCOMPARE(text.count(QStringLiteral("main thread not responding for 5 s")), 1);
        QCOMPARE(text.count(QStringLiteral("main thread responding again after")), 1);
        const qsizetype backtrace = text.indexOf(QStringLiteral("main thread backtrace:\n"));
        QVERIFY2(backtrace > text.indexOf(QStringLiteral("not responding")), qPrintable(text));
        QVERIFY2(text.indexOf(QStringLiteral("(+0x"), backtrace) > backtrace || text.indexOf(QStringLiteral("watchdog_hang"), backtrace) > backtrace,
                 qPrintable(text));
        QVERIFY(text.indexOf(QStringLiteral("responding again")) > backtrace);
        QVERIFY(text.contains(QStringLiteral("exited with 0")));
    }

    void shortBlockIsNotAFreeze()
    {
        QTemporaryDir dir;
        QProcess helper;
        helper.start(QStringLiteral(WATCHDOG_HANG), {QStringLiteral("2"), dir.path()});
        QVERIFY(helper.waitForFinished(30000));
        const QStringList logs = QDir(dir.path()).entryList(QDir::Files);
        QCOMPARE(logs.size(), 1);
        QFile file(dir.filePath(logs.first()));
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(!file.readAll().contains("not responding"));
    }
};

QTEST_MAIN(WatchdogTest)
#include "watchdog_test.moc"
