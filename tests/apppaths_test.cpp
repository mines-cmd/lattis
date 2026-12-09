#include "apppaths.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class AppPathsTest : public QObject
{
    Q_OBJECT

private slots:
    void folderIsNotMissing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(AppPaths::missingTarget(dir.path()).isEmpty());
    }

    void absentPathIsNotMissing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(AppPaths::missingTarget(dir.filePath("nothing")).isEmpty());
    }

    void workingLinkIsNotMissing()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QDir().mkpath(dir.filePath("real")));
        QVERIFY(QFile::link(dir.filePath("real"), dir.filePath("lattis")));
        QVERIFY(AppPaths::missingTarget(dir.filePath("lattis")).isEmpty());
    }

    void danglingLinkNamesItsTarget()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath("drive/lattis");
        QVERIFY(QFile::link(target, dir.filePath("lattis")));
        QCOMPARE(AppPaths::missingTarget(dir.filePath("lattis")), target);
    }

    void linkToALinkThatDangles()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(QFile::link(dir.filePath("gone"), dir.filePath("middle")));
        QVERIFY(QFile::link(dir.filePath("middle"), dir.filePath("lattis")));
        QVERIFY(!AppPaths::missingTarget(dir.filePath("lattis")).isEmpty());
    }

    void linkWorksOnceTheTargetAppears()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString target = dir.filePath("drive/lattis");
        QVERIFY(QFile::link(target, dir.filePath("lattis")));
        QVERIFY(!AppPaths::missingTarget(dir.filePath("lattis")).isEmpty());
        QVERIFY(QDir().mkpath(target));
        QVERIFY(AppPaths::missingTarget(dir.filePath("lattis")).isEmpty());
    }

    void libraryIsConnectedOnceItsDriveIsBack()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(!AppPaths::libraryConnected());
        const QString target = dir.filePath("drive/lattis");
        QVERIFY(QFile::link(target, dir.filePath("lattis")));
        AppPaths::useTemporaryLibrary(dir.filePath("scratch"), target, dir.filePath("lattis"));
        QCOMPARE(AppPaths::missingLibrary(), target);
        QVERIFY(!AppPaths::libraryConnected());
        QVERIFY(QDir().mkpath(target));
        QVERIFY(AppPaths::libraryConnected());
    }

    void temporaryLibraryDependsOnTheMissingPlace()
    {
        QVERIFY(AppPaths::temporaryLibrary("/mnt/a/lattis") != AppPaths::temporaryLibrary("/mnt/b/lattis"));
        QCOMPARE(AppPaths::temporaryLibrary("/mnt/a/lattis"), AppPaths::temporaryLibrary("/mnt/a/lattis"));
    }
};

QTEST_APPLESS_MAIN(AppPathsTest)
#include "apppaths_test.moc"
