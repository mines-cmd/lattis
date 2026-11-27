#include "paths.h"

#include <QTest>

class PathsTest : public QObject
{
    Q_OBJECT

private slots:
    void expandHome_data();
    void expandHome();
    void tilde_data();
    void tilde();
};

void PathsTest::expandHome_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QString>("expected");

    QTest::newRow("below home") << "~/Applications/a" << "/home/u/Applications/a";
    QTest::newRow("home itself") << "~" << "/home/u";
    QTest::newRow("tilde inside") << "/opt/~x" << "/opt/~x";
    QTest::newRow("another user's home") << "~other/x" << "~other/x";
    QTest::newRow("full path") << "/x/~y" << "/x/~y";
    QTest::newRow("empty") << QString() << QString();
}

void PathsTest::expandHome()
{
    QFETCH(QString, path);
    QFETCH(QString, expected);
    QCOMPARE(Paths::expandHome(path, QStringLiteral("/home/u")), expected);
}

void PathsTest::tilde_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QString>("home");
    QTest::addColumn<QString>("expected");

    QTest::newRow("below home") << "/home/u/Games" << "/home/u" << "~/Games";
    QTest::newRow("home itself") << "/home/u" << "/home/u" << "~";
    QTest::newRow("longer name") << "/home/user" << "/home/u" << "/home/user";
    QTest::newRow("elsewhere") << "/opt/home/u" << "/home/u" << "/opt/home/u";
    QTest::newRow("no home") << "/home/u/Games" << QString() << "/home/u/Games";
    QTest::newRow("no home, empty path") << QString() << QString() << QString();
}

void PathsTest::tilde()
{
    QFETCH(QString, path);
    QFETCH(QString, home);
    QFETCH(QString, expected);
    QCOMPARE(Paths::tilde(path, home), expected);
}

QTEST_APPLESS_MAIN(PathsTest)
#include "paths_test.moc"
