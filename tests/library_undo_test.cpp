#include "librarytestbase.h"

#include "libraryundo.h"

#include <QTemporaryDir>

namespace {

// Every file under a folder with its bytes, or just the one file; for comparing before and after.
QMap<QString, QByteArray> snapshotOf(const QString &path)
{
    QMap<QString, QByteArray> out;
    if (QFileInfo(path).isFile()) {
        out.insert(path, readFile(path));
        return out;
    }
    QDirIterator it(path, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = it.next();
        out.insert(file, readFile(file));
    }
    return out;
}

} // namespace

// Undo: a recent change put back byte for byte (see LibraryUndo).
class LibraryUndoTest : public LibraryTestBase
{
    Q_OBJECT

private slots:
    void editSave();
    void editSaveWithArt();
    void updateKeysSave();
    void unchangedSaveOffersNothing();
    void hideOffersUndo();
    void hideGameWithoutFile();
    void romChangeHasNoUndo();
    void deleteGameFileOnly();
    void deleteIndexedGame();
    void deleteIndexedGameWithoutItsFile();
    void uninstallRomGame();
    void deleteTagPutsItBack();
    void movePlatform();
    void differentGamesUndoInEitherOrder_data();
    void differentGamesUndoInEitherOrder();
    void olderChangeWaitsForTheNewer();
    void outsideChangeRefuses();
    void eleventhDropsTheOldest();
    void olderEntryRunsItsFollowUp();
    void startupRemovesLeftovers();
    void expires();
    void discardPutsArtBackAcrossFileSystems();
    void restoreWithUnreadableKeptCopyKeepsBoth();
    void restoreThatCantRemoveANewFileKeepsOnlyThat();
    void restoreOfAnUnknownTokenChangesNothing();
    void discardThatCantPutBackKeepsTheCopy();
    void removeGameRefusesUnknownIds();
    void refusedSaveLeavesArtAndLinks();
    void refusedProgramKeepsTheUndoUntilItSaves();
    void bulkSaveOffersOneUndo();
};

namespace {

quint64 lastToken(QSignalSpy &spy)
{
    return spy.isEmpty() ? 0 : spy.last().at(0).value<quint64>();
}

} // namespace

void LibraryUndoTest::updateKeysSave()
{
    auto library = openLibrary();
    const QString file = gamePath(QStringLiteral("linux-supertuxkart"));
    const QByteArray before = readFile(file);
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->saveGame("linux-supertuxkart",
                               {{"update_source", "github:supertuxkart/stk-code"},
                                {"update_asset", "SuperTuxKart-*.AppImage.zsync"},
                                {"update_prereleases", true}}),
             QString());
    const QByteArray after = readFile(file);
    QVERIFY(after.contains("update_source = \"github:supertuxkart/stk-code\""));
    QVERIFY(after.contains("update_asset = \"SuperTuxKart-*.AppImage\""));
    QVERIFY(after.contains("update_prereleases = true"));
    QCOMPARE(offered.count(), 1);

    QVERIFY(!library->saveGame("linux-supertuxkart", {{"update_source", "stk-code"}}).isEmpty());
    QCOMPARE(readFile(file), after);

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), before);

    // Emptying the keys removes them, and false is the default.
    QCOMPARE(library->saveGame("linux-supertuxkart", {{"update_source", "gitlab:gitlab.com/a/b"}, {"update_prereleases", false}}),
             QString());
    QVERIFY(!readFile(file).contains("update_prereleases"));
    QCOMPARE(library->saveGame("linux-supertuxkart", {{"update_source", ""}}), QString());
    QVERIFY(!readFile(file).contains("update_source"));
}

void LibraryUndoTest::bulkSaveOffersOneUndo()
{
    auto library = openLibrary();
    const QString last = gamePath(QStringLiteral("switch-metroid-dread"));
    const QByteArray before = readFile(last);
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QVERIFY(library->saveGames({{QStringLiteral("switch-pikmin-4"), {{"year", 1999}}},
                                {QStringLiteral("switch-metroid-dread"), {{"year", 1999}}}})
                .isEmpty());
    QCOMPARE(offered.count(), 1);
    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(last), before);
    QVERIFY(readFile(gamePath(QStringLiteral("switch-pikmin-4"))).contains("year = 1999"));
}

void LibraryUndoTest::editSave()
{
    auto library = openLibrary();
    const QString file = m_data + QStringLiteral("/library/games/switch-pikmin-4.toml");
    const QByteArray before = readFile(file);
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->saveGame("switch-pikmin-4", {{"description", "Changed"}, {"rating", 4}}), QString());
    QVERIFY(readFile(file) != before);
    QCOMPARE(offered.count(), 1);
    QVERIFY(offered.last().at(1).toString().contains("Pikmin 4"));

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), before);
    QTRY_COMPARE(library->gameForEditing("switch-pikmin-4").value("rating").toDouble(), -1.0);
    // Once.
    QVERIFY(!library->undo(lastToken(offered)).isEmpty());
}

void LibraryUndoTest::editSaveWithArt()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString file = m_data + QStringLiteral("/library/games/") + id + QStringLiteral(".toml");
    const QString art = m_data + QStringLiteral("/art/") + id;
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::red);
    const QString first = m_dir->filePath(QStringLiteral("first.png"));
    const QString second = m_dir->filePath(QStringLiteral("second.png"));
    QVERIFY(image.save(first));
    image.fill(Qt::blue);
    QVERIFY(image.save(second));
    QCOMPARE(library->setArt(id, "cover", first), QString());
    const QByteArray before = readFile(file);
    const auto artBefore = snapshotOf(art);
    QVERIFY(!artBefore.isEmpty());
    QSignalSpy offered(library.get(), &Library::undoOffered);

    // The editor: start, change the art, save.
    library->beginEditUndo(id);
    QCOMPARE(library->setArt(id, "cover", second), QString());
    QCOMPARE(library->setArt(id, "logo", first), QString());
    QCOMPARE(library->saveGame(id, {{"description", "Changed"}}), QString());
    QVERIFY(snapshotOf(art) != artBefore);
    QCOMPARE(offered.count(), 1);

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), before);
    QCOMPARE(snapshotOf(art), artBefore);
    QTRY_VERIFY(!library->gameForEditing(id).value("art").toMap().value("cover").toString().isEmpty());
    QVERIFY(library->gameForEditing(id).value("art").toMap().value("logo").toString().isEmpty());
}

void LibraryUndoTest::unchangedSaveOffersNothing()
{
    auto library = openLibrary();
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->saveGame("switch-pikmin-4", {}), QString());
    library->beginEditUndo("switch-pikmin-4");
    QCOMPARE(library->saveGame("switch-pikmin-4", {}), QString());
    QCOMPARE(offered.count(), 0);
    QVERIFY(!library->undoLog().pending());
}

void LibraryUndoTest::hideOffersUndo()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-pikmin-4");
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->removeGame(id, false), QString());
    QCOMPARE(offered.count(), 1);
    QVERIFY(offered.last().at(1).toString().contains("hidden"));
    const QString file = m_data + QStringLiteral("/library/games/") + id + QStringLiteral(".toml");
    QVERIFY(readFile(file).contains("hidden = true"));

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QVERIFY(!readFile(file).contains("hidden = true"));
}

void LibraryUndoTest::hideGameWithoutFile()
{
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString file = m_data + QStringLiteral("/library/games/") + id + QStringLiteral(".toml");
    QVERIFY(QFile::remove(file));
    auto library = openLibrary();
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->removeGame(id, false), QString());
    QVERIFY(readFile(file).contains("hidden = true"));

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QVERIFY(!QFile::exists(file));
}

void LibraryUndoTest::romChangeHasNoUndo()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString rom = m_installs.home + QStringLiteral("/Games/Pikmin.nsp");
    writeFile(rom, {});
    QSignalSpy offered(library.get(), &Library::undoOffered);
    library->beginEditUndo(id);
    QCOMPARE(library->saveGame(id, {{"rom", QUrl::fromLocalFile(rom).toString()}}), QString());
    QCOMPARE(offered.count(), 1);
    QCOMPARE(lastToken(offered), quint64(0));
    QVERIFY(offered.last().at(1).toString().contains("ROM"));
    QVERIFY(!library->undoLog().pending());
}

void LibraryUndoTest::deleteGameFileOnly()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("linux-supertuxkart");
    const QString file = m_data + QStringLiteral("/library/games/") + id + QStringLiteral(".toml");
    const QString history = m_data + QStringLiteral("/library/history/") + id + QStringLiteral(".toml");
    const QString art = m_data + QStringLiteral("/art/") + id;
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::green);
    const QString png = m_dir->filePath(QStringLiteral("a.png"));
    QVERIFY(image.save(png));
    QCOMPARE(library->setArt(id, "icon", png), QString());
    writeFile(history, "[[session]]\nend = 2026-10-10T22:41:00+02:00\nminutes = 95\n");
    const QByteArray fileBefore = readFile(file);
    const QByteArray historyBefore = readFile(history);
    const auto artBefore = snapshotOf(art);
    QVERIFY(!fileBefore.isEmpty() && !artBefore.isEmpty());
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->removeGame(id, true), QString());
    QVERIFY(!QFileInfo::exists(file));
    QVERIFY(!QFileInfo::exists(history));
    QVERIFY(!QFileInfo::exists(art));
    QCOMPARE(library->rowOfGame(id), -1);
    QCOMPARE(offered.count(), 1);

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), fileBefore);
    QCOMPARE(readFile(history), historyBefore);
    QCOMPARE(snapshotOf(art), artBefore);
    QTRY_VERIFY(library->rowOfGame(id) >= 0);
}

void LibraryUndoTest::deleteIndexedGame()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString file = m_data + QStringLiteral("/library/games/") + id + QStringLiteral(".toml");
    const QString index = m_data + QStringLiteral("/library/roms/switch.toml");
    const QByteArray before = readFile(file);
    const QByteArray indexBefore = readFile(index);
    QVERIFY(!before.isEmpty() && indexBefore.contains(id.toUtf8()));
    QSignalSpy offered(library.get(), &Library::undoOffered);

    // A scanned ROM game goes for good: nothing is left hidden, and the scan is told to skip its file.
    QCOMPARE(library->removeGame(id, true), QString());
    QVERIFY(!QFileInfo::exists(file));
    QVERIFY(!readFile(index).contains(id.toUtf8()));
    QVERIFY(readFile(index).contains("ignored = ["));
    QCOMPARE(library->ignoredRoms().size(), 1);
    QCOMPARE(library->rowOfGame(id), -1);

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), before);
    QCOMPARE(readFile(index), indexBefore);
    QTRY_VERIFY(library->rowOfGame(id) >= 0);
    QVERIFY(library->ignoredRoms().isEmpty());
}

void LibraryUndoTest::deleteIndexedGameWithoutItsFile()
{
    auto library = openLibrary();
    library->setInstalledOnly(false); // the game whose file is gone is listed as not installed
    const QString folder = m_data + QStringLiteral("/roms/switch/");
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString oldName = QStringLiteral("Pikmin 4 [0100B7C00933A000][v0].nsp");
    const QString index = m_data + QStringLiteral("/library/roms/switch.toml");
    QVERIFY(QFile::exists(folder + oldName));

    // The 1.7.0 case: the file is replaced by a differently named one, and the scan makes a second
    // entry because nothing ties the new file to the old entry.
    QVERIFY(QFile::remove(folder + oldName));
    const QString newName = QStringLiteral("Zzz Renamed Game.nsp");
    writeFile(folder + newName, "x");
    library->scanNow();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    const QString second = QStringLiteral("switch-zzz-renamed-game");
    QTRY_VERIFY(library->isScannedRom(second));
    QVERIFY(library->isScannedRom(id));
    QVERIFY(library->rowOfGame(id) >= 0);

    QCOMPARE(library->removeGame(id, true), QString());
    QVERIFY(!QFileInfo::exists(gamePath(id)));
    QCOMPARE(library->rowOfGame(id), -1);
    QVERIFY(!library->isScannedRom(id));
    QVERIFY(readFile(index).contains(oldName.toUtf8()));
    QVERIFY(readFile(index).contains("ignored = ["));
    QVERIFY(library->isScannedRom(second));

    // The scan doesn't bring the gone file's entry back, and the renamed file keeps its own.
    library->scanNow();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QCOMPARE(library->rowOfGame(id), -1);
    QVERIFY(library->rowOfGame(second) >= 0);

    QCOMPARE(library->removeGame(second, true), QString());
    QCOMPARE(library->rowOfGame(second), -1);
    library->scanNow();
    library->store().waitForIdle();
    QCoreApplication::processEvents();
    QCOMPARE(library->rowOfGame(second), -1);
    QCOMPARE(library->ignoredRoms().size(), 2);
}

void LibraryUndoTest::uninstallRomGame()
{
    auto library = openLibrary();
    QStringList trashed;
    library->setTrash(fakeTrash(&trashed));
    const QString id = QStringLiteral("switch-pikmin-4");
    const QString file = m_data + QStringLiteral("/roms/switch/Pikmin 4 [0100B7C00933A000][v0].nsp");
    QVERIFY(QFile::exists(file));

    const QVariantMap info = library->romUninstallInfo(id);
    QCOMPARE(info.value("fileName").toString(), QFileInfo(file).fileName());
    QVERIFY(!info.value("size").toString().isEmpty());
    // Steam and Proton games have no ROM file to offer.
    QVERIFY(library->romUninstallInfo(QStringLiteral("proton-final-fantasy-xiv-online")).isEmpty());

    // Kept in the library: the file goes to the trash, the game stays (its file is missing now).
    QVariantMap r = library->uninstallRomGame(id, false, false);
    QCOMPARE(r.value("error").toString(), QString());
    QCOMPARE(trashed, QStringList{file});
    QVERIFY(library->romUninstallInfo(id).isEmpty());
    QVERIFY(library->rowOfGame(id) >= 0);
    QVERIFY(library->uninstallRomGame(id, false, false).contains("error"));

    // With "Also remove it from Lattis": the file goes, then the game, which the scan skips from now on.
    const QString other = QStringLiteral("switch-kirby-and-the-forgotten-land");
    const QVariantMap otherInfo = library->romUninstallInfo(other);
    QVERIFY(!otherInfo.isEmpty());
    library->setTrash(fakeTrash(&trashed, false));
    r = library->uninstallRomGame(other, false, true);
    QVERIFY(r.contains("trashless"));
    QVERIFY(library->rowOfGame(other) >= 0);
    r = library->uninstallRomGame(other, true, true);
    QCOMPARE(r.value("error").toString(), QString());
    QVERIFY(!QFile::exists(m_data + QStringLiteral("/roms/switch/") + otherInfo.value("fileName").toString()));
    QCOMPARE(library->rowOfGame(other), -1);
    QVERIFY(!QFileInfo::exists(gamePath(other)));
}

void LibraryUndoTest::deleteTagPutsItBack()
{
    auto library = openLibrary();
    const QString tags = m_data + QStringLiteral("/library/tags.toml");
    const QByteArray tagsBefore = readFile(tags);
    QMap<QString, QByteArray> gamesBefore;
    QDirIterator it(m_data + QStringLiteral("/library/games"), {"*.toml"}, QDir::Files);
    while (it.hasNext()) {
        const QString file = it.next();
        gamesBefore.insert(file, readFile(file));
    }
    library->setTagFilter({"Racing", "Adventure"});
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->removeTag("Racing"), QString());
    QVERIFY(readFile(tags) != tagsBefore);
    QVERIFY(!readFile(tags).contains("\"Racing\""));
    QCOMPARE(library->tagFilter(), QStringList({"Adventure"}));
    QVERIFY(offered.last().at(1).toString().contains("Racing"));

    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(tags), tagsBefore); // in its place, byte for byte
    QDirIterator after(m_data + QStringLiteral("/library/games"), {"*.toml"}, QDir::Files);
    while (after.hasNext()) {
        const QString file = after.next();
        QCOMPARE(readFile(file), gamesBefore.value(file));
    }
    QCOMPARE(library->tagFilter(), QStringList({"Adventure", "Racing"}));
    QTRY_VERIFY(std::any_of(library->tags().cbegin(), library->tags().cend(),
                            [](const QVariant &t) { return t.toMap().value("name") == "Racing" && t.toMap().value("games").toInt() > 0; }));
}

void LibraryUndoTest::movePlatform()
{
    auto library = openLibrary();
    const QString file = m_data + QStringLiteral("/library/platforms.toml");
    const QByteArray before = readFile(file);
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->movePlatform("proton", -1), QString());
    QVERIFY(readFile(file) != before);
    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(readFile(file), before);

    // Nothing moved, nothing to undo.
    offered.clear();
    QCOMPARE(library->movePlatform("switch", -1), QString());
    QCOMPARE(offered.count(), 0);
}

void LibraryUndoTest::differentGamesUndoInEitherOrder_data()
{
    QTest::addColumn<bool>("olderFirst");
    QTest::newRow("older first") << true;
    QTest::newRow("newer first") << false;
}

void LibraryUndoTest::differentGamesUndoInEitherOrder()
{
    QFETCH(bool, olderFirst);
    auto library = openLibrary();
    const QString a = gamePath(QStringLiteral("switch-pikmin-4"));
    const QString b = gamePath(QStringLiteral("switch-metroid-dread"));
    const QByteArray aBefore = readFile(a);
    const QByteArray bBefore = readFile(b);
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QSignalSpy dropped(library.get(), &Library::undoDropped);

    QCOMPARE(library->removeGame("switch-pikmin-4", false), QString());
    const quint64 first = lastToken(offered);
    QCOMPARE(library->removeGame("switch-metroid-dread", false), QString());
    const quint64 second = lastToken(offered);
    QCOMPARE(dropped.count(), 0);

    QCOMPARE(library->undo(olderFirst ? first : second), QString());
    QCOMPARE(library->undo(olderFirst ? second : first), QString());
    QCOMPARE(readFile(a), aBefore);
    QCOMPARE(readFile(b), bBefore);
    QCOMPARE(dropped.count(), 2);
}

void LibraryUndoTest::olderChangeWaitsForTheNewer()
{
    auto library = openLibrary();
    const QString file = gamePath(QStringLiteral("switch-pikmin-4"));
    const QByteArray before = readFile(file);
    QSignalSpy offered(library.get(), &Library::undoOffered);

    QCOMPARE(library->saveGame("switch-pikmin-4", {{"description", "First"}}), QString());
    const quint64 first = lastToken(offered);
    QCOMPARE(library->saveGame("switch-pikmin-4", {{"description", "Second"}}), QString());
    const quint64 second = lastToken(offered);
    const QByteArray after = readFile(file);

    QCOMPARE(library->undo(first),
             QStringLiteral("Pikmin 4 has changed since, so it was left as it is. Undo the newer change first."));
    QCOMPARE(readFile(file), after);
    QCOMPARE(library->undo(second), QString());
    QCOMPARE(library->undo(first), QString());
    QCOMPARE(readFile(file), before);
}

void LibraryUndoTest::outsideChangeRefuses()
{
    auto library = openLibrary();
    const QString file = gamePath(QStringLiteral("switch-pikmin-4"));
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->saveGame("switch-pikmin-4", {{"description", "Changed"}}), QString());
    const QByteArray outside = readFile(file) + "# edited by hand\n";
    writeFile(file, outside);

    QCOMPARE(library->undo(lastToken(offered)),
             QStringLiteral("Pikmin 4 has changed since, so it was left as it is"));
    QCOMPARE(readFile(file), outside);
    QVERIFY(library->undoLog().valid(lastToken(offered)));
}

void LibraryUndoTest::eleventhDropsTheOldest()
{
    const QString undoDir = m_dir->filePath(QStringLiteral("undo"));
    LibraryUndo undo;
    undo.setFolders(m_dir->path(), undoDir);
    QSignalSpy dropped(&undo, &LibraryUndo::dropped);
    QList<quint64> tokens;
    for (int i = 0; i < 11; ++i) {
        const QString relative = QStringLiteral("library/games/%1.toml").arg(i);
        undo.start();
        undo.keepCopy(relative);
        writeFile(m_dir->filePath(relative), "new\n");
        tokens.append(undo.commit());
        QCOMPARE(dropped.count(), i < 10 ? 0 : 1);
    }
    QCOMPARE(dropped.last().at(0).value<quint64>(), tokens.first());
    QVERIFY(!undo.valid(tokens.first()));
    QVERIFY(!QFileInfo::exists(undoDir + u'/' + QString::number(tokens.first())));
    QVERIFY(undo.valid(tokens.at(1)));
    QVERIFY(undo.valid(tokens.last()));
}

void LibraryUndoTest::olderEntryRunsItsFollowUp()
{
    auto library = openLibrary();
    library->setTagFilter({"Racing", "Adventure"});
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->removeTag("Racing"), QString());
    const quint64 first = lastToken(offered);
    QCOMPARE(library->movePlatform("proton", -1), QString());

    QCOMPARE(library->undo(first), QString());
    QCOMPARE(library->tagFilter(), QStringList({"Adventure", "Racing"}));
    QVERIFY(library->undoLog().valid(lastToken(offered)));
}

void LibraryUndoTest::startupRemovesLeftovers()
{
    const QString leftover = m_state + QStringLiteral("/undo/7/data/art/x/cover.png");
    writeFile(leftover, "old");
    QVERIFY(QFileInfo::exists(leftover));
    auto library = openLibrary();
    QVERIFY(!QFileInfo::exists(m_state + QStringLiteral("/undo/7")));
}

void LibraryUndoTest::expires()
{
    auto library = openLibrary();
    QSignalSpy dropped(library.get(), &Library::undoDropped);
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QCOMPARE(library->movePlatform("proton", -1), QString());
    const quint64 kept = lastToken(offered);
    library->undoLog().setLifetime(20);
    QCOMPARE(library->removeGame("linux-supertuxkart", true), QString());
    const quint64 token = lastToken(offered);
    QTRY_COMPARE(dropped.count(), 1);
    QCOMPARE(dropped.last().at(0).value<quint64>(), token);
    QCOMPARE(library->undo(token), QStringLiteral("Nothing to undo"));
    QVERIFY(!QFileInfo::exists(m_state + QStringLiteral("/undo/") + QString::number(token)));
    QCOMPARE(library->undo(kept), QString());
}

void LibraryUndoTest::discardPutsArtBackAcrossFileSystems()
{
    // /dev/shm is another file system than the temporary folder, so keepMove can't rename.
    if (!QFileInfo(QStringLiteral("/dev/shm")).isDir())
        QSKIP("no /dev/shm");
    QTemporaryDir shm(QStringLiteral("/dev/shm/lattis-undo-XXXXXX"));
    QVERIFY(shm.isValid());
    const QString art = m_dir->filePath(QStringLiteral("art/foo"));
    writeFile(art + QStringLiteral("/cover.png"), "cover bytes");
    writeFile(art + QStringLiteral("/sub/logo.png"), "logo bytes");
    const auto before = snapshotOf(art);

    LibraryUndo undo;
    undo.setFolders(m_dir->path(), shm.path());
    undo.start(QStringLiteral("foo"));
    undo.keepMove(QStringLiteral("art/foo"));
    QVERIFY(!QFileInfo::exists(art));
    undo.discard();
    QCOMPARE(snapshotOf(art), before);
}

void LibraryUndoTest::restoreWithUnreadableKeptCopyKeepsBoth()
{
    if (!QFileInfo(QStringLiteral("/dev/shm")).isDir())
        QSKIP("no /dev/shm");
    QTemporaryDir shm(QStringLiteral("/dev/shm/lattis-undo-XXXXXX"));
    QVERIFY(shm.isValid());
    const QString relative = QStringLiteral("library/games/foo.toml");
    const QString file = m_dir->filePath(relative);
    writeFile(file, "title = \"Before\"\n");

    LibraryUndo undo;
    undo.setFolders(m_dir->path(), shm.path());
    undo.start(QStringLiteral("foo"));
    undo.keepCopy(relative);
    writeFile(file, "title = \"After\"\n");
    const quint64 token = undo.commit();
    QVERIFY(token != 0);

    const QString kept = shm.path() + u'/' + QString::number(token) + QStringLiteral("/data/") + relative;
    QVERIFY(QFileInfo::exists(kept));
    QVERIFY(QFile::setPermissions(kept, QFileDevice::Permissions{}));
    if (QFile(kept).open(QIODevice::ReadOnly))
        QSKIP("the kept copy stays readable (running as root)");

    QString error;
    QVERIFY(undo.restore(token, &error).isEmpty());
    QVERIFY(!error.isEmpty());
    QCOMPARE(readFile(file), QByteArray("title = \"After\"\n"));
    QVERIFY(QFileInfo::exists(kept));
    QVERIFY(undo.valid(token));

    // The item that failed stays kept: with the copy readable again, the retry works.
    QVERIFY(QFile::setPermissions(kept, QFileDevice::ReadOwner | QFileDevice::WriteOwner));
    error.clear();
    QCOMPARE(undo.restore(token, &error), QStringList{relative});
    QVERIFY(error.isEmpty());
    QCOMPARE(readFile(file), QByteArray("title = \"Before\"\n"));
}

void LibraryUndoTest::removeGameRefusesUnknownIds()
{
    auto library = openLibrary();
    QSignalSpy offered(library.get(), &Library::undoOffered);
    QVERIFY(!library->removeGame(QString(), true).isEmpty());
    QVERIFY(!library->removeGame(QStringLiteral("no-such-game"), true).isEmpty());
    QVERIFY(!library->removeGame(QStringLiteral("../art"), false).isEmpty());
    QCOMPARE(offered.count(), 0);
}

// S15.3: the Properties Save applies the art and the links first and asks saveGame() last; a
// saveGame() that refuses must not leave them done with no Undo.
void LibraryUndoTest::refusedSaveLeavesArtAndLinks()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("linux-supertuxkart");
    const QString other = QStringLiteral("switch-metroid-dread");
    const QString art = m_data + QStringLiteral("/art/") + id;
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(Qt::green);
    const QString png = m_dir->filePath(QStringLiteral("a.png"));
    QVERIFY(image.save(png));
    QCOMPARE(library->setArt(id, "cover", png), QString());
    const QString notAProgram = m_dir->filePath(QStringLiteral("notes.txt"));
    writeFile(notAProgram, "just text\n");

    const QByteArray gameBefore = readFile(gamePath(id));
    const QByteArray otherBefore = readFile(gamePath(other));
    const auto artBefore = snapshotOf(art);
    QVERIFY(!artBefore.isEmpty());
    QSignalSpy offered(library.get(), &Library::undoOffered);

    library->beginEditUndo(id);
    QCOMPARE(library->removeArt(id, "cover"), QString());
    QCOMPARE(library->applyCopyChanges(id, {QVariantMap{{"op", "link"}, {"id", other}}}), QString());
    QVERIFY(snapshotOf(art) != artBefore);
    const QString error = library->saveGame(id, {{"exe", QUrl::fromLocalFile(notAProgram).toString()}});
    QVERIFY(!error.isEmpty());

    QCOMPARE(snapshotOf(art), artBefore);
    QCOMPARE(readFile(gamePath(id)), gameBefore);
    QCOMPARE(readFile(gamePath(other)), otherBefore);
    QVERIFY(!library->undoLog().pending());
    QCOMPARE(offered.count(), 0);

    // The same Save with a program that is one goes through, art and links with it, and one Undo.
    library->beginEditUndo(id);
    QCOMPARE(library->removeArt(id, "cover"), QString());
    QCOMPARE(library->saveGame(id, {{"description", "Changed"}}), QString());
    QCOMPARE(offered.count(), 1);
    QCOMPARE(library->undo(lastToken(offered)), QString());
    QCOMPARE(snapshotOf(art), artBefore);
}

// A new program can't be undone, but a Save that never gets that far still can be rolled back.
void LibraryUndoTest::refusedProgramKeepsTheUndoUntilItSaves()
{
    auto library = openLibrary();
    const QString id = QStringLiteral("linux-supertuxkart");
    const QString program = m_dir->filePath(QStringLiteral("run.sh"));
    writeFile(program, "#!/bin/sh\nexit 0\n");
    QVERIFY(QFile::setPermissions(program, QFile::permissions(program) | QFileDevice::ExeOwner));
    QSignalSpy offered(library.get(), &Library::undoOffered);

    library->beginEditUndo(id);
    QCOMPARE(library->saveGame(id, {{"exe", QUrl::fromLocalFile(program).toString()}}), QString());
    QCOMPARE(offered.count(), 1);
    QCOMPARE(lastToken(offered), quint64(0));
    QVERIFY(offered.last().at(1).toString().contains("program"));
    QVERIFY(!library->undoLog().pending());
}

void LibraryUndoTest::restoreThatCantRemoveANewFileKeepsOnlyThat()
{
    const QString added = QStringLiteral("library/games/new.toml");
    const QString tags = QStringLiteral("library/tags.toml");
    const QString games = m_dir->filePath(QStringLiteral("library/games"));
    QVERIFY(QDir().mkpath(games));
    writeFile(m_dir->filePath(tags), "[[tag]]\nname = \"Before\"\n");

    LibraryUndo undo;
    undo.setFolders(m_dir->path(), m_dir->filePath(QStringLiteral("undo")));
    undo.start(QStringLiteral("new"));
    undo.keepCopy(added);
    undo.keepCopy(tags);
    writeFile(m_dir->filePath(added), "title = \"New\"\n");
    writeFile(m_dir->filePath(tags), "[[tag]]\nname = \"After\"\n");
    const quint64 token = undo.commit();
    QVERIFY(token != 0);

    QVERIFY(QFile::setPermissions(games, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const auto writable = [&] {
        QFile::setPermissions(games, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    };
    if (QFileInfo(games).isWritable()) {
        writable();
        QSKIP("the folder stays writable (running as root)");
    }
    QString error;
    const QStringList put = undo.restore(token, &error);
    writable();
    // What could go back did; the new file stays, and so does its undo.
    QCOMPARE(put, QStringList{tags});
    QCOMPARE(error, QStringLiteral("Could not put back %1").arg(added));
    QCOMPARE(readFile(m_dir->filePath(tags)), QByteArray("[[tag]]\nname = \"Before\"\n"));
    QCOMPARE(readFile(m_dir->filePath(added)), QByteArray("title = \"New\"\n"));
    QVERIFY(undo.valid(token));

    error.clear();
    QCOMPARE(undo.restore(token, &error), QStringList{added});
    QVERIFY(error.isEmpty());
    QVERIFY(!QFileInfo::exists(m_dir->filePath(added)));
    QCOMPARE(readFile(m_dir->filePath(tags)), QByteArray("[[tag]]\nname = \"Before\"\n"));
    QVERIFY(!undo.valid(token));
    QVERIFY(!QFileInfo::exists(m_dir->filePath(QStringLiteral("undo/%1").arg(token))));
}

void LibraryUndoTest::restoreOfAnUnknownTokenChangesNothing()
{
    const QString tags = QStringLiteral("library/tags.toml");
    writeFile(m_dir->filePath(tags), "before\n");
    LibraryUndo undo;
    undo.setFolders(m_dir->path(), m_dir->filePath(QStringLiteral("undo")));
    undo.start();
    undo.keepCopy(tags);
    writeFile(m_dir->filePath(tags), "first\n");
    const quint64 first = undo.commit();
    QVERIFY(first != 0);

    QString error;
    QVERIFY(undo.restore(first + 1, &error).isEmpty());
    QCOMPARE(error, QStringLiteral("Nothing to undo"));
    QVERIFY(undo.restore(0, &error).isEmpty());
    QCOMPARE(readFile(m_dir->filePath(tags)), QByteArray("first\n"));
    QVERIFY(undo.valid(first));
}

void LibraryUndoTest::discardThatCantPutBackKeepsTheCopy()
{
    const QString art = m_dir->filePath(QStringLiteral("art/foo"));
    writeFile(art + QStringLiteral("/cover.png"), "cover bytes");
    const QString undoDir = m_dir->filePath(QStringLiteral("undo"));
    LibraryUndo undo;
    undo.setFolders(m_dir->path(), undoDir);
    undo.start(QStringLiteral("foo"));
    undo.keepMove(QStringLiteral("art/foo"));
    QVERIFY(!QFileInfo::exists(art));

    const QString parent = m_dir->filePath(QStringLiteral("art"));
    QVERIFY(QFile::setPermissions(parent, QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    const auto writable = [&] {
        QFile::setPermissions(parent, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    };
    if (QFileInfo(parent).isWritable()) {
        writable();
        QSKIP("the folder stays writable (running as root)");
    }
    undo.discard();
    writable();
    QVERIFY(!undo.pending());
    QVERIFY(!QFileInfo::exists(art));
    // The only copy left is the kept one, and it stays for startup to find.
    QDirIterator it(undoDir, {QStringLiteral("cover.png")}, QDir::Files, QDirIterator::Subdirectories);
    QVERIFY(it.hasNext());
    QCOMPARE(readFile(it.next()), QByteArray("cover bytes"));
}

QTEST_GUILESS_MAIN(LibraryUndoTest)
#include "library_undo_test.moc"
