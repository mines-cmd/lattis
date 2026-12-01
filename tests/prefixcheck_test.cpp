#include "prefixcheck.h"
#include "testfiles.h"

#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;
using PrefixCheck::Content;
using GamePrefix::Layout;

// Which folders can be a game's prefix, on made-up prefixes in a scratch home.
class PrefixCheckTest : public QObject
{
    Q_OBJECT

private slots:
    void init();

    void newFolders();
    void layouts_data();
    void layouts();
    void winePrefixIsLinked();
    void refusedPaths();
    void refusedPlaces();
    void refusedPrefixes();
    void warnings();
    void parentFolder();
    void created();
    void names_data();
    void names();
    void freeNames();
    void whatMayBeDeleted_data();
    void whatMayBeDeleted();

private:
    QString home(const QString &relative = {}) const
    {
        return relative.isEmpty() ? m_home : m_home + u'/' + relative;
    }
    // A prefix of that layout at `folder`.
    void makePrefix(const QString &folder, Layout layout, const QByteArray &arch = "win64") const;
    static QStringList entries(const QString &folder)
    {
        return QDir(folder).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDir::Name);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_home;
    PrefixCheck::Context m_context;
};

void PrefixCheckTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
    m_home = QFileInfo(m_dir->path()).canonicalFilePath() + u"/home"_s;
    QVERIFY(QDir().mkpath(m_home));
    m_context = {};
    m_context.home = m_home;
    m_context.dataDir = home(u".local/share/lattis"_s);
    m_context.steamRoot = home(u".local/share/Steam"_s);
    m_context.steamLibraries = {m_context.steamRoot + u"/steamapps"_s, home(u"Library/steamapps"_s)};
    m_context.fileSystem = [](const QString &) { return QByteArray("btrfs"); };
}

void PrefixCheckTest::makePrefix(const QString &folder, Layout layout, const QByteArray &arch) const
{
    const QString wine = layout == Layout::Steam ? folder + u"/pfx"_s : folder;
    QVERIFY(QDir().mkpath(wine + u"/drive_c/users/steamuser"_s));
    writeFile(wine + u"/system.reg"_s, "WINE REGISTRY Version 2\n;; keys\n\n#arch=" + arch + "\n");
    if (layout == Layout::Umu)
        QVERIFY(QFile::link(u"."_s, folder + u"/pfx"_s));
}

void PrefixCheckTest::newFolders()
{
    PrefixCheck::Result r = PrefixCheck::check(u"~/Games/prefixes/Belmont"_s, m_context);
    QCOMPARE(r.problem, QString());
    QCOMPARE(r.folder, home(u"Games/prefixes/Belmont"_s));
    QCOMPARE(r.content, Content::Missing);
    QVERIFY(!r.wine());
    QVERIFY(r.warnings.isEmpty());
    // Checking makes nothing and leaves nothing behind.
    QVERIFY(entries(m_home).isEmpty());

    QVERIFY(QDir().mkpath(home(u"empty"_s)));
    r = PrefixCheck::check(home(u"empty/"_s), m_context);
    QCOMPARE(r.problem, QString());
    QCOMPARE(r.folder, home(u"empty"_s));
    QCOMPARE(r.content, Content::Empty);
    QVERIFY(entries(home(u"empty"_s)).isEmpty());
}

void PrefixCheckTest::layouts_data()
{
    QTest::addColumn<int>("layout");
    QTest::newRow("Steam") << int(Layout::Steam);
    QTest::newRow("umu") << int(Layout::Umu);
    QTest::newRow("Wine") << int(Layout::Wine);
}

void PrefixCheckTest::layouts()
{
    QFETCH(int, layout);
    const QString folder = home(u"prefix"_s);
    makePrefix(folder, Layout(layout));
    const QStringList before = entries(folder);
    QStringList picked = {u"~/prefix"_s, folder + u"/drive_c"_s};
    if (Layout(layout) == Layout::Steam)
        picked = {u"~/prefix"_s, folder + u"/pfx"_s, folder + u"/pfx/drive_c"_s};
    else if (Layout(layout) == Layout::Umu)
        picked.append({folder + u"/pfx"_s, folder + u"/pfx/drive_c"_s});
    for (const QString &path : std::as_const(picked)) {
        const PrefixCheck::Result r = PrefixCheck::check(path, m_context);
        QVERIFY2(r.ok(), qPrintable(path + u": "_s + r.problem));
        QCOMPARE(r.folder, folder);
        QCOMPARE(r.content, Content::Prefix);
        QCOMPARE(r.layout, Layout(layout));
        QCOMPARE(r.wine(), Layout(layout) == Layout::Wine);
    }
    QCOMPARE(entries(folder), before);
}

void PrefixCheckTest::winePrefixIsLinked()
{
    const QString folder = home(u"lutris"_s);
    writeFile(folder + u"/drive_c/users/alice/save"_s, "saved");
    QVERIFY(QDir().mkpath(folder + u"/drive_c/users/Public"_s));
    writeFile(folder + u"/system.reg"_s, "#arch=win64\n");
    QVERIFY(PrefixCheck::check(folder, m_context).wine());
    QCOMPARE(PrefixCheck::userToLink(folder, u"alice"_s), u"alice"_s);

    QCOMPARE(PrefixCheck::linkForProton(folder, u"alice"_s), QString());
    QCOMPARE(QFile::symLinkTarget(folder + u"/pfx"_s), folder);
    QCOMPARE(readFile(folder + u"/drive_c/users/steamuser/save"_s), QByteArray("saved"));
    QVERIFY(QFileInfo(folder + u"/drive_c/users/steamuser"_s).isSymLink());
    const PrefixCheck::Result r = PrefixCheck::check(folder, m_context);
    QCOMPARE(r.problem, QString());
    QCOMPARE(r.layout, Layout::Umu);
    // Done already: nothing more.
    QCOMPARE(PrefixCheck::linkForProton(folder, u"alice"_s), QString());

    // A steamuser that's there stays; only the pfx link is made.
    const QString own = home(u"own"_s);
    makePrefix(own, Layout::Wine);
    QVERIFY(QDir().mkpath(own + u"/drive_c/users/alice"_s));
    QCOMPARE(PrefixCheck::userToLink(own, u"alice"_s), QString());
    QCOMPARE(PrefixCheck::linkForProton(own, u"alice"_s), QString());
    QVERIFY(!QFileInfo(own + u"/drive_c/users/steamuser"_s).isSymLink());
    QVERIFY(QFileInfo(own + u"/pfx"_s).isSymLink());
}

void PrefixCheckTest::refusedPaths()
{
    for (const QString &path : {QString(), u"prefixes/x"_s, u"./x"_s, u"~other/x"_s})
        QCOMPARE(PrefixCheck::check(path, m_context).problem, u"Give the folder's full path, or one starting with ~/"_s);
    const QString broken = u"A prefix folder's path can't contain %command% or a line break."_s;
    QCOMPARE(PrefixCheck::check(home(u"a\nb"_s), m_context).problem, broken);
    QCOMPARE(PrefixCheck::check(home(u"a %command%"_s), m_context).problem, broken);
    writeFile(home(u"file"_s), "x");
    QCOMPARE(PrefixCheck::check(u"~/file"_s, m_context).problem, u"~/file isn't a folder."_s);
    QVERIFY(!PrefixCheck::check(u"~/file/under"_s, m_context).ok());
    writeFile(home(u"used/notes.txt"_s), "x");
    QCOMPARE(PrefixCheck::check(u"~/used"_s, m_context).problem, u"Choose an empty folder or an existing prefix"_s);
    writeFile(home(u"hidden/.keep"_s), "x");
    QCOMPARE(PrefixCheck::check(u"~/hidden"_s, m_context).problem, u"Choose an empty folder or an existing prefix"_s);
}

void PrefixCheckTest::refusedPlaces()
{
    const QString steam = u"That's one of Steam's own folders. To use Steam's folder, reset the prefix instead."_s;
    for (const QString &path : {u"~/.local/share/Steam"_s, u"~/.local/share/Steam/mine"_s,
                                u"~/.local/share/Steam/steamapps/compatdata/5"_s, u"~/Library"_s,
                                u"~/Library/steamapps/common/x"_s})
        QCOMPARE(PrefixCheck::check(path, m_context).problem, steam);
    QCOMPARE(PrefixCheck::check(u"~/Library/prefixes/x"_s, m_context).problem, QString());
    // Through a link.
    QVERIFY(QDir().mkpath(m_context.steamRoot));
    QVERIFY(QFile::link(m_context.steamRoot, home(u"steam"_s)));
    QCOMPARE(PrefixCheck::check(u"~/steam/mine"_s, m_context).problem, steam);

    const QString data = u"That's inside Lattis's data folder. Choose a folder outside it."_s;
    for (const QString &path : {u"~/.local/share/lattis"_s, u"~/.local/share/lattis/prefix"_s})
        QCOMPARE(PrefixCheck::check(path, m_context).problem, data);
    QCOMPARE(PrefixCheck::check(u"~/.local/share"_s, m_context).problem,
             u"That folder holds Lattis's data folder. Choose another one."_s);

    const QString outer = home(u"outer"_s);
    makePrefix(outer, Layout::Wine);
    const QString inside = u"That folder is inside another prefix: ~/outer"_s;
    QCOMPARE(PrefixCheck::check(outer + u"/drive_c/new"_s, m_context).problem, inside);
    QVERIFY(QFile::link(outer + u"/drive_c"_s, home(u"link"_s)));
    QCOMPARE(PrefixCheck::check(u"~/link/new"_s, m_context).problem, inside);
    // The prefix, not the pfx folder in it.
    makePrefix(home(u"steam-layout"_s), Layout::Steam);
    QCOMPARE(PrefixCheck::check(u"~/steam-layout/pfx/drive_c/new"_s, m_context).problem,
             u"That folder is inside another prefix: ~/steam-layout"_s);
}

void PrefixCheckTest::refusedPrefixes()
{
    makePrefix(home(u"old"_s), Layout::Wine, "win32");
    QCOMPARE(PrefixCheck::check(u"~/old"_s, m_context).problem,
             u"That's a 32-bit prefix. Proton needs a 64-bit one."_s);

    makePrefix(home(u"theirs"_s), Layout::Steam);
    m_context.user = ::geteuid() + 1;
    QCOMPARE(PrefixCheck::check(u"~/theirs"_s, m_context).problem,
             u"That folder belongs to another user."_s);
    // A new folder on a drive mounted as someone else's.
    QCOMPARE(PrefixCheck::check(u"~/new"_s, m_context).problem,
             u"Files made there aren't owned by you, so Wine would refuse the prefix. Check how the drive is mounted."_s);
    m_context.user = ::geteuid();
    m_context.noLinks = true;
    QCOMPARE(PrefixCheck::check(u"~/new"_s, m_context).problem,
             u"That drive has no symbolic links (FAT and exFAT drives don't), so a prefix can't work there."_s);
    m_context.noLinks = false;
    m_context.noColons = true;
    QCOMPARE(PrefixCheck::check(u"~/new"_s, m_context).problem,
             u"That drive doesn't allow \u201c:\u201d in file names, which a prefix needs."_s);
    QCOMPARE(entries(m_home), (QStringList{u"old"_s, u"theirs"_s}));
}

void PrefixCheckTest::warnings()
{
    m_context.fileSystem = [](const QString &) { return QByteArray("fuseblk"); };
    PrefixCheck::Result r = PrefixCheck::check(u"~/new"_s, m_context);
    QVERIFY(r.ok());
    QCOMPARE(r.warnings.size(), 1);
    QCOMPARE(r.warnings.first(), u"This drive is NTFS. The prefix works there only as long as it stays mounted "
                                 "this way; a Linux file system is safer."_s);
    QVERIFY(PrefixCheck::checkParent(u"~/new"_s, m_context).warnings.first().contains(u"Prefixes work there"_s));
    m_context.fileSystem = [](const QString &) { return QByteArray("ntfs3"); };
    QCOMPARE(PrefixCheck::check(u"~/new"_s, m_context).warnings.size(), 1);

    m_context.fileSystem = [](const QString &) { return QByteArray("ext4"); };
    makePrefix(home(u"run"_s), Layout::Steam);
    writeFile(home(u"run/version"_s), "9.0-200\n");
    // The game's Proton not known: nothing to say.
    QVERIFY(PrefixCheck::check(u"~/run"_s, m_context).warnings.isEmpty());
    m_context.protonName = u"GE-Proton10-4"_s;
    m_context.protonVersion = u"GE-Proton10-4"_s;
    r = PrefixCheck::check(u"~/run"_s, m_context);
    QVERIFY(r.ok());
    QCOMPARE(r.warnings,
             QStringList{u"This prefix was last used with Proton 9.0-200. Running it with GE-Proton10-4 rewrites it."_s});
    m_context.protonVersion = u"9.0-200"_s;
    QVERIFY(PrefixCheck::check(u"~/run"_s, m_context).warnings.isEmpty());

    // A newer release than the game's is said to be one; another build of the same release isn't.
    m_context.protonName = u"Proton 9.0-4"_s;
    writeFile(home(u"run/version"_s), "10.0-100\n");
    QCOMPARE(PrefixCheck::check(u"~/run"_s, m_context).warnings,
             QStringList{u"This prefix was last used with a newer Proton (10.0) than Proton 9.0-4. Running it "
                         "rewrites it, and the game may not start."_s});
    writeFile(home(u"run/version"_s), "9.0-300\n");
    QCOMPARE(PrefixCheck::check(u"~/run"_s, m_context).warnings,
             QStringList{u"This prefix was last used with Proton 9.0-300. Running it with Proton 9.0-4 rewrites it."_s});
    writeFile(home(u"run/version"_s), "GE-Proton10-4\n");
    QCOMPARE(PrefixCheck::check(u"~/run"_s, m_context).warnings,
             QStringList{u"This prefix was last used with GE-Proton10-4. Running it with Proton 9.0-4 rewrites it."_s});
}

void PrefixCheckTest::parentFolder()
{
    writeFile(home(u"prefixes/notes.txt"_s), "x");
    PrefixCheck::Result r = PrefixCheck::checkParent(u"~/prefixes"_s, m_context);
    QCOMPARE(r.problem, QString());
    QCOMPARE(r.folder, home(u"prefixes"_s));
    QCOMPARE(PrefixCheck::checkParent(u"~/new/prefixes"_s, m_context).problem, QString());
    // It may hold the library, being allowed to hold anything.
    QCOMPARE(PrefixCheck::checkParent(u"~/.local/share"_s, m_context).problem, QString());
    QVERIFY(!PrefixCheck::checkParent(u"~/.local/share/lattis/p"_s, m_context).ok());
    QVERIFY(!PrefixCheck::checkParent(u"~/.local/share/Steam/p"_s, m_context).ok());
    makePrefix(home(u"one"_s), Layout::Steam);
    QCOMPARE(PrefixCheck::checkParent(u"~/one"_s, m_context).problem,
             u"That folder is a prefix itself. Choose the folder to keep prefixes in."_s);
    QVERIFY(!PrefixCheck::checkParent(u"~/one/pfx/drive_c/p"_s, m_context).ok());
}

void PrefixCheckTest::created()
{
    QStringList made;
    QCOMPARE(PrefixCheck::create(home(u"a/b/c"_s), &made), QString());
    QCOMPARE(made, (QStringList{home(u"a"_s), home(u"a/b"_s), home(u"a/b/c"_s)}));
    QCOMPARE(PrefixCheck::create(home(u"a/b/c"_s), &made), QString());
    QVERIFY(made.isEmpty());
    writeFile(home(u"a/keep"_s), "x");
    PrefixCheck::removeCreated({home(u"a"_s), home(u"a/b"_s), home(u"a/b/c"_s)});
    QCOMPARE(entries(home(u"a"_s)), QStringList{u"keep"_s});
    QVERIFY(!PrefixCheck::create(home(u"a/keep/b"_s)).isEmpty());

    QVERIFY(GamePrefix::available(home(u"a"_s)));
    QVERIFY(GamePrefix::available(home(u"a/new"_s)));
    QVERIFY(!GamePrefix::available(home(u"gone/new"_s)));
    QVERIFY(!GamePrefix::available(home(u"a/keep"_s)));
    QVERIFY(QFile::link(home(u"unmounted"_s), home(u"dangling"_s)));
    QVERIFY(!GamePrefix::available(home(u"dangling"_s)));
}

void PrefixCheckTest::names_data()
{
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("name");
    QTest::newRow("plain") << u"Hollow Knight"_s << u"Hollow Knight"_s;
    QTest::newRow("kept") << u"Belmont's $100% (Café) `2`"_s << u"Belmont's $100% (Café) `2`"_s;
    QTest::newRow("windows") << u"Castlevania: A/B \\ C? <D> \"E\" |*"_s << u"Castlevania A B C D E"_s;
    QTest::newRow("dots") << u"../.hidden. "_s << u"hidden"_s;
    QTest::newRow("nothing") << u" ... "_s << QString();
    QTest::newRow("command") << u"A %command% B\nC"_s << u"A B C"_s;
    QTest::newRow("long") << QString(300, u'é') << QString(100, u'é');
}

void PrefixCheckTest::names()
{
    QFETCH(QString, title);
    QFETCH(QString, name);
    QCOMPARE(PrefixCheck::folderName(title), name);
}

void PrefixCheckTest::freeNames()
{
    QCOMPARE(PrefixCheck::freeFolder(m_home, u"Game"_s, {}), home(u"Game"_s));
    QVERIFY(QDir().mkpath(home(u"Game"_s)));
    QCOMPARE(PrefixCheck::freeFolder(m_home, u"Game"_s, {}), home(u"Game-2"_s));
    // Another game's, though not made.
    QCOMPARE(PrefixCheck::freeFolder(m_home, u"Game"_s, {home(u"Game-2"_s)}), home(u"Game-3"_s));
}

void PrefixCheckTest::whatMayBeDeleted_data()
{
    QTest::addColumn<int>("layout");
    // Added to a prefix of that layout: files, folders (ending in /) and links ("name>target").
    QTest::addColumn<QStringList>("added");
    QTest::addColumn<QString>("why");
    const int steam = int(Layout::Steam), umu = int(Layout::Umu), wine = int(Layout::Wine);
    const QStringList proton{u"config_info"_s, u"pfx.lock"_s, u"tracked_files"_s, u"version"_s, u"upscaler_files"_s};
    const QStringList wines{u".update-timestamp"_s, u"creation_sync_guard"_s, u"dosdevices/"_s, u"system.reg.old"_s,
                            u"user.reg"_s,          u"userdef.reg"_s,         u"gstreamer-1.0/"_s,
                            u"installed_games"_s,   u"shadercache/"_s,        u"winetricks.log"_s};
    const auto other = [](const QString &name) { return u"it holds “%1”, which Proton didn't put there"_s.arg(name); };

    QTest::newRow("Steam, Proton's own") << steam << proton << QString();
    QTest::newRow("Steam, after a run with umu") << steam << QStringList{u"gstreamer-1.0/"_s, u"shadercache/"_s}
                                                 << QString();
    QTest::newRow("a link named gstreamer-1.0 in Steam's layout") << steam << QStringList{u"gstreamer-1.0>/"_s}
                                                                  << other(u"gstreamer-1.0"_s);
    QTest::newRow("umu, with a Wine prefix's own") << umu << proton + wines << QString();
    QTest::newRow("a Wine prefix has no pfx/drive_c") << wine << QStringList() << u"there's no pfx/drive_c in it"_s;
    QTest::newRow("an extra file") << steam << QStringList{u"screenshots"_s} << other(u"screenshots"_s);
    QTest::newRow("an extra folder, umu") << umu << QStringList{u"backup/"_s} << other(u"backup"_s);
    QTest::newRow("a hidden file") << steam << QStringList{u".notes"_s} << other(u".notes"_s);
    QTest::newRow("a broken link") << steam << QStringList{u"gone>nowhere"_s} << other(u"gone"_s);
    QTest::newRow("a Wine prefix's file in Steam's layout") << steam << QStringList{u"user.reg"_s} << other(u"user.reg"_s);
    QTest::newRow("a second drive_c in Steam's layout") << steam << QStringList{u"drive_c/"_s} << other(u"drive_c"_s);
    QTest::newRow("a folder named as a file") << steam << QStringList{u"version/"_s} << other(u"version"_s);
    QTest::newRow("a file named as a folder") << steam << QStringList{u"shadercache"_s} << other(u"shadercache"_s);
    QTest::newRow("a link named as Proton's") << umu << QStringList{u"dosdevices>/"_s} << other(u"dosdevices"_s);
    QTest::newRow("two others") << steam << QStringList{u"b"_s, u"a"_s}
                                << u"it holds “a” and 1 other thing(s) Proton didn't put there"_s;
}

void PrefixCheckTest::whatMayBeDeleted()
{
    QFETCH(int, layout);
    QFETCH(QStringList, added);
    QFETCH(QString, why);
    const QString folder = home(u"prefix"_s);
    makePrefix(folder, Layout(layout));
    for (const QString &entry : std::as_const(added)) {
        if (entry.contains(u'>'))
            QVERIFY(QFile::link(entry.section(u'>', 1), folder + u'/' + entry.section(u'>', 0, 0)));
        else if (entry.endsWith(u'/'))
            QVERIFY(QDir().mkpath(folder + u'/' + entry));
        else
            writeFile(folder + u'/' + entry, "x");
    }
    QCOMPARE(PrefixCheck::removalRefusal(folder), why);
    QCOMPARE(PrefixCheck::removalRefusal(home(u"nothing"_s)), u"Lattis can't read it"_s);

    // A pfx leading anywhere else is no prefix of this folder's.
    QVERIFY(QDir().mkpath(home(u"elsewhere/drive_c"_s)));
    QVERIFY(QDir().mkpath(home(u"linked"_s)));
    QVERIFY(QFile::link(home(u"elsewhere"_s), home(u"linked/pfx"_s)));
    QCOMPARE(PrefixCheck::removalRefusal(home(u"linked"_s)), u"it holds “pfx”, which Proton didn't put there"_s);
}

QTEST_GUILESS_MAIN(PrefixCheckTest)
#include "prefixcheck_test.moc"
