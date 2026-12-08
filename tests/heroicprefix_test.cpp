#include "heroicprefix.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#ifndef HEROIC_FIXTURE
#error HEROIC_FIXTURE must name tests/data/heroic
#endif

namespace {
const QString kRoot = QStringLiteral(HEROIC_FIXTURE);

HeroicPrefix read(const QString &appName, bool flatpak = false)
{
    return HeroicPrefixes::read(kRoot, appName, flatpak);
}

bool writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}
}

class HeroicPrefixTest : public QObject
{
    Q_OBJECT

private slots:
    void protonGameWithItsOwnPrefix()
    {
        const HeroicPrefix p = read(QStringLiteral("StrandedApp"));
        QCOMPARE(p.path, QStringLiteral("/home/test/Games/Heroic/Prefixes/Stranded Deep"));
        QVERIFY(p.proton);
        // A build outside Heroic's own tools folder: bin is the proton script itself.
        QCOMPARE(p.wine, (HeroicWine{QStringLiteral("/home/test/proton/proton"), QStringLiteral("Proton-GE"),
                                     QStringLiteral("proton"), QString()}));
        QVERIFY(!p.sharedDefault);
        QVERIFY(!p.native);
        QVERIFY(!p.flatpak);
        QVERIFY(p.shareable());
        QVERIFY(p.environment.isEmpty());
    }

    void noPrefixFolderYet()
    {
        // The fixture's prefixes are paths of a machine that isn't this one.
        QVERIFY(!read(QStringLiteral("StrandedApp")).exists);
        QVERIFY(read(QStringLiteral("StrandedApp")).shareable());
    }

    void wineGameWithAHomeRelativePrefix()
    {
        const HeroicPrefix p = read(QStringLiteral("WineApp"));
        QCOMPARE(p.path, QDir::homePath() + QStringLiteral("/Games/Heroic/Prefixes/Wine Game"));
        QVERIFY(!p.proton);
        QCOMPARE(p.wine.type, QStringLiteral("wine"));
        QCOMPARE(p.wine.bin, QStringLiteral("/home/test/wine/bin/wine"));
        QCOMPARE(p.wine.name, QStringLiteral("Wine-GE-8"));
        QVERIFY(!p.sharedDefault);
        QVERIFY(p.shareable());
    }

    void gameWithoutAPrefixSharesHeroicsDefault()
    {
        const HeroicPrefix p = read(QStringLiteral("SharedApp"));
        QCOMPARE(p.path, QStringLiteral("/home/test/Games/Heroic/Prefixes/default"));
        QVERIFY(p.sharedDefault);
        // Its Wine build is Heroic's default one too.
        QCOMPARE(p.wine.bin, QStringLiteral("/home/test/wine/bin/wine"));
        QVERIFY(!p.proton);
        QVERIFY(p.shareable());
    }

    void gameHeroicNeverConfiguredReadsAsTheDefaults()
    {
        const HeroicPrefix p = read(QStringLiteral("NoSuchApp"));
        QVERIFY(p.sharedDefault);
        QCOMPARE(p.path, QStringLiteral("/home/test/Games/Heroic/Prefixes/default"));
    }

    void flatpakHeroicCannotLendItsPrefix()
    {
        const HeroicPrefix p = read(QStringLiteral("StrandedApp"), true);
        QVERIFY(p.flatpak);
        QCOMPARE(p.path, QStringLiteral("/home/test/Games/Heroic/Prefixes/Stranded Deep"));
        QVERIFY(!p.shareable());
    }

    void existingPrefixAndTheCarriedOverEnvironment()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString prefix = dir.path() + QStringLiteral("/Prefixes/Env Game");
        QVERIFY(QDir().mkpath(prefix));
        QVERIFY(writeFile(dir.path() + QStringLiteral("/GamesConfig/EnvApp.json"),
                          QByteArray("{\"EnvApp\": {\"winePrefix\": \"") + prefix.toUtf8()
                              + "\", \"wineVersion\": {\"name\": \"GE-Proton11-7\", \"type\": \"proton\", "
                                "\"bin\": \"/steam/compatibilitytools.d/GE-Proton11-7/proton\"}, "
                                "\"enviromentOptions\": [{\"key\": \"DXVK_ASYNC\", \"value\": \"1\"}, "
                                "{\"key\": \" \", \"value\": \"x\"}, {\"key\": \"PROTON_LOG\", \"value\": \"\"}], "
                                "\"wrapperOptions\": [{\"exe\": \"mangohud\", \"args\": \"\"}], "
                                "\"launcherArgs\": \"-windowed\", \"enableEsync\": true, \"enableFsync\": false, "
                                "\"showMangohud\": true}}"));

        const HeroicPrefix p = HeroicPrefixes::read(dir.path(), QStringLiteral("EnvApp"), false);
        QVERIFY(p.exists);
        QVERIFY(p.proton);
        QCOMPARE(p.wine.bin, QStringLiteral("/steam/compatibilitytools.d/GE-Proton11-7/proton"));
        // Variables only; the wrappers, MangoHud and the launch arguments stay with Heroic.
        const QList<QPair<QString, QString>> expected = {{QStringLiteral("DXVK_ASYNC"), QStringLiteral("1")},
                                                         {QStringLiteral("PROTON_LOG"), QString()}};
        QCOMPARE(p.environment, expected);
        QVERIFY(p.esync);
        QVERIFY(!p.fsync);
    }

    void nativeLinuxInstallHasNoPrefixToShare()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QVERIFY(writeFile(dir.path() + QStringLiteral("/GamesConfig/LinuxApp.json"),
                          "{\"LinuxApp\": {\"winePrefix\": \"/home/test/Games/Heroic/Prefixes/Linux\"}}"));
        QVERIFY(writeFile(dir.path() + QStringLiteral("/legendaryConfig/legendary/installed.json"),
                          "{\"LinuxApp\": {\"platform\": \"Linux\"}}"));
        const HeroicPrefix p = HeroicPrefixes::read(dir.path(), QStringLiteral("LinuxApp"), false);
        QVERIFY(p.native);
        QVERIFY(!p.shareable());
    }

    void noPrefixNamedAnywhere()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const HeroicPrefix p = HeroicPrefixes::read(dir.path(), QStringLiteral("AnyApp"), false);
        QVERIFY(p.path.isEmpty());
        QVERIFY(!p.exists);
        QVERIFY(!p.sharedDefault);
        QVERIFY(!p.shareable());
    }
};

QTEST_APPLESS_MAIN(HeroicPrefixTest)
#include "heroicprefix_test.moc"
