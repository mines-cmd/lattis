#include "gameprefix.h"
#include "testfiles.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

class GamePrefixTest : public QObject
{
    Q_OBJECT

private slots:
    void folders();
    void layouts();
};

void GamePrefixTest::folders()
{
    const QStringList libraries{QStringLiteral("/a/steamapps"), QStringLiteral("/b/steamapps")};
    const GamePrefix::Owner proton{QStringLiteral("proton-x"), kProtonPlatform, 2900000001u};
    QCOMPARE(GamePrefix::folders(proton, libraries), QStringList{QStringLiteral("/a/steamapps/compatdata/2900000001")});
    const GamePrefix::Owner steam{QStringLiteral("steam-8"), {}, 0};
    QCOMPARE(GamePrefix::folders(steam, libraries),
             QStringList({QStringLiteral("/a/steamapps/compatdata/8"), QStringLiteral("/b/steamapps/compatdata/8")}));
    QCOMPARE(GamePrefix::folder(steam, libraries), QStringLiteral("/a/steamapps/compatdata/8"));
    QCOMPARE(GamePrefix::folder(proton, {}), QString());
    QCOMPARE(GamePrefix::folder({QStringLiteral("proton-x"), kProtonPlatform, 0}, libraries), QString());
    QCOMPARE(GamePrefix::folder({QStringLiteral("linux-x"), kLinuxPlatform, 0}, libraries), QString());
}

void GamePrefixTest::layouts()
{
    using GamePrefix::Layout;
    QTemporaryDir dir;
    const QString steam = dir.filePath(QStringLiteral("steam"));
    const QString umu = dir.filePath(QStringLiteral("umu"));
    const QString wine = dir.filePath(QStringLiteral("wine"));
    for (const QString &folder : {steam + QStringLiteral("/pfx/drive_c"), umu + QStringLiteral("/drive_c"),
                                  wine + QStringLiteral("/drive_c")})
        QVERIFY(QDir().mkpath(folder));
    QVERIFY(QFile::link(QStringLiteral("."), umu + QStringLiteral("/pfx")));

    QCOMPARE(GamePrefix::layout(steam), Layout::Steam);
    QCOMPARE(GamePrefix::driveC(steam), steam + QStringLiteral("/pfx/drive_c"));
    QCOMPARE(GamePrefix::layout(umu), Layout::Umu);
    QCOMPARE(GamePrefix::driveC(umu), umu + QStringLiteral("/drive_c"));
    QCOMPARE(GamePrefix::layout(wine), Layout::Wine);
    QCOMPARE(GamePrefix::winePrefix(wine), wine);
    // Not made yet: it will be Steam's.
    const QString missing = dir.filePath(QStringLiteral("missing"));
    QCOMPARE(GamePrefix::driveC(missing), missing + QStringLiteral("/pfx/drive_c"));
    QCOMPARE(GamePrefix::driveC(QString()), QString());
}

QTEST_GUILESS_MAIN(GamePrefixTest)
#include "gameprefix_test.moc"
