#include "devicesync.h"
#include "testfiles.h"

#include <QDir>
#include <QTemporaryDir>
#include <QtTest>

using PlayHistory::File;
using PlayHistory::Session;

namespace {
QDateTime at(int hour, int minute, int day = 20)
{
    return QDateTime(QDate(2026, 12, day), QTime(hour, minute), QTimeZone::UTC);
}

Session local(const QDateTime &end, int minutes, const QDateTime &from = {}, bool merged = false)
{
    Session s;
    s.end = end;
    s.minutes = minutes;
    s.from = from;
    s.merged = merged;
    return s;
}

Session remote(const QString &device, const QDateTime &end, int minutes)
{
    Session s = local(end, minutes);
    s.device = device;
    return s;
}

QList<std::pair<QDateTime, int>> shape(const File &file, const QString &device = QStringLiteral("*"))
{
    QList<std::pair<QDateTime, int>> out;
    for (const Session &s : file.sessions) {
        if (device == QLatin1String("*") || s.device == device)
            out.append({s.end, s.minutes});
    }
    return out;
}
}

class DeviceSyncTest : public QObject
{
    Q_OBJECT

private slots:
    void diffKeepsWindows();
    void seenTimesRoundTrip();
    void fromRoundTripsInTheFile();
    void sessionsThenTotal();
    void totalThenSessions();
    void bothDevicesPlayInOneWindow();
    void moreRemoteMinutesThanGrowth();
    void deletedLocalSessionLeavesRemote();
    void sessionWithoutFromIsNeverExplained();
    void windowEdges();
    void renamingKeepsSessions();
    void sameNamesGetSuffixes();
    void deviceIdIsKept();
    void settingsParse();
    void exportKeepsOnlyOwnDiffSessionsFromSince();
    void syncGameEndToEnd();
    void unreadableDevicesAreSkipped();
    void shownHistoryAndNames();
    void tombstonesHideSessionsEverywhere();
    void savingTheSettings();
};

void DeviceSyncTest::diffKeepsWindows()
{
    using PlayHistory::SteamPlayed;
    const qint64 played = at(11, 32).toSecsSinceEpoch();

    // First sight stamps the total; no session.
    PlayHistory::SteamDiff d = PlayHistory::diffSteam({}, {SteamPlayed{"steam-1", 100, played}}, false, at(9, 0));
    QVERIFY(d.sessions.isEmpty());
    QCOMPARE(d.times.value("steam-1"), at(9, 0));

    // The session's window starts at the previous stamp; the stamp moves to now.
    d = PlayHistory::diffSteam(d.seen, {SteamPlayed{"steam-1", 110, played}}, false, at(12, 0), d.times);
    QCOMPARE(d.sessions.size(), 1);
    QCOMPARE(d.sessions.at(0).session.from, at(9, 0));
    QCOMPARE(d.times.value("steam-1"), at(12, 0));

    // A total that didn't change keeps its stamp and isn't a change.
    d = PlayHistory::diffSteam(d.seen, {SteamPlayed{"steam-1", 110, played}}, false, at(13, 0), d.times);
    QVERIFY(!d.changed);
    QCOMPARE(d.times.value("steam-1"), at(12, 0));

    // A total from before times were kept gets one, and its first session has no window.
    d = PlayHistory::diffSteam({{"steam-2", 5}}, {SteamPlayed{"steam-2", 5, played}}, false, at(9, 0));
    QVERIFY(d.changed);
    QCOMPARE(d.times.value("steam-2"), at(9, 0));
    d = PlayHistory::diffSteam({{"steam-2", 5}}, {SteamPlayed{"steam-2", 9, played}}, false, at(10, 0));
    QVERIFY(!d.sessions.at(0).session.from.isValid());

    // Without a time (the old callers) nothing is stamped.
    d = PlayHistory::diffSteam({{"steam-3", 5}}, {SteamPlayed{"steam-3", 9, played}}, false);
    QVERIFY(d.times.isEmpty());
    QVERIFY(!d.sessions.at(0).session.from.isValid());
}

void DeviceSyncTest::seenTimesRoundTrip()
{
    QTemporaryDir dir;
    const PlayHistory::SeenTotals totals{{"39734273", {{"steam-1", 100}, {"steam-2", 7}}}};
    const PlayHistory::SeenTimes times{{"39734273", {{"steam-1", at(9, 0)}}}};
    QCOMPARE(PlayHistory::writeSeen(dir.path(), totals, times), QString());

    PlayHistory::SeenTimes back;
    const Parsed<PlayHistory::SeenTotals> read = PlayHistory::readSeen(dir.path(), &back);
    QVERIFY(read.ok);
    QVERIFY(read.warnings.isEmpty());
    QCOMPARE(read.value, totals);
    QCOMPARE(back, times);

    // An old file of plain numbers still reads, with no times.
    writeFile(PlayHistory::seenPath(dir.path()), "[\"1\"]\n\"steam-1\" = 5\n");
    back.clear();
    QCOMPARE(PlayHistory::readSeen(dir.path(), &back).value.value("1").value("steam-1"), 5);
    QVERIFY(back.isEmpty());
}

void DeviceSyncTest::fromRoundTripsInTheFile()
{
    const Parsed<File> parsed = PlayHistory::parse(
        "[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\nfrom = 2026-12-20T09:00:00Z\n", QStringLiteral("x"));
    QVERIFY(parsed.ok);
    QVERIFY(parsed.warnings.isEmpty());
    QCOMPARE(parsed.value.sessions.at(0).from, at(9, 0));

    // A published file carries no window.
    QTemporaryDir dir;
    const QString file = dir.filePath("out.toml");
    QCOMPARE(PlayHistory::writeSessions(file, parsed.value.sessions), QString());
    QVERIFY(!readFile(file).contains("from"));
    QCOMPARE(PlayHistory::parse(readFile(file), file).value.sessions.size(), 1);
    QCOMPARE(PlayHistory::writeSessions(file, {}), QString());
    QVERIFY(!QFileInfo::exists(file));
}

void DeviceSyncTest::sessionsThenTotal()
{
    // The laptop's file is here first: shown as it is. Steam's growth then arrives and is explained by it.
    File none;
    const QList<Session> others{remote("laptop", at(11, 32), 10)};
    File shown = PlayHistory::explain(none, others);
    QCOMPARE(shape(shown), (QList<std::pair<QDateTime, int>>{{at(11, 32), 10}}));
    QCOMPARE(shown.sessions.at(0).device, QStringLiteral("laptop"));

    File withTotal;
    withTotal.sessions = {local(at(11, 32), 10, at(9, 0))};
    shown = PlayHistory::explain(withTotal, others);
    QCOMPARE(shown.sessions.size(), 1);
    QCOMPARE(shown.sessions.at(0).device, QStringLiteral("laptop"));
    QCOMPARE(shown.sessions.at(0).minutes, 10);
}

void DeviceSyncTest::totalThenSessions()
{
    // Steam's total first: the local session shows as it is until the laptop's file arrives.
    File file;
    file.sessions = {local(at(11, 32), 10, at(9, 0)), local(at(15, 0), 20, at(12, 0), true)};
    File shown = PlayHistory::explain(file, {});
    QCOMPARE(shape(shown), (QList<std::pair<QDateTime, int>>{{at(11, 32), 10}, {at(15, 0), 20}}));
    QVERIFY(shown.sessions.at(1).merged);
    QVERIFY(!shown.sessions.at(0).merged);

    // A partly explained one keeps its remainder, as a merged entry.
    shown = PlayHistory::explain(file, {remote("laptop", at(14, 50), 12)});
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{{at(11, 32), 10}, {at(15, 0), 8}}));
    QVERIFY(shown.sessions.at(2).merged);
    QCOMPARE(shape(shown, "laptop"), (QList<std::pair<QDateTime, int>>{{at(14, 50), 12}}));
}

void DeviceSyncTest::bothDevicesPlayInOneWindow()
{
    // 30 min here and 20 on the laptop in one window: 50 of growth, 20 explained.
    File file;
    file.sessions = {local(at(11, 0), 50, at(9, 0), true)};
    const File shown = PlayHistory::explain(file, {remote("laptop", at(10, 30), 20)});
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{{at(11, 0), 30}}));
    QCOMPARE(shape(shown, "laptop"), (QList<std::pair<QDateTime, int>>{{at(10, 30), 20}}));

    // Two devices.
    const File two = PlayHistory::explain(file, {remote("laptop", at(10, 30), 20), remote("deck", at(10, 0), 15)});
    QCOMPARE(shape(two, ""), (QList<std::pair<QDateTime, int>>{{at(11, 0), 15}}));
    QCOMPARE(two.sessions.size(), 3);
    QCOMPARE(two.sessions.at(0).device, QStringLiteral("deck"));
}

void DeviceSyncTest::moreRemoteMinutesThanGrowth()
{
    File file;
    file.sessions = {local(at(11, 0), 20, at(9, 0))};
    const File shown = PlayHistory::explain(file, {remote("laptop", at(10, 0), 30)});
    // The local session is used up (clamped), and the laptop's is shown whole.
    QCOMPARE(shape(shown), (QList<std::pair<QDateTime, int>>{{at(10, 0), 30}}));
    QCOMPARE(shown.sessions.at(0).device, QStringLiteral("laptop"));

    // Two remote sessions: the second is taken only for what is left.
    const File two = PlayHistory::explain(file, {remote("laptop", at(9, 30), 15), remote("laptop", at(10, 0), 15)});
    QCOMPARE(shape(two, ""), (QList<std::pair<QDateTime, int>>{}));
    QCOMPARE(two.sessions.size(), 2);
}

void DeviceSyncTest::deletedLocalSessionLeavesRemote()
{
    // The user deleted the local session: only the laptop's stays, and deleted minutes carry over.
    File file;
    file.deletedMinutes = 10;
    const File shown = PlayHistory::explain(file, {remote("laptop", at(10, 0), 10)});
    QCOMPARE(shown.deletedMinutes, 10);
    QCOMPARE(shown.sessions.size(), 1);
}

void DeviceSyncTest::sessionWithoutFromIsNeverExplained()
{
    File file;
    file.sessions = {local(at(11, 0), 20)};
    const File shown = PlayHistory::explain(file, {remote("laptop", at(10, 0), 20)});
    QCOMPARE(shown.sessions.size(), 2);
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{{at(11, 0), 20}}));
}

void DeviceSyncTest::windowEdges()
{
    File file;
    file.sessions = {local(at(11, 0), 10, at(9, 0))};
    // Ending exactly at `from` is outside; ending exactly at the end is inside.
    QCOMPARE(PlayHistory::explain(file, {remote("a", at(9, 0), 5)}).sessions.size(), 2);
    QCOMPARE(shape(PlayHistory::explain(file, {remote("a", at(9, 0), 5)}), ""),
             (QList<std::pair<QDateTime, int>>{{at(11, 0), 10}}));
    QCOMPARE(shape(PlayHistory::explain(file, {remote("a", at(11, 0), 5)}), ""),
             (QList<std::pair<QDateTime, int>>{{at(11, 0), 5}}));
    // Past the end: not this window's.
    QCOMPARE(shape(PlayHistory::explain(file, {remote("a", at(11, 1), 5)}), ""),
             (QList<std::pair<QDateTime, int>>{{at(11, 0), 10}}));
}

void DeviceSyncTest::renamingKeepsSessions()
{
    // Sessions carry the device's id, so a new name changes only the label.
    File file;
    file.sessions = {local(at(11, 0), 10, at(9, 0))};
    const File shown = PlayHistory::explain(file, {remote("id-1", at(10, 0), 10)});
    const auto names = [](const QString &name) {
        return DeviceSync::displayNames({{"id-1", name, {}}}).value("id-1");
    };
    QCOMPARE(shown.sessions.at(0).device, QStringLiteral("id-1"));
    QCOMPARE(names("thinkpad"), QStringLiteral("thinkpad"));
    QCOMPARE(names("laptop"), QStringLiteral("laptop"));
}

void DeviceSyncTest::sameNamesGetSuffixes()
{
    const QMap<QString, QString> names = DeviceSync::displayNames(
        {{"c", "fedora", {}}, {"a", "fedora", {}}, {"b", "deck", {}}, {"d", "fedora", {}}});
    QCOMPARE(names.value("a"), QStringLiteral("fedora"));
    QCOMPARE(names.value("c"), QStringLiteral("fedora (2)"));
    QCOMPARE(names.value("d"), QStringLiteral("fedora (3)"));
    QCOMPARE(names.value("b"), QStringLiteral("deck"));
}

void DeviceSyncTest::deviceIdIsKept()
{
    QTemporaryDir dir;
    const QString state = dir.filePath("state");
    const QString id = DeviceSync::deviceId(state);
    QVERIFY(!id.isEmpty());
    QCOMPARE(DeviceSync::deviceId(state), id);
    QVERIFY(QFileInfo::exists(state + "/device.toml"));
    QVERIFY(DeviceSync::deviceId(dir.filePath("other")) != id);
    QCOMPARE(DeviceSync::deviceId({}), QString());
    QVERIFY(!DeviceSync::defaultName().isEmpty());
}

void DeviceSyncTest::settingsParse()
{
    const Parsed<SyncSettings> s = parseSyncSettings(
        "[sync]\nfolder = \"~/Sync\"\ndevice_name = \" Basalt \"\nsince = 2026-12-24T10:00:00Z\n", QStringLiteral("s"),
        QStringLiteral("/home/me"));
    QVERIFY(s.ok);
    QVERIFY(s.warnings.isEmpty());
    QCOMPARE(s.value.folder, QStringLiteral("/home/me/Sync"));
    QCOMPARE(DeviceSync::thisName(s.value), QStringLiteral("Basalt"));
    QVERIFY(s.value.since.isValid());
    QVERIFY(s.value.enabled);
    QVERIFY(s.value.on());

    const SyncSettings off = parseSyncSettings("[sync]\nfolder = \"/srv\"\nenabled = false\n", QStringLiteral("s"), {}).value;
    QCOMPARE(off.folder, QStringLiteral("/srv"));
    QVERIFY(!off.on());
    const SyncSettings noFolder = parseSyncSettings("[sync]\nenabled = true\n", QStringLiteral("s"), {}).value;
    QVERIFY(noFolder.enabled);
    QVERIFY(!noFolder.on());
    QCOMPARE(parseSyncSettings("[sync]\nenabled = 1\n", QStringLiteral("s"), {}).warnings.size(), 1);

    const Parsed<SyncSettings> bad = parseSyncSettings("[sync]\nfolder = 3\nfolders = \"x\"\n", QStringLiteral("s"), {});
    QCOMPARE(bad.warnings.size(), 2);
    QVERIFY(bad.value.folder.isEmpty());
    QCOMPARE(parseSyncSettings("", QStringLiteral("s"), {}).value, SyncSettings());
    QCOMPARE(DeviceSync::thisName({}), DeviceSync::defaultName());
}

void DeviceSyncTest::exportKeepsOnlyOwnDiffSessionsFromSince()
{
    Session manual = local(at(12, 0), 5, at(8, 0));
    manual.manual = true;
    File file;
    file.sessions = {local(at(8, 0), 10, at(7, 0)), local(at(9, 0), 10), manual, local(at(11, 0), 10, at(9, 0)),
                     remote("laptop", at(10, 0), 10)};
    const QList<Session> out = DeviceSync::exportable(file, at(8, 30));
    QCOMPARE(out.size(), 1);
    QCOMPARE(out.at(0).end, at(11, 0));
    QVERIFY(DeviceSync::exportable(file, {}).isEmpty());
}

void DeviceSyncTest::syncGameEndToEnd()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QString state = dir.filePath("state");
    const QString folder = dir.filePath("shared");
    const QString game = QStringLiteral("steam-2527160");
    QDir().mkpath(data);

    // Off until a folder is set.
    QCOMPARE(DeviceSync::syncGame(data, state, game, nullptr), QString());
    QVERIFY(!QFileInfo::exists(folder));

    writeFile(data + "/settings.toml",
              QByteArray("[sync]\nfolder = \"") + folder.toUtf8()
                  + "\"\ndevice_name = \"Basalt\"\nsince = 2026-12-01T00:00:00Z\n");
    QCOMPARE(PlayHistory::append(data, game, local(at(11, 32), 10, at(9, 0))), QString());
    QCOMPARE(PlayHistory::append(data, game, local(at(15, 0), 20, at(12, 0), true)), QString());
    // The laptop's own record of the first session.
    writeFile(DeviceSync::historyFile(folder, "laptop-id", game), "[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\n");
    writeFile(DeviceSync::deviceFolder(folder, "laptop-id") + "/device.toml",
              "name = \"thinkpad\"\nschema = 1\nwritten = 2026-12-20T11:40:00Z\n");

    QStringList log;
    QCOMPARE(DeviceSync::syncGame(data, state, game, &log), QString());
    QVERIFY2(log.isEmpty(), qPrintable(log.join('\n')));

    // This device publishes only what the laptop didn't play, with no window, and its own name.
    const QString id = DeviceSync::deviceId(state);
    const Parsed<File> mine = PlayHistory::parse(readFile(DeviceSync::historyFile(folder, id, game)), "mine");
    QVERIFY(mine.ok);
    QCOMPARE(shape(mine.value), (QList<std::pair<QDateTime, int>>{{at(15, 0), 20}}));
    QVERIFY(!mine.value.sessions.at(0).from.isValid());
    QVERIFY(readFile(DeviceSync::deviceFolder(folder, id) + "/device.toml").contains("Basalt"));

    // Nothing in the other device's folder changed.
    QCOMPARE(readFile(DeviceSync::historyFile(folder, "laptop-id", game)),
             QByteArray("[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\n"));

    // A game that isn't a Steam game is left alone.
    QCOMPARE(DeviceSync::syncGame(data, state, "linux-game", nullptr), QString());
    QVERIFY(!QFileInfo::exists(DeviceSync::historyFile(folder, id, "linux-game")));

    // The laptop's session read back: the local one at 11:32 is explained by it.
    const QList<Session> others = DeviceSync::readOthers(folder, id, game, nullptr);
    QCOMPARE(others.size(), 1);
    QCOMPARE(others.at(0).device, QStringLiteral("laptop-id"));
    const File shown = PlayHistory::explain(PlayHistory::read(data, game).value, others);
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{{at(15, 0), 20}}));

    // Deleting the local session removes it from the export.
    QCOMPARE(PlayHistory::remove(data, game, at(15, 0), nullptr), QString());
    QCOMPARE(DeviceSync::syncGame(data, state, game, nullptr), QString());
    QVERIFY(!QFileInfo::exists(DeviceSync::historyFile(folder, id, game)));
}

void DeviceSyncTest::unreadableDevicesAreSkipped()
{
    QTemporaryDir dir;
    const QString folder = dir.path();
    const QString game = QStringLiteral("steam-1");
    writeFile(DeviceSync::deviceFolder(folder, "good") + "/device.toml", "name = \"a\"\nschema = 1\n");
    writeFile(DeviceSync::historyFile(folder, "good", game), "[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\n");
    writeFile(DeviceSync::deviceFolder(folder, "future") + "/device.toml", "name = \"b\"\nschema = 2\n");
    writeFile(DeviceSync::historyFile(folder, "future", game), "[[session]]\nend = 2026-12-20T12:00:00Z\nminutes = 10\n");
    writeFile(DeviceSync::deviceFolder(folder, "broken") + "/device.toml", "name = \"c\"\nschema = 1\n");
    writeFile(DeviceSync::historyFile(folder, "broken", game), "[[session]\n");
    writeFile(DeviceSync::deviceFolder(folder, "nodevice") + "/x", "x");
    writeFile(DeviceSync::historyFile(folder, "nodevice", game), "[[session]]\nend = 2026-12-20T13:00:00Z\nminutes = 10\n");
    writeFile(DeviceSync::deviceFolder(folder, "me") + "/device.toml", "name = \"me\"\nschema = 1\n");
    writeFile(DeviceSync::historyFile(folder, "me", game), "[[session]]\nend = 2026-12-20T14:00:00Z\nminutes = 10\n");

    QStringList log;
    const QList<Session> others = DeviceSync::readOthers(folder, "me", game, &log);
    QCOMPARE(others.size(), 1);
    QCOMPARE(others.at(0).device, QStringLiteral("good"));
    QVERIFY(log.size() >= 2);
    QVERIFY(DeviceSync::readOthers(folder, "me", "linux-x", nullptr).isEmpty());
    QVERIFY(DeviceSync::readOthers({}, "me", game, nullptr).isEmpty());
    QCOMPARE(DeviceSync::readDevices(folder, "me", nullptr).size(), 2);
}

void DeviceSyncTest::shownHistoryAndNames()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QString state = dir.filePath("state");
    const QString folder = dir.filePath("shared");
    const QString game = QStringLiteral("steam-2527160");
    QDir().mkpath(data);

    // Off: no context, no device file made, the history as it is.
    QVERIFY(!DeviceSync::context(data, state).on());
    QVERIFY(!QFileInfo::exists(state + "/device.toml"));
    File own;
    own.sessions = {local(at(11, 32), 10, at(9, 0))};
    QCOMPARE(DeviceSync::shown({}, game, own, nullptr).sessions.size(), 1);

    writeFile(data + "/settings.toml",
              QByteArray("[sync]\nfolder = \"") + folder.toUtf8() + "\"\ndevice_name = \"fedora\"\n");
    const DeviceSync::Context sync = DeviceSync::context(data, state);
    QVERIFY(sync.on());
    QCOMPARE(sync.ownName, QStringLiteral("fedora"));
    writeFile(DeviceSync::historyFile(folder, "zzz", game),
              "[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\n");
    writeFile(DeviceSync::deviceFolder(folder, "zzz") + "/device.toml", "name = \"fedora\"\nschema = 1\n");

    // The other device's session explains the local one, which is gone.
    const File explained = DeviceSync::shown(sync, game, own, nullptr);
    QCOMPARE(explained.sessions.size(), 1);
    QCOMPARE(explained.sessions.at(0).device, QStringLiteral("zzz"));
    // Not a Steam game: untouched.
    QCOMPARE(DeviceSync::shown(sync, "linux-game", own, nullptr).sessions.at(0).device, QString());

    // Both devices are named fedora: the earlier id keeps the plain name.
    const QMap<QString, QString> names = DeviceSync::shownNames(sync, nullptr);
    QCOMPARE(names.size(), 2);
    const bool ownFirst = sync.ownId < QStringLiteral("zzz");
    QCOMPARE(names.value(sync.ownId), ownFirst ? QStringLiteral("fedora") : QStringLiteral("fedora (2)"));
    QCOMPARE(names.value("zzz"), ownFirst ? QStringLiteral("fedora (2)") : QStringLiteral("fedora"));
}

void DeviceSyncTest::tombstonesHideSessionsEverywhere()
{
    QTemporaryDir dir;
    const QString data = dir.filePath("data");
    const QString state = dir.filePath("state");
    const QString folder = dir.filePath("shared");
    const QString game = QStringLiteral("steam-2527160");
    QDir().mkpath(data);
    writeFile(data + "/settings.toml", QByteArray("[sync]\nfolder = \"") + folder.toUtf8() + "\"\n");
    writeFile(DeviceSync::historyFile(folder, "laptop", game),
              "[[session]]\nend = 2026-12-20T11:32:00Z\nminutes = 10\n\n[[session]]\nend = 2026-12-20T15:00:00Z\n"
              "minutes = 20\n");
    writeFile(DeviceSync::deviceFolder(folder, "laptop") + "/device.toml", "name = \"thinkpad\"\nschema = 1\n");

    // The local diff session grew by 30 minutes: the laptop's two sessions explain all of it.
    File own;
    own.sessions = {local(at(15, 5), 30, at(9, 0))};
    DeviceSync::Context sync = DeviceSync::context(data, state);
    QCOMPARE(DeviceSync::shown(sync, game, own, nullptr).sessions.size(), 2);

    // Deleting the laptop's first session: a tombstone in this device's folder, nothing in the laptop's.
    const Session gone = remote("laptop", at(11, 32), 10);
    QCOMPARE(DeviceSync::addTombstone(sync, {"laptop", game, gone.end}), QString());
    QCOMPARE(DeviceSync::addTombstone(sync, {"laptop", game, gone.end}), QString());
    QVERIFY(QFileInfo::exists(DeviceSync::tombstonesFile(folder, sync.ownId)));
    QVERIFY(!QFileInfo::exists(DeviceSync::tombstonesFile(folder, "laptop")));
    QCOMPARE(DeviceSync::readTombstones(folder, sync.ownId, nullptr).size(), 1);

    sync = DeviceSync::context(data, state);
    File shown = DeviceSync::shown(sync, game, own, nullptr);
    QCOMPARE(shape(shown, "laptop"), (QList<std::pair<QDateTime, int>>{{at(15, 0), 20}}));
    // The local session stays reduced by the 30 minutes the laptop explained, and the 10 hidden ones are counted
    // as deleted, so the total never turns into "Before history".
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{}));
    QCOMPARE(shown.deletedMinutes, 10);

    // Undo removes the tombstone, and the file with it.
    QCOMPARE(DeviceSync::removeTombstone(sync, {"laptop", game, gone.end}), QString());
    QVERIFY(!QFileInfo::exists(DeviceSync::tombstonesFile(folder, sync.ownId)));
    sync = DeviceSync::context(data, state);
    shown = DeviceSync::shown(sync, game, own, nullptr);
    QCOMPARE(shape(shown, "laptop").size(), 2);
    QCOMPARE(shown.deletedMinutes, 0);

    // A tombstone another device wrote hides this device's own session, and it drops out of the export.
    const QString other = QStringLiteral("zzz");
    writeFile(DeviceSync::deviceFolder(folder, other) + "/device.toml", "name = \"other\"\nschema = 1\n");
    writeFile(DeviceSync::tombstonesFile(folder, other),
              "[[tombstone]]\ndevice = \"" + sync.ownId.toUtf8() + "\"\ngame = \"" + game.toUtf8()
                  + "\"\nend = 2026-12-20T09:30:00Z\n");
    File mine;
    mine.sessions = {local(at(9, 30), 30, at(8, 0)), local(at(10, 30), 15, at(9, 31))};
    sync = DeviceSync::context(data, state);
    shown = DeviceSync::shown(sync, game, mine, nullptr);
    QCOMPARE(shape(shown, ""), (QList<std::pair<QDateTime, int>>{{at(10, 30), 15}}));
    QCOMPARE(shown.deletedMinutes, 30);
}

void DeviceSyncTest::savingTheSettings()
{
    QTemporaryDir dir;
    const QString file = dir.filePath("settings.toml");
    const QDateTime first(QDate(2026, 12, 24), QTime(12, 0), QTimeZone::UTC);

    // Turning it off with no file writes nothing.
    QCOMPARE(DeviceSync::saveFolder(file, "", first), QString());
    QVERIFY(!QFileInfo::exists(file));

    QCOMPARE(DeviceSync::saveFolder(file, " /srv/sync ", first), QString());
    SyncSettings settings = parseSyncSettings(readFile(file), "settings.toml", "/home/x").value;
    QCOMPARE(settings.folder, QStringLiteral("/srv/sync"));
    QCOMPARE(settings.since, first);

    // Picked again later:  stays the first time's.
    QCOMPARE(DeviceSync::saveFolder(file, "/srv/other", first.addDays(3)), QString());
    settings = parseSyncSettings(readFile(file), "settings.toml", "/home/x").value;
    QCOMPARE(settings.folder, QStringLiteral("/srv/other"));
    QCOMPARE(settings.since, first);

    QCOMPARE(DeviceSync::saveDeviceName(file, "Laptop"), QString());
    QCOMPARE(parseSyncSettings(readFile(file), "settings.toml", "/home/x").value.deviceName, QStringLiteral("Laptop"));
    QCOMPARE(DeviceSync::saveDeviceName(file, ""), QString());
    QCOMPARE(parseSyncSettings(readFile(file), "settings.toml", "/home/x").value.deviceName, QString());

    // Off keeps the folder.
    QCOMPARE(DeviceSync::saveEnabled(file, false), QString());
    settings = parseSyncSettings(readFile(file), "settings.toml", "/home/x").value;
    QVERIFY(!settings.on());
    QCOMPARE(settings.folder, QStringLiteral("/srv/other"));
    QCOMPARE(DeviceSync::saveEnabled(file, true), QString());
    QVERIFY(parseSyncSettings(readFile(file), "settings.toml", "/home/x").value.on());

    QCOMPARE(DeviceSync::saveFolder(file, "", first), QString());
    QVERIFY(parseSyncSettings(readFile(file), "settings.toml", "/home/x").value.folder.isEmpty());
}

QTEST_GUILESS_MAIN(DeviceSyncTest)
#include "devicesync_test.moc"
