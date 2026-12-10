#include "rombytes.h"
#include "romscan.h"

#include <QDir>
#include <QTemporaryDir>
#include <QTest>

Q_DECLARE_METATYPE(RomName::Kind)

using RomName::Kind;

class RomScanTest : public QObject
{
    Q_OBJECT

private slots:
    void parse_data();
    void parse();
    void parseOnPlatform_data();
    void parseOnPlatform();
    void fixCase_data();
    void fixCase();
    void kindOf_data();
    void kindOf();

    void indexAddsNewFiles();
    void indexSkipsUpdatesAndDlc();
    void indexSkipsFolderUpdates();
    void indexAsksAboutDlcWithoutId();
    void indexKeepsExistingEntries();
    void indexFixesCaseOfNewEntries();
    void indexMatchesRenamesByTitleId();
    void indexMatchesRenamesByTitle();
    void indexMatchesRenamesWithOldTitle();
    void indexMatchesRenamesBySize();
    void indexUpdatesSizes();
    void scanFolders();
    void scanFolderGames();
    void scanWiiUFolders();
    void indexNamesNewFilesFromTheirContents();
    void updateNamesReadsOnlyTheScannersTitles();
    void scanNamesNewGamesFromFilesOnce();
    void scanNamesNewGamesFromADatabase();
    void updateNamesUsesTheDatabase();
    void scanNamesRetroPlatformsFromTheirDatabases();
    void scanRecordsSizes();
    void scanSkipsClaimedFiles();
    void scanTakesPlatformExtensions();
    void inspectPickUsesPlatformExtensions();
    void inspectPick_data();
    void inspectPick();
    void scanWithoutEmulators();
    void resolveFolders();
};

void RomScanTest::parse_data()
{
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("titleId");
    QTest::addColumn<Kind>("kind");

    // Switch dumps
    QTest::newRow("base") << "Mario Kart 8 Deluxe [0100152000022000][v0].nsp"
                          << "Mario Kart 8 Deluxe" << "0100152000022000" << Kind::Game;
    QTest::newRow("update") << "Mario Kart 8 Deluxe [0100152000022800][v196608].nsp"
                            << "Mario Kart 8 Deluxe" << "0100152000022800" << Kind::Update;
    QTest::newRow("dlc") << "Mario Kart 8 Deluxe - Booster Course Pass [0100152000023001][v0].nsp"
                         << "Mario Kart 8 Deluxe: Booster Course Pass" << "0100152000023001" << Kind::Dlc;
    QTest::newRow("colon and size") << "The Legend of Zelda: Tears of the Kingdom [0100F2C0115B6000][v0] (15.96 GB).nsp"
                                    << "The Legend of Zelda: Tears of the Kingdom" << "0100F2C0115B6000" << Kind::Game;
    QTest::newRow("dash for colon") << "The Legend of Zelda - Tears of the Kingdom [0100F2C0115B6000][USA].xci"
                                    << "The Legend of Zelda: Tears of the Kingdom" << "0100F2C0115B6000" << Kind::Game;
    QTest::newRow("lowercase hex") << "Kirby and the Forgotten Land [01004d300c5ae000][v0].nsp"
                                   << "Kirby and the Forgotten Land" << "01004D300C5AE000" << Kind::Game;
    QTest::newRow("underscores") << "Animal_Crossing_New_Horizons_[01006F8002326000][v0].nsp"
                                 << "Animal Crossing New Horizons" << "01006F8002326000" << Kind::Game;
    QTest::newRow("no space before group") << "Metroid Dread[010093801237C000][v0].xci"
                                           << "Metroid Dread" << "010093801237C000" << Kind::Game;
    QTest::newRow("dots in title") << "Super Smash Bros. Ultimate [01006A800016E000][v0] (NSP).nsp"
                                   << "Super Smash Bros. Ultimate" << "01006A800016E000" << Kind::Game;
    QTest::newRow("apostrophe") << "Luigi's Mansion 3 [0100DCA0064A6000][v0] (1.2 GB).nsp"
                                << "Luigi's Mansion 3" << "0100DCA0064A6000" << Kind::Game;
    QTest::newRow("dangling dash") << "Hollow Knight - [0100633007D48000][v0].nsp"
                                   << "Hollow Knight" << "0100633007D48000" << Kind::Game;
    QTest::newRow("tag before id") << "Xenoblade Chronicles 3 [Base] [010074F013262000] [v0].nsp"
                                   << "Xenoblade Chronicles 3" << "010074F013262000" << Kind::Game;
    QTest::newRow("curly braces") << "Fire Emblem  Engage {v0} [0100A6301214E000].xci"
                                  << "Fire Emblem Engage" << "0100A6301214E000" << Kind::Game;
    QTest::newRow("homebrew") << "Tetris.nro" << "Tetris" << "" << Kind::Game;
    QTest::newRow("only an id") << "[0100152000022000].nsp" << "[0100152000022000]" << "0100152000022000"
                                << Kind::Game;
    QTest::newRow("not an id") << "Game [0100152000022000X].nsp" << "Game" << "" << Kind::Game;
    // Scene-style names: dots for spaces, the title ID and version without brackets.
    QTest::newRow("scene update") << "MONSTER.HUNTER.GENERATIONS.ULTIMATE.0100770008DD8800.v262144.nsp"
                                  << "Monster Hunter Generations Ultimate" << "0100770008DD8800" << Kind::Update;
    QTest::newRow("scene base") << "Super.Mario.Odyssey.0100000000010000.v0.nsp" << "Super Mario Odyssey"
                                << "0100000000010000" << Kind::Game;
    QTest::newRow("scene without id") << "Celeste.nsp" << "Celeste" << "" << Kind::Game;
    QTest::newRow("bare id with spaces") << "Hades 0100535012974000 v0.nsp" << "Hades" << "0100535012974000"
                                         << Kind::Game;
    QTest::newRow("bare hex that isn't an id") << "Game deadbeefdeadbeef.nsp" << "Game deadbeefdeadbeef" << ""
                                               << Kind::Game;
    QTest::newRow("version word kept without an id") << "Portal v2.nsp" << "Portal v2" << "" << Kind::Game;

    // 3DS dumps (No-Intro style)
    QTest::newRow("regions and languages") << "Pokémon Ultra Sun (USA) (En,Ja,Fr,De,Es,It) (Rev 1).3ds"
                                           << "Pokémon Ultra Sun" << "" << Kind::Game;
    QTest::newRow("no-intro dash") << "Kirby - Planet Robobot (Europe) (En,Fr,De,Es,It,Nl).3ds"
                                   << "Kirby: Planet Robobot" << "" << Kind::Game;
    QTest::newRow("3ds title id is a game") << "Pokemon Y [0004000000055E00].cci"
                                            << "Pokemon Y" << "0004000000055E00" << Kind::Game;
    QTest::newRow("decomposed accent") << QString::fromUtf8("Pokémon X (USA).3ds")
                                       << "Pokémon X" << "" << Kind::Game;
    QTest::newRow("dump tag") << "Kid Icarus - Uprising -decrypted.3ds" << "Kid Icarus: Uprising" << ""
                              << Kind::Game;
    QTest::newRow("spaced dump tag") << "Kid Icarus - Uprising - Decrypted (USA).cia" << "Kid Icarus: Uprising"
                                     << "" << Kind::Game;
    QTest::newRow("language tags") << "Luigi's Mansion Multi5 Decrypted.3ds" << "Luigi's Mansion" << ""
                                   << Kind::Game;
    QTest::newRow("language list") << "Fantasy Life En,Fr,De.3ds" << "Fantasy Life" << "" << Kind::Game;
    QTest::newRow("language plus list") << "Fantasy Life EN+FR.3ds" << "Fantasy Life" << "" << Kind::Game;
    QTest::newRow("region words") << "Fantasy Life USA.3ds" << "Fantasy Life" << "" << Kind::Game;
    QTest::newRow("single language code kept") << "Pac-Man Go.3ds" << "Pac-Man Go" << "" << Kind::Game;
    QTest::newRow("multi word mid-title") << "Multi5 Heroes.3ds" << "Multi5 Heroes" << "" << Kind::Game;
    QTest::newRow("article last") << "Legend of Zelda, The - Tri Force Heroes (USA).3ds"
                                  << "The Legend of Zelda: Tri Force Heroes" << "" << Kind::Game;
    QTest::newRow("article last at the end") << "Legend of Zelda - TriForce Heroes, The Multi5 Decrypted.3ds"
                                             << "The Legend of Zelda: TriForce Heroes" << "" << Kind::Game;
    QTest::newRow("article a") << "Hat in Time, A.nsp" << "A Hat in Time" << "" << Kind::Game;
    QTest::newRow("comma that isn't an article") << "Hello, Kitty.3ds" << "Hello, Kitty" << "" << Kind::Game;
    QTest::newRow("only the first dash") << "Mario & Luigi - Superstar Saga - Bowser's Minions.3ds"
                                         << "Mario & Luigi: Superstar Saga - Bowser's Minions" << "" << Kind::Game;
    QTest::newRow("dash without spaces") << "Spider-Man.3ds" << "Spider-Man" << "" << Kind::Game;
    QTest::newRow("release number without a platform") << "0699 - Professor Layton.3ds"
                                                       << "0699: Professor Layton" << "" << Kind::Game;
    QTest::newRow("dump tag word mid-title") << "Decrypted Secrets.3ds" << "Decrypted Secrets" << ""
                                             << Kind::Game;
    QTest::newRow("unbalanced group") << "Some Game (USA.3ds" << "Some Game (USA" << "" << Kind::Game;
    QTest::newRow("dots in name") << "Ys VIII. Lacrimosa of Dana.xci" << "Ys VIII. Lacrimosa of Dana" << ""
                                  << Kind::Game;
}

void RomScanTest::parse()
{
    QFETCH(QString, fileName);
    QFETCH(QString, title);
    QFETCH(QString, titleId);
    QFETCH(Kind, kind);

    const RomName::Info info = RomName::parse(fileName);
    QCOMPARE(info.title, title);
    QCOMPARE(info.titleId, titleId);
    QCOMPARE(info.kind, kind);
}

void RomScanTest::parseOnPlatform_data()
{
    QTest::addColumn<QString>("platform");
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<QString>("title");

    QTest::newRow("3ds release number")
        << "3ds" << "0699 - Professor Layton vs Phoenix Wright - Ace attorney.3ds"
        << "Professor Layton vs Phoenix Wright: Ace attorney";
    QTest::newRow("ds release number") << "nds" << "0123 - Pokemon Black.nds" << "Pokemon Black";
    QTest::newRow("3ds triforce") << "3ds" << "Legend of Zelda - TriForce Heroes, The Multi5 Decrypted.3ds"
                                  << "The Legend of Zelda: TriForce Heroes";
    QTest::newRow("number above the sets' range") << "3ds" << "4096 - Some Game.3ds" << "4096: Some Game";
    QTest::newRow("number is the title") << "3ds" << "1942.3ds" << "1942";
    QTest::newRow("three digits") << "3ds" << "007 - Nightfire.3ds" << "007: Nightfire";
    QTest::newRow("other platform keeps it") << "switch" << "2064 - Read Only Memories.nsp"
                                             << "2064: Read Only Memories";
}

void RomScanTest::parseOnPlatform()
{
    QFETCH(QString, platform);
    QFETCH(QString, fileName);
    QFETCH(QString, title);
    QCOMPARE(RomName::parse(fileName, platform).title, title);
}

void RomScanTest::fixCase_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("fixed");

    QTest::newRow("all caps") << "MONSTER HUNTER RISE" << "Monster Hunter Rise";
    QTest::newRow("all caps scene dump") << RomName::cleanTitle("MONSTER.HUNTER.GENERATIONS.ULTIMATE.nsp")
                                         << "Monster Hunter Generations Ultimate";
    QTest::newRow("lowercase") << "the legend of zelda" << "The Legend Of Zelda";
    QTest::newRow("mixed left alone") << "The Legend of Zelda: Tears of the Kingdom"
                                      << "The Legend of Zelda: Tears of the Kingdom";
    QTest::newRow("mixed with caps word") << "FIFA 23 Legacy edition" << "FIFA 23 Legacy edition";
    QTest::newRow("roman numerals") << "FINAL FANTASY VII REMAKE" << "Final Fantasy VII Remake";
    QTest::newRow("lowercase roman numerals") << "final fantasy xiv: a realm reborn"
                                              << "Final Fantasy XIV: A Realm Reborn";
    QTest::newRow("roman i") << "I AM SETSUNA" << "I Am Setsuna";
    QTest::newRow("not numerals") << "MIX DID CIVIL" << "Mix Did Civil";
    QTest::newRow("hyphen") << "MARVEL'S SPIDER-MAN" << "Marvel's Spider-Man";
    QTest::newRow("colon without space") << "zelda:tears" << "Zelda:Tears";
    QTest::newRow("apostrophe") << "luigi's mansion 3" << "Luigi's Mansion 3";
    QTest::newRow("typographic apostrophe") << QString::fromUtf8("LUIGI’S MANSION") << QString::fromUtf8("Luigi’s Mansion");
    QTest::newRow("accents") << QString::fromUtf8("POKÉMON ÉCLAT") << QString::fromUtf8("Pokémon Éclat");
    QTest::newRow("lowercase accents") << QString::fromUtf8("él pokémon") << QString::fromUtf8("Él Pokémon");
    QTest::newRow("digit words kept") << "SUPER MARIO 3D WORLD" << "Super Mario 3D World";
    QTest::newRow("no letters") << "1942" << "1942";
    QTest::newRow("empty") << "" << "";
}

void RomScanTest::fixCase()
{
    QFETCH(QString, title);
    QFETCH(QString, fixed);
    QCOMPARE(RomName::fixCase(title), fixed);
}

void RomScanTest::kindOf_data()
{
    QTest::addColumn<QString>("titleId");
    QTest::addColumn<Kind>("kind");

    QTest::newRow("base") << "0100152000022000" << Kind::Game;
    QTest::newRow("update") << "0100152000022800" << Kind::Update;
    QTest::newRow("dlc") << "0100152000023001" << Kind::Dlc;
    QTest::newRow("dlc high index") << "010015200002307F" << Kind::Dlc;
    QTest::newRow("dlc ending in 000") << "0100152000023000" << Kind::Dlc;
    QTest::newRow("3ds base") << "0004000000055D00" << Kind::Game;
    QTest::newRow("3ds update") << "0004000E00055D00" << Kind::Game; // only Switch ids are classified
    QTest::newRow("none") << "" << Kind::Game;
}

void RomScanTest::kindOf()
{
    QFETCH(QString, titleId);
    QFETCH(Kind, kind);
    QCOMPARE(RomName::kindOf(titleId), kind);
}

namespace {

RomEntry entry(const QString &path, const QString &id, const QString &title, const QString &titleId = {},
               qint64 size = 0)
{
    return {path, id, title, titleId, size};
}

// What a scan writes for a file it named from the file name.
RomEntry named(const QString &path, const QString &id, const QString &title, const QString &titleId = {})
{
    RomEntry e = entry(path, id, title, titleId);
    e.titleSource = QStringLiteral("filename");
    return e;
}

// A file of `size` bytes.
bool touch(const QString &path, qint64 size = 0)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(QByteArray(size, 'x')) == size;
}

bool anyContains(const QStringList &list, const QString &needle)
{
    return std::any_of(list.cbegin(), list.cend(), [&](const QString &s) { return s.contains(needle); });
}

QList<EmulatorDef> presets()
{
    QStringList warnings;
    return Emulators::merge(Emulators::presets(), {}, &warnings);
}

Platform switchPlatform(const QStringList &folders)
{
    return {"switch", "Switch", "switch", {"ryubing"}, folders, 7};
}

} // namespace

void RomScanTest::indexAddsNewFiles()
{
    QSet<QString> taken = {"switch-tetris"};
    const RomIndexUpdate u = updateRomIndex(
        "switch", {}, {"Tetris.nro", "Homebrew/Tetris.nro", "Metroid Dread [010093801237C000][v0].nsp"}, &taken);
    QVERIFY(u.changed);
    QCOMPARE(u.added, 3);
    QCOMPARE(u.addedIds, (QStringList{"switch-tetris-2", "switch-metroid-dread", "switch-tetris-3"}));
    // Sorted by path, so ids are handed out the same way every time.
    QCOMPARE(u.entries,
             (QList<RomEntry>{named("Homebrew/Tetris.nro", "switch-tetris-2", "Tetris"),
                              named("Metroid Dread [010093801237C000][v0].nsp", "switch-metroid-dread", "Metroid Dread",
                                    "010093801237C000"),
                              named("Tetris.nro", "switch-tetris-3", "Tetris")}));
    QVERIFY(taken.contains("switch-tetris-3"));
}

void RomScanTest::indexSkipsUpdatesAndDlc()
{
    QSet<QString> taken;
    const RomIndexUpdate u = updateRomIndex("switch", {},
                                            {"Mario Kart 8 Deluxe [0100152000022800][v196608].nsp",
                                             "Mario Kart 8 Deluxe - Booster Course Pass [0100152000023001][v0].nsp",
                                             "Mario Kart 8 Deluxe - Booster Course Pass [0100152000023002][v0].nsp"},
                                            &taken);
    QVERIFY(!u.changed);
    QVERIFY(u.entries.isEmpty());
    QCOMPARE(u.updates, 1);
    QCOMPARE(u.dlc, 2);
}

void RomScanTest::indexSkipsFolderUpdates()
{
    // shadPS4 finds a game's update next to it, in <game>-UPDATE or <game>-patch.
    const QSet<QString> files = {"eboot.bin"};
    const QList<RomEntry> index = {entry("Bloodborne/CUSA00900-patch/eboot.bin", "ps4-bloodborne", "Bloodborne")};
    QSet<QString> taken = {"ps4-bloodborne"};
    const RomIndexUpdate u = updateRomIndex("ps4", index,
                                            {"Bloodborne/CUSA00900/eboot.bin", "Bloodborne/CUSA00900-patch/eboot.bin",
                                             "Bloodborne/CUSA00900-UPDATE/EBOOT.BIN"},
                                            &taken, files);
    QVERIFY(u.changed);
    QCOMPARE(u.dropped, 1);
    QCOMPARE(u.updates, 1); // the -patch one was already indexed
    QCOMPARE(u.entries.size(), 1);
    QCOMPARE(u.entries.first().path, QStringLiteral("Bloodborne/CUSA00900/eboot.bin"));

    // Only folder games: a ROM file in such a folder is still a game.
    const RomIndexUpdate roms = updateRomIndex("ps4", {}, {"Tetris-patch/Tetris.nro"}, &taken, files);
    QCOMPARE(roms.added, 1);
}

void RomScanTest::indexFixesCaseOfNewEntries()
{
    // Only new entries: an existing all-caps title is left as the index has it.
    const QList<RomEntry> index = {entry("METROID DREAD.nsp", "switch-metroid-dread", "METROID DREAD")};
    QSet<QString> taken = {"switch-metroid-dread"};
    const RomIndexUpdate u =
        updateRomIndex("switch", index, {"METROID DREAD.nsp", "SUPER.MARIO.ODYSSEY.nsp"}, &taken);
    QCOMPARE(u.entries, (QList<RomEntry>{entry("METROID DREAD.nsp", "switch-metroid-dread", "METROID DREAD"),
                                         named("SUPER.MARIO.ODYSSEY.nsp", "switch-super-mario-odyssey",
                                               "Super Mario Odyssey")}));

    // Folder games too.
    const RomIndexUpdate folders = updateRomIndex("ps4", {}, {"BLOODBORNE/eboot.bin"}, &taken, {"eboot.bin"});
    QCOMPARE(folders.entries.size(), 1);
    QCOMPARE(folders.entries.first().title, QStringLiteral("Bloodborne"));
}

void RomScanTest::indexAsksAboutDlcWithoutId()
{
    const QStringList unsure = {"DLC Quest.nsp", "Pokemon Legends ZA 1.0.1 Megadimension DLC.nsp",
                                "Zelda + DLC.xci"};
    const QStringList found = unsure + QStringList{"Bundle DLC.nsp", "Said Before DLC.nsp", "Ticket Only.nsp"};
    const QHash<QString, RomInfo> fromFiles = {{"Ticket Only.nsp", {.titleId = "0100152000023001"}},
                                               {"Bundle DLC.nsp", {.titleId = "0100152000022000"}}};
    QSet<QString> taken;
    const RomIndexUpdate u =
        updateRomIndex("switch", {}, found, &taken, {}, {}, fromFiles, {"Said Before DLC.nsp"});
    QCOMPARE(u.dlc, 2);
    QCOMPARE(u.added, 1);
    QCOMPARE(u.entries.first().path, QStringLiteral("Bundle DLC.nsp"));
    QStringList asked;
    for (const RomEntry &e : u.unsure)
        asked << e.path;
    QCOMPARE(asked, unsure);

    // A file the user removed from the library is skipped, and not asked about.
    QSet<QString> takenIgnored;
    const RomIndexUpdate skipped = updateRomIndex("switch", {}, {"Gone.nsp", "Kept.nsp"}, &takenIgnored, {}, {}, {}, {}, {"Gone.nsp"});
    QCOMPARE(skipped.ignored, 1);
    QCOMPARE(skipped.added, 1);
    QCOMPARE(skipped.entries.first().path, QStringLiteral("Kept.nsp"));

    QVERIFY(RomName::looksLikeDlc("Megadimension DLC [v0].nsp"));
    QVERIFY(!RomName::looksLikeDlc("Zelda + DLC.xci"));
    QVERIFY(!RomName::looksLikeDlc("DLC Quest.nsp"));

    // Only Switch files are asked about.
    QCOMPARE(updateRomIndex("3ds", {}, {"Some DLC.cia"}, &taken).added, 1);
}

void RomScanTest::indexKeepsExistingEntries()
{
    // A hand-fixed title and a missing file stay as they are; nothing to write.
    const QList<RomEntry> index = {entry("mk8.xci", "switch-mario-kart-8-deluxe", "Mario Kart 8 Deluxe (my copy)"),
                                   entry("gone.nsp", "switch-gone", "Gone")};
    QSet<QString> taken = {"switch-mario-kart-8-deluxe", "switch-gone"};
    const RomIndexUpdate u = updateRomIndex("switch", index, {"mk8.xci"}, &taken);
    QVERIFY(!u.changed);
    QCOMPARE(u.entries, index);
}

void RomScanTest::indexMatchesRenamesByTitleId()
{
    const QList<RomEntry> index = {entry("Metroid Dread [010093801237C000][v0].nsp", "switch-metroid-dread",
                                         "Metroid Dread", "010093801237C000")};
    QSet<QString> taken = {"switch-metroid-dread"};
    const RomIndexUpdate u =
        updateRomIndex("switch", index, {"Nintendo/Metroid_Dread_[010093801237c000].xci"}, &taken);
    QVERIFY(u.changed);
    QCOMPARE(u.renamed, 1);
    QCOMPARE(u.added, 0);
    QCOMPARE(u.entries, (QList<RomEntry>{entry("Nintendo/Metroid_Dread_[010093801237c000].xci",
                                               "switch-metroid-dread", "Metroid Dread", "010093801237C000")}));

    // While the old file is still there, a second copy is a new game.
    const RomIndexUpdate both = updateRomIndex(
        "switch", index, {"Metroid Dread [010093801237C000][v0].nsp", "Copy [010093801237C000].nsp"}, &taken);
    QCOMPARE(both.renamed, 0);
    QCOMPARE(both.added, 1);
    QCOMPARE(both.entries.last().id, QStringLiteral("switch-copy"));
}

void RomScanTest::indexMatchesRenamesByTitle()
{
    // Only the tags changed, and the file moved into a subfolder.
    const QList<RomEntry> index = {entry("Zelda (USA).z64", "n64-zelda", "Zelda", {}, 100)};
    QSet<QString> taken = {"n64-zelda"};
    const RomIndexUpdate u = updateRomIndex("n64", index, {"Nintendo/zelda (USA) [!].z64"}, &taken, {},
                                            {{"Nintendo/zelda (USA) [!].z64", 200}});
    QVERIFY(u.changed);
    QCOMPARE(u.renamed, 1);
    QCOMPARE(u.added, 0);
    QCOMPARE(u.entries, (QList<RomEntry>{entry("Nintendo/zelda (USA) [!].z64", "n64-zelda", "Zelda", {}, 200)}));

    // Two new files with that title: no guess.
    const RomIndexUpdate two = updateRomIndex("n64", index, {"Zelda (Europe).z64", "Zelda (Japan).z64"}, &taken);
    QCOMPARE(two.renamed, 0);
    QCOMPARE(two.added, 2);
    QCOMPARE(two.entries.first(), index.first());

    // Folder games by their folder.
    const QSet<QString> files = {"eboot.bin"};
    const QList<RomEntry> ps4 = {entry("Bloodborne/eboot.bin", "ps4-bloodborne", "Bloodborne")};
    const RomIndexUpdate folder = updateRomIndex("ps4", ps4, {"Bloodborne [CUSA00900]/eboot.bin"}, &taken, files);
    QCOMPARE(folder.renamed, 1);
    QCOMPARE(folder.entries.first().path, QStringLiteral("Bloodborne [CUSA00900]/eboot.bin"));
}

void RomScanTest::indexMatchesRenamesWithOldTitle()
{
    // Scanned before the cleanup rules: the entry keeps its old title, but a renamed file is
    // matched on what its path cleans to, so it is still the same game.
    const QList<RomEntry> index = {entry("0699 - Professor Layton.3ds", "3ds-0699-professor-layton",
                                         "0699 - Professor Layton", {}, 100)};
    QSet<QString> taken = {"3ds-0699-professor-layton"};
    const RomIndexUpdate u = updateRomIndex("3ds", index, {"Layton/0699 - Professor Layton (USA).3ds"}, &taken, {},
                                            {{"Layton/0699 - Professor Layton (USA).3ds", 200}});
    QCOMPARE(u.renamed, 1);
    QCOMPARE(u.added, 0);
    QCOMPARE(u.entries.first().id, QStringLiteral("3ds-0699-professor-layton"));
    QCOMPARE(u.entries.first().title, QStringLiteral("0699 - Professor Layton"));
}

void RomScanTest::indexMatchesRenamesBySize()
{
    const QList<RomEntry> index = {
        entry("Monster Hunter 4 Ultimate Decrypted.3ds", "3ds-monster-hunter-4-ultimate-decrypted",
              "Monster Hunter 4 Ultimate Decrypted", {}, 4096),
        entry("Other.3ds", "3ds-other", "Other", {}, 999)};
    QSet<QString> taken = {"3ds-monster-hunter-4-ultimate-decrypted", "3ds-other"};
    const RomIndexUpdate u = updateRomIndex("3ds", index, {"Monster Hunter 4 Ultimate.3ds", "Other.3ds"}, &taken, {},
                                            {{"Monster Hunter 4 Ultimate.3ds", 4096}, {"Other.3ds", 999}});
    QVERIFY(u.changed);
    QCOMPARE(u.renamed, 1);
    QCOMPARE(u.added, 0);
    QCOMPARE(u.entries.first(), entry("Monster Hunter 4 Ultimate.3ds", "3ds-monster-hunter-4-ultimate-decrypted",
                                      "Monster Hunter 4 Ultimate Decrypted", {}, 4096));

    // Another extension, two new files of that size, or an entry without a size: no guess.
    const auto renamed = [&](const QStringList &found, const QHash<QString, qint64> &sizes,
                             const QList<RomEntry> &from = {}) {
        return updateRomIndex("3ds", from.isEmpty() ? index : from, found, &taken, {}, sizes).renamed;
    };
    QCOMPARE(renamed({"MH4U.cia"}, {{"MH4U.cia", 4096}}), 0);
    QCOMPARE(renamed({"A.3ds", "B.3ds"}, {{"A.3ds", 4096}, {"B.3ds", 4096}}), 0);
    QCOMPARE(renamed({"MH4U.3ds"}, {{"MH4U.3ds", 4096}}, {entry("MH.3ds", "3ds-mh", "MH")}), 0);
    // Two gone entries of that size.
    QCOMPARE(renamed({"MH4U.3ds"}, {{"MH4U.3ds", 4096}},
                     {entry("A.3ds", "3ds-a", "A", {}, 4096), entry("B.3ds", "3ds-b", "B", {}, 4096)}),
             0);

    // Different title IDs are different games, whatever their size.
    const QList<RomEntry> switchIndex = {entry("A [0100000000010000].nsp", "switch-a", "A", "0100000000010000", 50)};
    QCOMPARE(updateRomIndex("switch", switchIndex, {"B [0100000000020000].nsp"}, &taken, {},
                            {{"B [0100000000020000].nsp", 50}})
                 .renamed,
             0);
}

void RomScanTest::indexUpdatesSizes()
{
    const QList<RomEntry> index = {entry("a.nsp", "switch-a", "A", {}, 10), entry("gone.nsp", "switch-gone", "Gone", {}, 20)};
    QSet<QString> taken = {"switch-a", "switch-gone"};
    const RomIndexUpdate same = updateRomIndex("switch", index, {"a.nsp"}, &taken, {}, {{"a.nsp", 10}});
    QVERIFY(!same.changed);
    const RomIndexUpdate grown = updateRomIndex("switch", index, {"a.nsp"}, &taken, {}, {{"a.nsp", 11}});
    QVERIFY(grown.changed);
    QCOMPARE(grown.entries, (QList<RomEntry>{entry("a.nsp", "switch-a", "A", {}, 11), index.last()}));
}

void RomScanTest::scanFolders()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    QVERIFY(touch(data + "/roms/switch/Metroid Dread [010093801237C000][v0].nsp"));
    QVERIFY(touch(data + "/roms/switch/Sub/Pikmin 4 [0100B7C00933A000][v0].NSP")); // extension case
    QVERIFY(touch(data + "/roms/switch/readme.txt"));
    QVERIFY(touch(data + "/roms/switch/.hidden.nsp"));
    QVERIFY(touch(data + "/roms/switch/.trash/Old [0100000000010000].nsp"));
    QVERIFY(touch(dir.filePath("home/more/Metroid Dread [010093801237C000][v0].nsp"))); // same path, 2nd folder
    QVERIFY(touch(dir.filePath("home/more/Tetris.nro")));

    const Platform platform = switchPlatform({"roms/switch", "~/more", "/nonexistent/games", "roms/switch/"});
    const QList<RomEntry> index = {entry("Mario Tennis Aces.nsp", "switch-mario-tennis-aces", "Mario Tennis Aces")};
    const RomScanResult r = scanRomFolders({platform}, presets(), {{"switch", index}}, {"switch-mario-tennis-aces"},
                                           data, dir.filePath("home"));

    const QHash<QString, QString> files = r.files.value("switch");
    QCOMPARE(files.size(), 3);
    QCOMPARE(files.value("Metroid Dread [010093801237C000][v0].nsp"), data + "/roms/switch"); // first folder wins
    QCOMPARE(files.value("Sub/Pikmin 4 [0100B7C00933A000][v0].NSP"), data + "/roms/switch");
    QCOMPARE(files.value("Tetris.nro"), dir.filePath("home/more"));

    const QList<RomEntry> written = r.indexes.value("switch");
    QCOMPARE(written.size(), 4);
    QCOMPARE(written.first(), index.first()); // missing, but kept

    QVERIFY(anyContains(r.warnings, "library/platforms.toml:7: ROM folder /nonexistent/games not found; its games "
                                    "show as \"ROM not found\""));
    QVERIFY(anyContains(r.warnings, "library/platforms.toml:7: ROM folder roms/switch/ is listed twice"));
    QVERIFY(anyContains(r.warnings, "Metroid Dread [010093801237C000][v0].nsp is in two ROM folders of Switch"));
    QCOMPARE(r.warnings.size(), 3);
    QCOMPARE(r.missingFolders.value("switch"), QStringList{"/nonexistent/games"});
    QCOMPARE(r.log, QStringList{"switch: 3 files in 2 folders, 3 new, 0 renamed, 1 not found"});
}

void RomScanTest::scanSkipsClaimedFiles()
{
    // A file a game file's `rom` already has isn't indexed again.
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    QVERIFY(touch(data + "/roms/switch/Celeste.nsp"));
    QVERIFY(touch(data + "/roms/switch/Tetris.nro"));
    const RomScanResult r = scanRomFolders({switchPlatform({"roms/switch"})}, presets(), {}, {}, data,
                                           dir.filePath("home"), {data + "/roms/switch/Celeste.nsp"});
    QCOMPARE(r.files.value("switch").keys(), QStringList{"Tetris.nro"});
    QCOMPARE(r.indexes.value("switch"), (QList<RomEntry>{named("Tetris.nro", "switch-tetris", "Tetris")}));
}

namespace {
EmulatorDef twinEmulator()
{
    EmulatorDef twin;
    twin.id = QStringLiteral("twin");
    twin.extensions = {QStringLiteral("sms"), QStringLiteral("gg"), QStringLiteral("md")};
    twin.platformExtensions = {{QStringLiteral("sms"), {QStringLiteral("sms")}},
                               {QStringLiteral("gamegear"), {QStringLiteral("gg")}}};
    return twin;
}
}

void RomScanTest::scanTakesPlatformExtensions()
{
    QTemporaryDir dir;
    QVERIFY(touch(dir.filePath("both/Alex Kidd.sms")));
    QVERIFY(touch(dir.filePath("both/Sonic.gg")));
    QVERIFY(touch(dir.filePath("both/Streets.md")));

    Platform sms{"sms", "Master System", "", {"twin"}, {dir.filePath("both")}, 1};
    Platform gamegear{"gamegear", "Game Gear", "", {"twin"}, {dir.filePath("both")}, 2};
    // Not in platform_extensions: takes extensions, all of them.
    Platform other{"other", "Other", "", {"twin"}, {dir.filePath("both")}, 3};

    const RomScanResult r = scanRomFolders({sms, gamegear, other}, {twinEmulator()}, {}, {}, dir.path(), dir.path());
    QCOMPARE(r.files.value("sms").keys(), QStringList{"Alex Kidd.sms"});
    QCOMPARE(r.files.value("gamegear").keys(), QStringList{"Sonic.gg"});
    QCOMPARE(r.files.value("other").size(), 3);
}

void RomScanTest::inspectPickUsesPlatformExtensions()
{
    const QList<Platform> all = {{"sms", "Master System", "", {"twin"}, {}, 1}, {"gamegear", "Game Gear", "", {"twin"}, {}, 2}};
    QCOMPARE(inspectRomPick("/dl/Sonic.gg", all, {twinEmulator()}).platforms, QStringList{"gamegear"});
    QCOMPARE(inspectRomPick("/dl/Alex Kidd.SMS", all, {twinEmulator()}).platforms, QStringList{"sms"});
    QVERIFY(inspectRomPick("/dl/Streets.md", all, {twinEmulator()}).platforms.isEmpty());
}

void RomScanTest::inspectPick_data()
{
    QTest::addColumn<QString>("path");
    QTest::addColumn<QStringList>("platforms");
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("problem");

    QTest::newRow("one platform") << "/dl/SUPER MARIO ODYSSEY [0100000000010000][v0].nsp" << QStringList{"switch"}
                                  << "Super Mario Odyssey" << "";
    QTest::newRow("extension case") << "/dl/Pokemon Y.3DS" << QStringList{"3ds"} << "Pokemon Y" << "";
    // In rail order, as the platforms are given.
    QTest::newRow("several") << "/dl/Ico (USA).iso" << QStringList{"psp", "ps2", "gamecube"} << "Ico" << "";
    QTest::newRow("none") << "/dl/readme.txt" << QStringList{} << "Readme" << "";
    QTest::newRow("no extension") << "/dl/Makefile" << QStringList{} << "Makefile" << "";
    QTest::newRow("update") << "/dl/Mario Kart 8 Deluxe [0100152000022800][v196608].nsp" << QStringList{"switch"}
                            << "Mario Kart 8 Deluxe"
                            << "This is an update for Mario Kart 8 Deluxe; install it in the emulator";
    QTest::newRow("dlc") << "/dl/Mario Kart 8 Deluxe - Booster Course Pass [0100152000023001][v0].nsp"
                         << QStringList{"switch"} << "Mario Kart 8 Deluxe: Booster Course Pass"
                         << "This is DLC for Mario Kart 8 Deluxe: Booster Course Pass; install it in the emulator";
    QTest::newRow("maybe dlc") << "/dl/Megadimension DLC.nsp" << QStringList{"switch"} << "Megadimension DLC"
                                 << "";
    // Folder games: named after the folder above the dump's layout and serials.
    QTest::newRow("ps4") << "/games/BLOODBORNE/CUSA00900/eboot.bin" << QStringList{"ps3", "ps4"} << "Bloodborne"
                         << "";
    QTest::newRow("ps4 update") << "/games/Bloodborne/CUSA00900-UPDATE/eboot.bin" << QStringList{"ps3", "ps4"}
                                << "Bloodborne" << "This is an update for Bloodborne; install it in the emulator";
    QTest::newRow("ps3") << "/games/Demon's Souls [BLUS30443]/PS3_GAME/USRDIR/EBOOT.BIN" << QStringList{"ps3", "ps4"}
                         << "Demon's Souls" << "";
}

void RomScanTest::inspectPick()
{
    QFETCH(QString, path);
    QFETCH(QStringList, platforms);
    QFETCH(QString, title);
    QFETCH(QString, problem);

    const QList<Platform> all = {{"switch", "Switch", "", {"ryubing"}, {}, 1}, {"3ds", "3DS", "", {"azahar"}, {}, 2},
                                 {"psp", "PSP", "", {"ppsspp"}, {}, 3},     {"ps2", "PS2", "", {"pcsx2"}, {}, 4},
                                 {"gamecube", "GameCube", "", {"dolphin"}, {}, 5},
                                 {"ps3", "PS3", "", {"rpcs3"}, {}, 6},      {"ps4", "PS4", "", {"shadps4"}, {}, 7},
                                 {"steam", "Steam", "", {}, {}, 8},         {"odd", "Odd", "", {"unknown"}, {}, 9}};
    const RomPick pick = inspectRomPick(path, all, presets());
    QCOMPARE(pick.platforms, platforms);
    QCOMPARE(pick.info.title, title);
    QCOMPARE(pick.problem, problem);
}

void RomScanTest::scanFolderGames()
{
    QTemporaryDir dir;
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls [BLUS30443]/PS3_GAME/USRDIR/EBOOT.BIN")));
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls [BLUS30443]/PS3_GAME/USRDIR/data.bin")));
    QVERIFY(touch(dir.filePath("ps3/God of War III/PS3_GAME/USRDIR/EBOOT.BIN")));

    EmulatorDef rpcs3;
    rpcs3.id = QStringLiteral("rpcs3");
    rpcs3.files = {QStringLiteral("eboot.bin")};
    Platform ps3;
    ps3.id = QStringLiteral("ps3");
    ps3.name = QStringLiteral("PS3");
    ps3.emulators = {QStringLiteral("rpcs3")};
    ps3.romFolders = {dir.filePath("ps3")};

    const RomScanResult r = scanRomFolders({ps3}, {rpcs3}, {}, {}, dir.path(), dir.path());
    QCOMPARE(r.files.value("ps3").size(), 2); // not data.bin
    const QList<RomEntry> written = r.indexes.value("ps3");
    QCOMPARE(written.size(), 2);
    QCOMPARE(written.at(0).path, QStringLiteral("Demon's Souls [BLUS30443]/PS3_GAME/USRDIR/EBOOT.BIN"));
    QCOMPARE(written.at(0).title, QStringLiteral("Demon's Souls"));
    QCOMPARE(written.at(0).id, QStringLiteral("ps3-demon-s-souls"));
    QCOMPARE(written.at(1).title, QStringLiteral("God of War III"));
}

void RomScanTest::scanWiiUFolders()
{
    QTemporaryDir dir;
    const auto write = [&](const QString &path, const QByteArray &bytes) {
        if (!touch(dir.filePath(path)))
            return false;
        QFile file(dir.filePath(path));
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    const auto meta = [](const char *id, const char *name) {
        return QByteArray("<menu><title_id>") + id + "</title_id><longname_en>" + name + "</longname_en></menu>";
    };
    QVERIFY(touch(dir.filePath("wiiu/WW [BCZE01]/code/helper.rpx")));
    QVERIFY(touch(dir.filePath("wiiu/WW [BCZE01]/code/cking.rpx")));
    QVERIFY(write("wiiu/WW [BCZE01]/code/cos.xml", "<app><argstr>cking.rpx -x</argstr></app>"));
    QVERIFY(write("wiiu/WW [BCZE01]/meta/meta.xml", meta("0005000010143500", "Zelda\nThe Wind Waker HD")));
    QVERIFY(touch(dir.filePath("wiiu/WW update/code/cking.rpx")));
    QVERIFY(write("wiiu/WW update/meta/meta.xml", meta("0005000E10143500", "The Wind Waker HD")));
    QVERIFY(touch(dir.filePath("wiiu/Sorted/Pikmin 3/code/pikmin.rpx")));
    QVERIFY(touch(dir.filePath("wiiu/homebrew.rpx")));

    EmulatorDef cemu;
    cemu.id = QStringLiteral("cemu");
    cemu.files = {QStringLiteral("code/*.rpx")};
    Platform wiiu;
    wiiu.id = QStringLiteral("wiiu");
    wiiu.name = QStringLiteral("Wii U");
    wiiu.emulators = {QStringLiteral("cemu")};
    wiiu.romFolders = {dir.filePath("wiiu")};

    const QList<RomEntry> written = scanRomFolders({wiiu}, {cemu}, {}, {}, dir.path(), dir.path()).indexes.value("wiiu");
    QCOMPARE(written.size(), 2);
    QCOMPARE(written.at(0).path, QStringLiteral("Sorted/Pikmin 3/code/pikmin.rpx"));
    QCOMPARE(written.at(0).title, QStringLiteral("Pikmin 3"));
    QCOMPARE(written.at(1).path, QStringLiteral("WW [BCZE01]/code/cking.rpx"));
    QCOMPARE(written.at(1).title, QStringLiteral("Zelda: The Wind Waker HD"));
    QCOMPARE(written.at(1).titleId, QStringLiteral("0005000010143500"));
}

void RomScanTest::indexNamesNewFilesFromTheirContents()
{
    QSet<QString> taken;
    const QHash<QString, RomInfo> inside = {
        {"0699 - Professor Layton.3ds", {"PROFESSOR LAYTON VS. PHOENIX WRIGHT: ACE ATTORNEY", "0004000000123400"}}};
    const RomIndexUpdate u = updateRomIndex("3ds", {}, {"0699 - Professor Layton.3ds", "Other.3ds"}, &taken, {}, {}, inside);
    QCOMPARE(u.added, 2);
    QCOMPARE(u.named, 1);
    QCOMPARE(u.entries.at(0).path, QStringLiteral("0699 - Professor Layton.3ds"));
    QCOMPARE(u.entries.at(0).title, QStringLiteral("Professor Layton Vs. Phoenix Wright: Ace Attorney"));
    QCOMPARE(u.entries.at(0).titleId, QStringLiteral("0004000000123400"));
    QCOMPARE(u.entries.at(0).titleSource, QStringLiteral("file"));
    QCOMPARE(u.entries.at(1).title, QStringLiteral("Other"));
    QCOMPARE(u.entries.at(1).titleSource, QStringLiteral("filename"));

    // The file name's own title ID wins, and a renamed file still finds its entry by title.
    const QList<RomEntry> index = {entry("Old name.3ds", "3ds-game", "Game", "0004000000AAAAAA")};
    const RomIndexUpdate renamed = updateRomIndex("3ds", index, {"New name.3ds"}, &taken, {}, {},
                                                  {{"New name.3ds", {"Game", "0004000000AAAAAA"}}});
    QCOMPARE(renamed.renamed, 1);
    QCOMPARE(renamed.added, 0);
    QCOMPARE(renamed.entries.first().id, QStringLiteral("3ds-game"));
}

void RomScanTest::updateNamesReadsOnlyTheScannersTitles()
{
    QTemporaryDir dir;
    const auto writePbp = [&](const QString &name, const QByteArray &title) {
        QFile f(dir.filePath(name));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(RomBytes::pbp(RomBytes::sfo(title, "ULUS10336")));
    };
    writePbp("old.pbp", "Real Name");
    writePbp("edited.pbp", "Edited Real");
    writePbp("done.pbp", "Done Real");
    writePbp("same.pbp", "Same");
    QVERIFY(touch(dir.filePath("gone.pbp")));

    RomEntry done = entry("done.pbp", "psp-done", "Done", {}, 0);
    done.titleSource = QStringLiteral("file");
    const QList<RomEntry> index = {entry("old.pbp", "psp-old", "old"), entry("edited.pbp", "psp-edited", "edited"),
                                   done, entry("same.pbp", "psp-same", "Same"),
                                   entry("missing.pbp", "psp-missing", "missing"), entry("notrom.txt", "psp-txt", "txt")};
    const QHash<QString, QString> files = {{"old.pbp", dir.path()},  {"edited.pbp", dir.path()},
                                           {"done.pbp", dir.path()}, {"same.pbp", dir.path()},
                                           {"notrom.txt", dir.path()}};
    const Platform psp = {"psp", "PSP", {}, {"ppsspp"}, {dir.path()}, 3};

    const QList<RomNameJob> jobs = romNameJobs(psp, presets(), index, files, {"psp-edited"});
    QStringList paths;
    for (const RomNameJob &job : jobs)
        paths.append(job.path);
    QCOMPARE(paths, (QStringList{"old.pbp", "done.pbp", "same.pbp"}));

    const RomNamesUpdate update = applyRomNames(index, readRomNames("psp", jobs));
    QCOMPARE(update.renamed, 2);
    QVERIFY(update.changed);
    QCOMPARE(update.entries.at(0).title, QStringLiteral("Real Name"));
    QCOMPARE(update.entries.at(0).titleSource, QStringLiteral("file"));
    QCOMPARE(update.entries.at(0).titleId, QStringLiteral("ULUS10336"));
    QCOMPARE(update.entries.at(1), index.at(1));
    // Read from its file before, by an older reader: the file's name now wins again.
    QCOMPARE(update.entries.at(2).title, QStringLiteral("Done Real"));
    QCOMPARE(update.entries.at(3).title, QStringLiteral("Same"));
    QCOMPARE(update.entries.at(3).titleSource, QStringLiteral("file"));

    // The second time the same files are read, and nothing changes.
    const QList<RomNameJob> again = romNameJobs(psp, presets(), update.entries, files, {"psp-edited"});
    QCOMPARE(again.size(), 3);
    const RomNamesUpdate second = applyRomNames(update.entries, readRomNames("psp", again));
    QCOMPARE(second.renamed, 0);
    QVERIFY(!second.changed);
}

void RomScanTest::scanNamesNewGamesFromFilesOnce()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QString file = data + "/roms/psp/Some Game.pbp";
    const auto writePbp = [&](const QByteArray &title) {
        QDir().mkpath(QFileInfo(file).absolutePath());
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(RomBytes::pbp(RomBytes::sfo(title, "ULUS10336")));
    };
    writePbp("Crisis Core");

    const Platform psp = {"psp", "PSP", {}, {"ppsspp"}, {"roms/psp"}, 3};
    RomScanResult r = scanRomFolders({psp}, presets(), {}, {}, data, dir.filePath("home"));
    QCOMPARE(r.indexes.value("psp").size(), 1);
    QCOMPARE(r.indexes.value("psp").first().title, QStringLiteral("Crisis Core"));
    QCOMPARE(r.indexes.value("psp").first().titleId, QStringLiteral("ULUS10336"));
    QCOMPARE(r.indexes.value("psp").first().titleSource, QStringLiteral("file"));
    QVERIFY(anyContains(r.log, "psp: named 1 new game from their files"));

    // A file already in the index is never opened again, even when its contents change.
    writePbp("Other Title");
    const QMap<QString, QList<RomEntry>> index = {{"psp", r.indexes.value("psp")}};
    r = scanRomFolders({psp}, presets(), index, {}, data, dir.filePath("home"));
    QVERIFY(!r.indexes.contains("psp"));
    QVERIFY(!anyContains(r.log, "from their files"));
}

namespace {
QString crc32Of(const QByteArray &data)
{
    quint32 crc = 0xFFFFFFFFu;
    for (const char byte : data) {
        crc ^= quint8(byte);
        for (int k = 0; k < 8; ++k)
            crc = (crc & 1) ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
    }
    return QStringLiteral("%1").arg(~crc, 8, 16, QLatin1Char('0')).toUpper();
}

bool writeBytes(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size();
}
}

void RomScanTest::scanNamesNewGamesFromADatabase()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QByteArray gba = QByteArray("a gba rom's bytes");
    QVERIFY(writeBytes(data + "/roms/gba/emerald_usa.gba", gba));
    QVERIFY(writeBytes(data + "/roms/gba/unknown.gba", "other bytes"));
    // A Switch file whose name has no title ID: the ticket inside has it.
    QVERIFY(writeBytes(data + "/roms/switch/mkdeluxe.nsp", RomBytes::nsp({"0100152000022000" "0000000000000001.tik"})));
    QVERIFY(writeBytes(data + "/roms/switch/Tetris.nsp", "no header"));
    QVERIFY(writeBytes(dir.filePath("db/gba.tsv"), (crc32Of(gba) + "\tPokemon - Emerald Version (USA, Europe)\n").toUtf8()));
    QVERIFY(writeBytes(dir.filePath("db/switch.tsv"), "0100152000022000\tMario Kart 8 Deluxe\n"));

    int downloads = 0;
    RomDbOptions options{dir.filePath("db"), [&](const QString &, const QString &) {
                             ++downloads;
                             return false;
                         }};
    const Platform gbaP = {"gba", "GBA", {}, {"mgba"}, {"roms/gba"}, 3};
    const RomScanResult r = scanRomFolders({gbaP, switchPlatform({"roms/switch"})}, presets(), {}, {}, data,
                                           dir.filePath("home"), {}, options);
    QCOMPARE(downloads, 0);

    const QList<RomEntry> gbaIndex = r.indexes.value("gba");
    QCOMPARE(gbaIndex.size(), 2);
    QCOMPARE(gbaIndex.at(0).title, QStringLiteral("Pokemon: Emerald Version"));
    QCOMPARE(gbaIndex.at(0).titleSource, QStringLiteral("database"));
    QCOMPARE(gbaIndex.at(1).title, QStringLiteral("Unknown"));
    QCOMPARE(gbaIndex.at(1).titleSource, QStringLiteral("filename"));

    const QList<RomEntry> switchIndex = r.indexes.value("switch");
    QCOMPARE(switchIndex.at(0).path, QStringLiteral("Tetris.nsp"));
    QCOMPARE(switchIndex.at(0).titleSource, QStringLiteral("filename"));
    QCOMPARE(switchIndex.at(1).title, QStringLiteral("Mario Kart 8 Deluxe"));
    QCOMPARE(switchIndex.at(1).titleSource, QStringLiteral("database"));
    QCOMPARE(switchIndex.at(1).titleId, QStringLiteral("0100152000022000"));
    QVERIFY(anyContains(r.log, "gba: named 1 new game from a name database"));
    QVERIFY(!anyContains(r.log, "from their files"));
}

void RomScanTest::updateNamesUsesTheDatabase()
{
    QTemporaryDir dir;
    const QByteArray gba = QByteArray("a gba rom's bytes");
    QVERIFY(writeBytes(dir.filePath("emerald.gba"), gba));
    QVERIFY(writeBytes(dir.filePath("db/gba.tsv"), (crc32Of(gba) + "\tPokemon - Emerald Version (USA, Europe)\n").toUtf8()));

    const QList<RomEntry> index = {entry("emerald.gba", "gba-emerald", "emerald")};
    const Platform gbaP = {"gba", "GBA", {}, {"mgba"}, {dir.path()}, 3};
    const QList<RomNameJob> jobs = romNameJobs(gbaP, presets(), index, {{"emerald.gba", dir.path()}}, {});
    QCOMPARE(jobs.size(), 1);

    const RomNamesUpdate update = applyRomNames(index, readRomNames("gba", jobs, {dir.filePath("db"), {}}));
    QCOMPARE(update.renamed, 1);
    QCOMPARE(update.entries.first().title, QStringLiteral("Pokemon: Emerald Version"));
    QCOMPARE(update.entries.first().titleSource, QStringLiteral("database"));
    const QList<RomNameJob> again = romNameJobs(gbaP, presets(), update.entries, {{"emerald.gba", dir.path()}}, {});
    QVERIFY(!applyRomNames(update.entries, readRomNames("gba", again, {dir.filePath("db"), {}})).changed);
}

void RomScanTest::scanNamesRetroPlatformsFromTheirDatabases()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QString db = dir.filePath("db");
    const auto body = [](int seed) { return QByteArray(2048, char(seed)); };
    const QByteArray ines = QByteArray("NES\x1a\x01\x01\x00\x00", 8) + QByteArray(8, '\0');
    const QByteArray copier(512, '\x07');
    const auto list = [&](const QString &file, const QStringList &lines) {
        QVERIFY(writeBytes(db + '/' + file + ".tsv", lines.join('\n').toUtf8() + '\n'));
    };

    // NES: an iNES header is skipped, a zip's stored CRC covers it, a zip of several files has no name.
    QVERIFY(writeBytes(data + "/roms/nes/mario.nes", ines + body(1)));
    QVERIFY(writeBytes(data + "/roms/nes/zelda.zip", RomBytes::zip({{"z.nes", crc32Of(ines + body(2)).toUInt(nullptr, 16)}})));
    QVERIFY(writeBytes(data + "/roms/nes/pack.zip", RomBytes::zip({{"a.nes", 1}, {"b.nes", 2}})));
    QVERIFY(writeBytes(data + "/roms/nes/unknown.nes", ines + body(3)));
    list("nes", {crc32Of(body(1)) + "\tSuper Mario Bros (World)", crc32Of(ines + body(2)) + "\tLegend of Zelda, The (USA)"});
    // SNES: a copier header is skipped.
    QVERIFY(writeBytes(data + "/roms/snes/metroid.smc", copier + body(4)));
    list("snes", {crc32Of(body(4)) + "\tSuper Metroid (Japan, USA) (En,Ja)"});
    QVERIFY(writeBytes(data + "/roms/genesis/sonic.bin", body(5)));
    list("genesis", {crc32Of(body(5)) + "\tSonic The Hedgehog (USA, Europe)"});
    QVERIFY(writeBytes(data + "/roms/gb/tetris.gb", body(6)));
    list("gb", {crc32Of(body(6)) + "\tTetris (World) (Rev 1)"});
    QVERIFY(writeBytes(data + "/roms/gbc/zelda.gbc", body(7)));
    list("gbc", {crc32Of(body(7)) + "\tLegend of Zelda, The - Link's Awakening DX (USA, Europe)"});
    QVERIFY(writeBytes(data + "/roms/sms/alex.sms", body(8)));
    list("sms", {crc32Of(body(8)) + "\tAlex Kidd in Miracle World (USA, Europe)"});
    QVERIFY(writeBytes(data + "/roms/gamegear/columns.gg", body(9)));
    list("gamegear", {crc32Of(body(9)) + "\tColumns (USA, Europe)"});
    // Arcade: named by the file's name, BIOS and device sets left out.
    QVERIFY(writeBytes(data + "/roms/arcade/sf2.zip", "PK"));
    QVERIFY(writeBytes(data + "/roms/arcade/sf2.7z", "7z"));
    QVERIFY(writeBytes(data + "/roms/arcade/neogeo.zip", "PK"));
    QVERIFY(writeBytes(data + "/roms/arcade/qsound.zip", "PK"));
    QVERIFY(writeBytes(data + "/roms/arcade/mystery.zip", "PK"));
    list("arcade", {"SF2\tStreet Fighter II: The World Warrior (World 910522)", "NEOGEO\t-", "QSOUND\t-"});
    // Dreamcast: the file name.
    QVERIFY(writeBytes(data + "/roms/dreamcast/Crazy Taxi.gdi", body(10)));

    const auto platform = [](const char *id, const char *name, const char *emulator) {
        return Platform{id, name, {}, {emulator}, {QStringLiteral("roms/%1").arg(id)}, 3};
    };
    const RomScanResult r = scanRomFolders({platform("nes", "NES", "punes"), platform("snes", "SNES", "snes9x"),
                                            platform("genesis", "Genesis", "blastem"), platform("gb", "Game Boy", "mgba"),
                                            platform("gbc", "Game Boy Color", "mgba"), platform("sms", "Master System", "ares"),
                                            platform("gamegear", "Game Gear", "ares"), platform("arcade", "Arcade", "mame"),
                                            platform("dreamcast", "Dreamcast", "flycast")},
                                           presets(), {}, {}, data, dir.filePath("home"), {}, {db, {}});

    const auto titles = [&](const char *id) {
        QMap<QString, QString> out;
        for (const RomEntry &e : r.indexes.value(QString::fromLatin1(id)))
            out.insert(e.path, e.title + u'|' + e.titleSource);
        return out;
    };
    QCOMPARE(titles("nes"), (QMap<QString, QString>{{"mario.nes", "Super Mario Bros|database"},
                                                     {"zelda.zip", "The Legend of Zelda|database"},
                                                     {"pack.zip", "Pack|filename"},
                                                     {"unknown.nes", "Unknown|filename"}}));
    QCOMPARE(titles("snes"), (QMap<QString, QString>{{"metroid.smc", "Super Metroid|database"}}));
    QCOMPARE(titles("genesis"), (QMap<QString, QString>{{"sonic.bin", "Sonic The Hedgehog|database"}}));
    QCOMPARE(titles("gb"), (QMap<QString, QString>{{"tetris.gb", "Tetris|database"}}));
    QCOMPARE(titles("gbc"), (QMap<QString, QString>{{"zelda.gbc", "The Legend of Zelda: Link's Awakening DX|database"}}));
    QCOMPARE(titles("sms"), (QMap<QString, QString>{{"alex.sms", "Alex Kidd in Miracle World|database"}}));
    QCOMPARE(titles("gamegear"), (QMap<QString, QString>{{"columns.gg", "Columns|database"}}));
    QCOMPARE(titles("arcade"), (QMap<QString, QString>{{"sf2.zip", "Street Fighter II: The World Warrior|database"},
                                                        {"sf2.7z", "Street Fighter II: The World Warrior|database"},
                                                        {"mystery.zip", "Mystery|filename"}}));
    QCOMPARE(titles("dreamcast"), (QMap<QString, QString>{{"Crazy Taxi.gdi", "Crazy Taxi|filename"}}));
    QVERIFY(anyContains(r.log, "arcade: left out 2 files that are not games"));
    QVERIFY(!r.files.value("arcade").contains("neogeo.zip"));
}

void RomScanTest::scanRecordsSizes()
{
    QTemporaryDir dir;
    QVERIFY(touch(dir.filePath("switch/Tetris.nro"), 3));
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls/PS3_GAME/USRDIR/EBOOT.BIN"), 5));
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls/PS3_GAME/USRDIR/data.bin"), 7));
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls/.hidden"), 1));

    EmulatorDef rpcs3;
    rpcs3.id = QStringLiteral("rpcs3");
    rpcs3.files = {QStringLiteral("eboot.bin")};
    Platform ps3 = {"ps3", "PS3", {}, {"rpcs3"}, {dir.filePath("ps3")}};
    QList<EmulatorDef> emulators = presets();
    emulators.append(rpcs3);
    const Platform switchP = switchPlatform({dir.filePath("switch")});

    RomScanResult r = scanRomFolders({switchP, ps3}, emulators, {}, {}, dir.path(), dir.path());
    QCOMPARE(r.indexes.value("switch").first().size, 3);
    QCOMPARE(r.indexes.value("ps3").first().size, 13); // the whole folder

    // A folder game's size is added up once; later scans keep it.
    QVERIFY(touch(dir.filePath("ps3/Demon's Souls/more.bin"), 100));
    r = scanRomFolders({switchP, ps3}, emulators, r.indexes, {}, dir.path(), dir.path());
    QVERIFY(!r.indexes.contains("ps3"));
}

void RomScanTest::scanWithoutEmulators()
{
    QTemporaryDir dir;
    Platform platform = switchPlatform({dir.path()});
    platform.emulators = {"nope"};
    const RomScanResult r = scanRomFolders({platform}, presets(), {}, {}, dir.path(), dir.path());
    QVERIFY(r.files.isEmpty());
    QCOMPARE(r.warnings, QStringList{"library/platforms.toml:7: Switch has ROM folders but no emulators, so they "
                                     "aren't scanned; add emulators = [\"eden\", \"lichii\", \"ryubing\"]"});
}

void RomScanTest::resolveFolders()
{
    QCOMPARE(resolveRomFolder("roms/switch", "/data", "/home/u"), QStringLiteral("/data/roms/switch"));
    QCOMPARE(resolveRomFolder("~/roms/", "/data", "/home/u"), QStringLiteral("/home/u/roms"));
    QCOMPARE(resolveRomFolder("/mnt/games/../games/3ds", "/data", "/home/u"), QStringLiteral("/mnt/games/3ds"));
}

QTEST_APPLESS_MAIN(RomScanTest)
#include "romscan_test.moc"
