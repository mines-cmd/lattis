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
    void userFolders();
    void unmounted();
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

    // The launch options' own variable stands for Steam's folder.
    Game game;
    game.platform = kProtonPlatform;
    game.shortcut = 2900000001u;
    const auto of = [&](const QString &options) {
        game.launchOptions = options;
        return GamePrefix::folder(GamePrefix::owner(game, QStringLiteral("/home/me")), libraries);
    };
    QCOMPARE(of(QStringLiteral("STEAM_COMPAT_DATA_PATH=~/p %command%")), QStringLiteral("/home/me/p"));
    QCOMPARE(of(QStringLiteral("STEAM_COMPAT_DATA_PATH=\"$HOME/a b/\" %command%")), QStringLiteral("/home/me/a b"));
    QCOMPARE(of(QStringLiteral("STEAM_COMPAT_DATA_PATH=${HOME}/p")), QStringLiteral("/home/me/p"));
    for (const char *unclear : {"\"~/p\"", "'$HOME/p'", "$OTHER/p", "relative", "/a/`b`", ""})
        QCOMPARE(of(QStringLiteral("STEAM_COMPAT_DATA_PATH=%1 %command%").arg(QLatin1String(unclear))), QString());
    QCOMPARE(of(QStringLiteral("%command% STEAM_COMPAT_DATA_PATH=/x")),
             QStringLiteral("/a/steamapps/compatdata/2900000001"));
}

void GamePrefixTest::unmounted()
{
    QTemporaryDir dir;
    const QString drive = dir.filePath(QStringLiteral("my drive"));
    QVERIFY(QDir().mkpath(drive));
    const auto write = [&](const char *name, const QString &text) {
        QFile file(dir.filePath(QLatin1String(name)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(text.toUtf8());
    };
    const QString escaped = QString(drive).replace(u' ', QStringLiteral("\\040"));
    write("fstab", QStringLiteral("# comment\nUUID=1 / ext4 rw 0 0\nUUID=2 none swap sw 0 0\nUUID=3 %1 ext4 rw 0 0\n")
                       .arg(escaped));
    write("mountinfo", QStringLiteral("20 1 8:1 / / rw - ext4 /dev/sda1 rw\n"));
    qputenv("LATTIS_FSTAB", dir.filePath(QStringLiteral("fstab")).toUtf8());
    qputenv("LATTIS_MOUNTINFO", dir.filePath(QStringLiteral("mountinfo")).toUtf8());
    const auto done = qScopeGuard([] {
        qunsetenv("LATTIS_FSTAB");
        qunsetenv("LATTIS_MOUNTINFO");
    });

    QCOMPARE(GamePrefix::unmountedPoint(drive + QStringLiteral("/prefix")), drive);
    QVERIFY(!GamePrefix::available(drive + QStringLiteral("/prefix")));
    QCOMPARE(GamePrefix::unmountedPoint(dir.filePath(QStringLiteral("elsewhere"))), QString());
    // Through a link as well.
    QVERIFY(QFile::link(drive, dir.filePath(QStringLiteral("link"))));
    QCOMPARE(GamePrefix::unmountedPoint(dir.filePath(QStringLiteral("link/prefix"))), drive);

    write("mountinfo", QStringLiteral("30 1 0:40 / %1 rw - autofs systemd-1 rw\n").arg(escaped));
    QCOMPARE(GamePrefix::unmountedPoint(drive), drive);
    write("mountinfo", QStringLiteral("30 1 0:40 / %1 rw - autofs systemd-1 rw\n"
                                      "31 30 8:2 / %1 rw shared:1 - ext4 /dev/sdb1 rw\n").arg(escaped));
    QCOMPARE(GamePrefix::unmountedPoint(drive), QString());
    QVERIFY(GamePrefix::available(drive + QStringLiteral("/prefix")));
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

void GamePrefixTest::userFolders()
{
    QTemporaryDir dir;
    const auto drive = [&](const char *name) { return dir.filePath(QLatin1String(name)) + QStringLiteral("/drive_c"); };
    const auto folders = [&](const QString &driveC, const QStringList &names) {
        for (const QString &name : names)
            QVERIFY(QDir().mkpath(driveC + QStringLiteral("/users/") + name));
    };
    const QString me = QStringLiteral("alice");
    const QString steamUser = QStringLiteral("steamuser");

    // umu: the Linux user's name is a link to steamuser.
    const QString umu = drive("umu");
    folders(umu, {steamUser, QStringLiteral("Public")});
    QVERIFY(QFile::link(steamUser, umu + QStringLiteral("/users/alice")));
    QCOMPARE(GamePrefix::users(umu), QStringList{steamUser});
    QCOMPARE(GamePrefix::user(umu, me), steamUser);
    QCOMPARE(GamePrefix::userFor(umu, me, me), steamUser);

    // A Wine prefix Lattis linked: the other way round.
    const QString linked = drive("linked");
    folders(linked, {me, QStringLiteral("Public")});
    QVERIFY(QFile::link(me, linked + QStringLiteral("/users/steamuser")));
    QCOMPARE(GamePrefix::users(linked), QStringList{me});
    QCOMPARE(GamePrefix::user(linked, QStringLiteral("bob")), me);
    QCOMPARE(GamePrefix::userFor(linked, steamUser, me), me);
    QCOMPARE(GamePrefix::userFor(linked, QStringLiteral("bob"), me), me);

    const QString plain = drive("plain");
    folders(plain, {me});
    QCOMPARE(GamePrefix::user(plain, me), me);
    QCOMPARE(GamePrefix::userFor(plain, steamUser, me), me);

    const QString both = drive("both");
    folders(both, {me, steamUser});
    QCOMPARE(GamePrefix::users(both), QStringList({steamUser, me}));
    QCOMPARE(GamePrefix::user(both, me), steamUser);
    QCOMPARE(GamePrefix::userFor(both, me, me), me);
    QCOMPARE(GamePrefix::userFor(both, QStringLiteral("Public"), me), QStringLiteral("Public"));

    QCOMPARE(GamePrefix::user(drive("none"), me), steamUser);

    const QString umuFolder = dir.filePath(QStringLiteral("umu"));
    QVERIFY(QFile::link(QStringLiteral("."), umuFolder + QStringLiteral("/pfx")));
    QCOMPARE(GamePrefix::realPath(umuFolder, umuFolder + QStringLiteral("/pfx/drive_c/users/alice/save")),
             umuFolder + QStringLiteral("/drive_c/users/steamuser/save"));
}

QTEST_GUILESS_MAIN(GamePrefixTest)
#include "gameprefix_test.moc"
