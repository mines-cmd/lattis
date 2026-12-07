#include "pathinput.h"
#include "testfiles.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

class PathInputTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void resolve_data();
    void resolve();
    void emptyDoesNothing();
    void checkAsQmlCallsIt();

private:
    QTemporaryDir m_home;
};

void PathInputTest::initTestCase()
{
    QVERIFY(m_home.isValid());
    QVERIFY(QDir(m_home.path()).mkpath(QStringLiteral("My Games/a#b")));
    writeFile(m_home.path() + QStringLiteral("/My Games/game.iso"), "x");
}

void PathInputTest::resolve_data()
{
    QTest::addColumn<QString>("typed");
    QTest::addColumn<bool>("file");
    QTest::addColumn<bool>("mayBeMissing");
    // Relative to the home folder; null means rejected.
    QTest::addColumn<QString>("expected");

    const QString home = m_home.path();
    const QString folder = QStringLiteral("My Games");
    const QString rom = QStringLiteral("My Games/game.iso");

    QTest::newRow("full path") << home + "/My Games" << false << false << folder;
    QTest::newRow("tilde") << "~/My Games" << false << false << folder;
    QTest::newRow("home itself") << "~" << false << false << QString("");
    QTest::newRow("spaces and newline") << "  ~/My Games \n" << false << false << folder;
    QTest::newRow("double quotes") << "\"~/My Games\"" << false << false << folder;
    QTest::newRow("single quotes") << "'" + home + "/My Games'" << false << false << folder;
    QTest::newRow("file url") << "file://" + home + "/My%20Games" << false << false << folder;
    QTest::newRow("quoted file url") << "'file://" + home + "/My%20Games'" << false << false << folder;
    QTest::newRow("unescaped hash in url") << "file://" + home + "/My Games/a#b" << false << false
                                           << "My Games/a#b";
    QTest::newRow("trailing slash") << "~/My Games/" << false << false << folder;
    QTest::newRow("a file") << "~/My Games/game.iso" << true << false << rom;

    QTest::newRow("relative") << "My Games" << false << false << QString();
    QTest::newRow("relative may be missing") << "new" << false << true << QString();
    QTest::newRow("another user's home") << "~other/x" << false << true << QString();
    QTest::newRow("missing folder") << "~/nope" << false << false << QString();
    QTest::newRow("missing file") << "~/nope.iso" << true << false << QString();
    QTest::newRow("file as folder") << "~/My Games/game.iso" << false << false << QString();
    QTest::newRow("file as new folder") << "~/My Games/game.iso" << false << true << QString();
    QTest::newRow("folder as file") << "~/My Games" << true << false << QString();

    QTest::newRow("folder to be made") << "~/new/prefix" << false << true << "new/prefix";
    QTest::newRow("a file is never made") << "~/new.iso" << true << true << QString();
}

void PathInputTest::resolve()
{
    QFETCH(QString, typed);
    QFETCH(bool, file);
    QFETCH(bool, mayBeMissing);
    QFETCH(QString, expected);

    const auto result = PathInput::resolve(typed, file ? PathInput::Kind::File : PathInput::Kind::Folder,
                                           mayBeMissing, m_home.path());
    if (expected.isNull()) {
        QCOMPARE(result.path, QString());
        QVERIFY(!result.error.isEmpty());
    } else {
        QCOMPARE(result.error, QString());
        QCOMPARE(result.path, expected.isEmpty() ? m_home.path() : m_home.path() + u'/' + expected);
    }
}

void PathInputTest::emptyDoesNothing()
{
    for (const QString &typed : {QString(), QStringLiteral("  "), QStringLiteral("\"\"")}) {
        const auto result = PathInput::resolve(typed, PathInput::Kind::Folder, false, m_home.path());
        QVERIFY(result.path.isEmpty());
        QVERIFY(result.error.isEmpty());
    }
}

void PathInputTest::checkAsQmlCallsIt()
{
    const PathInput input;
    const QString rom = m_home.path() + QStringLiteral("/My Games/game.iso");
    QCOMPARE(input.check(rom, QStringLiteral("file")).value(QStringLiteral("path")).toString(), rom);
    QVERIFY(!input.check(rom, QStringLiteral("folder")).value(QStringLiteral("error")).toString().isEmpty());
    QCOMPARE(input.check(rom, QStringLiteral("any")).value(QStringLiteral("path")).toString(), rom);
    QCOMPARE(input.check(m_home.path(), QStringLiteral("any")).value(QStringLiteral("path")).toString(), m_home.path());
}

QTEST_GUILESS_MAIN(PathInputTest)
#include "pathinput_test.moc"
