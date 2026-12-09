#include "datamove.h"
#include "testfiles.h"

#include <QDir>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

namespace {
struct Calls
{
    QString busy;
    QList<bool> holds;
    int restarts = 0;
};

DataMove::Setup setupFor(const QString &dataDir, Calls *calls)
{
    return {dataDir, QDir::homePath(), [calls] { return calls->busy; }, [calls](bool on) { calls->holds.append(on); },
            [calls] { ++calls->restarts; }};
}
}

class DataMoveTest : public QObject
{
    Q_OBJECT

private slots:
    void init()
    {
        qunsetenv("LATTIS_DATA");
        qunsetenv("LATTIS_DATA_MOVE");
    }

    void lockedByEnvironment()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Calls calls;
        qputenv("LATTIS_DATA", dir.path().toUtf8());
        DataMove locked(setupFor(dir.path() + u"/data"_s, &calls));
        QVERIFY(locked.lockedText().contains(u"LATTIS_DATA"_s));
        QVERIFY(!locked.start(dir.path()).isEmpty());
        QVERIFY(calls.holds.isEmpty());

        // The screenshot hook treats it as the default location.
        qputenv("LATTIS_DATA_MOVE", "open");
        const DataMove open(setupFor(dir.path() + u"/data"_s, &calls));
        QVERIFY(!open.lockedText().contains(u"LATTIS_DATA"_s));
    }

    void showsALinkAsMoved()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(dir.path() + u"/elsewhere/lattis"_s));
        QVERIFY(QFile::link(dir.path() + u"/elsewhere/lattis"_s, dir.path() + u"/data"_s));
        Calls calls;
        const DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QCOMPARE(move.movedTo(), dir.path() + u"/elsewhere/lattis"_s);
    }

    void refusesWhileSomethingRuns()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Calls calls;
        calls.busy = u"Close or wait for Hades first."_s;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QCOMPARE(move.start(dir.path()), calls.busy);
        QVERIFY(calls.holds.isEmpty());
        QVERIFY(!move.running());
    }

    void checkAnswersWithTheTarget()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/data/library/library.toml"_s, "x"_ba);
        QVERIFY(QDir().mkpath(dir.path() + u"/target"_s));
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QSignalSpy spy(&move, &DataMove::checked);
        move.check(dir.path() + u"/target"_s);
        QVERIFY(spy.wait(5000));
        const QVariantMap result = spy.first().at(1).toMap();
        QVERIFY(result.value(u"ok"_s).toBool());
        QCOMPARE(result.value(u"target"_s).toString(), dir.path() + u"/target/lattis"_s);

        spy.clear();
        move.check(dir.path() + u"/missing"_s);
        QVERIFY(spy.wait(5000));
        QVERIFY(!spy.first().at(1).toMap().value(u"ok"_s).toBool());
    }

    void movesHoldsAndRestarts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/data/library/library.toml"_s, "x"_ba);
        writeFile(dir.path() + u"/data/settings.toml"_s, "y"_ba);
        QVERIFY(QDir().mkpath(dir.path() + u"/target"_s));
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QSignalSpy finished(&move, &DataMove::finished);
        QVERIFY(move.start(dir.path() + u"/target"_s).isEmpty());
        QVERIFY(finished.wait(10000));
        QCOMPARE(finished.first().at(0).toString(), QString());
        QCOMPARE(calls.holds, QList<bool>{true});
        QCOMPARE(calls.restarts, 1);
        QVERIFY(QFileInfo(dir.path() + u"/data"_s).isSymLink());
        QVERIFY(QFileInfo::exists(dir.path() + u"/target/lattis/settings.toml"_s));
    }

    void movingBackNeedsAMovedLibrary()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/data/library/library.toml"_s, "x"_ba);
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QVERIFY(move.movedTo().isEmpty());
        QVERIFY(!move.startBack().isEmpty());
        QVERIFY(calls.holds.isEmpty());
        QVERIFY(!move.running());
    }

    void checkBackAnswersWithTheData()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/elsewhere/lattis/library/library.toml"_s, "x"_ba);
        QVERIFY(QFile::link(dir.path() + u"/elsewhere/lattis"_s, dir.path() + u"/data"_s));
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QSignalSpy spy(&move, &DataMove::checked);
        move.checkBack();
        QVERIFY(spy.wait(5000));
        QCOMPARE(spy.first().at(0).toString(), QString());
        const QVariantMap result = spy.first().at(1).toMap();
        QVERIFY(result.value(u"ok"_s).toBool());
        QCOMPARE(result.value(u"bytes"_s).toLongLong(), qint64(1));
    }

    void movesBackHoldsAndRestarts()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/elsewhere/lattis/library/library.toml"_s, "x"_ba);
        writeFile(dir.path() + u"/elsewhere/lattis/settings.toml"_s, "y"_ba);
        QVERIFY(QFile::link(dir.path() + u"/elsewhere/lattis"_s, dir.path() + u"/data"_s));
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QCOMPARE(move.movedTo(), dir.path() + u"/elsewhere/lattis"_s);
        QSignalSpy finished(&move, &DataMove::finished);
        QVERIFY(move.startBack().isEmpty());
        QVERIFY(finished.wait(10000));
        QCOMPARE(finished.first().at(0).toString(), QString());
        QCOMPARE(calls.holds, QList<bool>{true});
        QCOMPARE(calls.restarts, 1);
        QVERIFY(!QFileInfo(dir.path() + u"/data"_s).isSymLink());
        QVERIFY(QFileInfo(dir.path() + u"/data"_s).isDir());
        QVERIFY(QFileInfo::exists(dir.path() + u"/data/settings.toml"_s));
    }

    void movingBackRefusesWhileSomethingRuns()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(dir.path() + u"/elsewhere/lattis"_s));
        QVERIFY(QFile::link(dir.path() + u"/elsewhere/lattis"_s, dir.path() + u"/data"_s));
        Calls calls;
        calls.busy = u"Close or wait for Hades first."_s;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QCOMPARE(move.startBack(), calls.busy);
        QVERIFY(calls.holds.isEmpty());
    }

    void failureLetsTheLibraryGoOn()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        writeFile(dir.path() + u"/data/library/library.toml"_s, "x"_ba);
        Calls calls;
        DataMove move(setupFor(dir.path() + u"/data"_s, &calls));
        QSignalSpy finished(&move, &DataMove::finished);
        // The target doesn't exist: the move starts, and fails in its first check.
        QVERIFY(move.start(dir.path() + u"/missing"_s).isEmpty());
        QVERIFY(finished.wait(10000));
        QVERIFY(!finished.first().at(0).toString().isEmpty());
        QCOMPARE(calls.holds, (QList<bool>{true, false}));
        QCOMPARE(calls.restarts, 0);
        QVERIFY(!QFileInfo(dir.path() + u"/data"_s).isSymLink());
    }
};

QTEST_MAIN(DataMoveTest)
#include "datamove_test.moc"
