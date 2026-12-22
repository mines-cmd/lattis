#include "notificationlogic.h"

#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace NotificationPlace;

class NotificationsTest : public QObject
{
    Q_OBJECT

private slots:
    void placeResolution_data();
    void placeResolution();
    void fallbackNote();
    void tooltip();
    void recentRoundTrip();
    void recentCap();
    void recentPrunesOldEntries();
    void recentDismissAndClear();
    void recentSkipsBrokenFile();
    void relativeTimes();
};

void NotificationsTest::placeResolution_data()
{
    QTest::addColumn<QString>("choice");
    QTest::addColumn<bool>("toolbarOn");
    QTest::addColumn<bool>("toolbarBellHidden");
    QTest::addColumn<bool>("railHidden");
    QTest::addColumn<bool>("railBellHidden");
    QTest::addColumn<QString>("place");

    // Every combination of the four switches, for each choice.
    for (const QString &choice : {kAuto, kToolbar, kRail, kLogo}) {
        for (int bits = 0; bits < 16; ++bits) {
            const bool toolbarOn = bits & 1;
            const bool toolbarBellHidden = bits & 2;
            const bool railHidden = bits & 4;
            const bool railBellHidden = bits & 8;
            const bool bar = toolbarOn && !toolbarBellHidden;
            const bool rail = !railHidden && !railBellHidden;
            // The chosen place first, then toolbar, rail, logo menu.
            QStringList order = {kToolbar, kRail, kLogo};
            if (choice != kAuto) {
                order.removeOne(choice);
                order.prepend(choice);
            }
            QString expected;
            for (const QString &p : std::as_const(order)) {
                if ((p == kToolbar && bar) || (p == kRail && rail) || p == kLogo) {
                    expected = p;
                    break;
                }
            }
            QTest::addRow("%s toolbar=%d barHidden=%d railHidden=%d railBellHidden=%d", qPrintable(choice), toolbarOn,
                          toolbarBellHidden, railHidden, railBellHidden)
                << choice << toolbarOn << toolbarBellHidden << railHidden << railBellHidden << expected;
        }
    }
}

void NotificationsTest::placeResolution()
{
    QFETCH(QString, choice);
    QFETCH(bool, toolbarOn);
    QFETCH(bool, toolbarBellHidden);
    QFETCH(bool, railHidden);
    QFETCH(bool, railBellHidden);
    QFETCH(QString, place);
    const Result r = resolve({choice, toolbarOn, toolbarBellHidden, railHidden, railBellHidden});
    QCOMPARE(r.place, place);
    // The note says so exactly when the bell isn't where the user chose.
    QCOMPARE(r.note.isEmpty(), choice == kAuto || choice == place);
}

void NotificationsTest::fallbackNote()
{
    QCOMPARE(resolve({kToolbar, false, false, false, false}).note,
             QStringLiteral("The toolbar is off, so the bell is in the rail for now."));
    QCOMPARE(resolve({kToolbar, true, true, false, false}).note,
             QStringLiteral("The toolbar is off, so the bell is in the rail for now."));
    QCOMPARE(resolve({kToolbar, false, false, true, false}).note,
             QStringLiteral("The toolbar is off, so the bell is in the logo menu for now."));
    QCOMPARE(resolve({kRail, true, false, true, false}).note,
             QStringLiteral("The rail is off, so the bell is in the toolbar for now."));
    QCOMPARE(resolve({kRail, false, false, false, true}).note,
             QStringLiteral("The rail is off, so the bell is in the logo menu for now."));
    QVERIFY(resolve({kLogo, true, false, false, false}).note.isEmpty());
    QVERIFY(resolve({kAuto, false, false, true, false}).note.isEmpty());
    // A value nobody can write falls back to Automatic.
    QCOMPARE(resolve({QStringLiteral("bar"), true, false, false, false}), (Result{kToolbar, {}}));
}

void NotificationsTest::tooltip()
{
    using NotificationText::tooltip;
    QCOMPARE(tooltip(0, 0, 0, 0), QStringLiteral("Notifications: All caught up"));
    QCOMPARE(tooltip(2, 0, 5, 1), QStringLiteral("Notifications: 2 need you, 5 updates, 1 import to tidy up"));
    QCOMPARE(tooltip(1, 0, 1, 2), QStringLiteral("Notifications: 1 needs you, 1 update, 2 imports to tidy up"));
    QCOMPARE(tooltip(0, 0, 3, 0), QStringLiteral("Notifications: 3 updates"));
    QCOMPARE(tooltip(0, 2, 1, 0), QStringLiteral("Notifications: 2 friends wrote, 1 update"));
    QCOMPARE(tooltip(1, 1, 0, 0), QStringLiteral("Notifications: 1 needs you, 1 friend wrote"));
}

namespace {
constexpr qint64 kNow = 1'800'000'000'000;
constexpr qint64 kHour = 60 * 60 * 1000;

RecentEntry entry(const QString &title, qint64 at = 0)
{
    RecentEntry e;
    e.kind = QStringLiteral("updated");
    e.icon = QStringLiteral("check");
    e.title = title;
    e.detail = QStringLiteral("Emulator");
    e.at = at;
    return e;
}
}

void NotificationsTest::recentRoundTrip()
{
    QTemporaryDir dir;
    const QString path = RecentStore::path(dir.path());
    RecentStore store;
    RecentEntry first = entry(QStringLiteral("Updated Dolphin to 2503"), kNow - 5 * 60 * 1000);
    first.notesRef = QStringLiteral("dolphin|2503");
    first.notes = QStringLiteral("## Highlights\n- Faster shaders\n\n\"quoted\" line");
    first.notesUrl = QStringLiteral("https://example.invalid/dolphin/releases");
    first.image = QStringLiteral("file:///tmp/dolphin.png");
    store.add(first, kNow - 5 * 60 * 1000);
    store.add(entry(QStringLiteral("Closed Steam, \"changes\" written\nnow")), kNow);
    QString error;
    QVERIFY(store.save(path, &error));
    QVERIFY2(error.isEmpty(), qPrintable(error));

    RecentStore loaded;
    const auto result = loaded.load(path, kNow);
    QVERIFY(result.ok);
    QVERIFY(result.warnings.isEmpty());
    QCOMPARE(loaded.entries(), store.entries());
    QCOMPARE(loaded.entries().size(), 2);
    // Newest first, with everything kept.
    QCOMPARE(loaded.entries().first().title, QStringLiteral("Closed Steam, \"changes\" written\nnow"));
    QCOMPARE(loaded.entries().last().notesRef, QStringLiteral("dolphin|2503"));
    QCOMPARE(loaded.entries().last().notes, first.notes);
    QCOMPARE(loaded.entries().last().image, first.image);
    QCOMPARE(loaded.entries().last().notesUrl, first.notesUrl);
    QCOMPARE(loaded.entries().last().at, kNow - 5 * 60 * 1000);

    // A new entry after loading still sorts above what was kept.
    const QString id = loaded.add(entry(QStringLiteral("Newer")), kNow);
    QCOMPARE(loaded.entries().first().id, id);
    QVERIFY(id.toLongLong() > loaded.entries().at(1).id.toLongLong());

    // No file: empty, and not a failure.
    RecentStore none;
    QVERIFY(none.load(dir.filePath(QStringLiteral("nothing.toml")), kNow).ok);
    QVERIFY(none.entries().isEmpty());
}

void NotificationsTest::recentCap()
{
    RecentStore store;
    for (int i = 0; i < RecentStore::kMax + 5; ++i)
        store.add(entry(QStringLiteral("Event %1").arg(i)), kNow);
    QCOMPARE(store.entries().size(), RecentStore::kMax);
    QCOMPARE(store.entries().first().title, QStringLiteral("Event 24"));
    // The oldest five went.
    QCOMPARE(store.entries().last().title, QStringLiteral("Event 5"));

    QTemporaryDir dir;
    const QString path = RecentStore::path(dir.path());
    QString error;
    QVERIFY(store.save(path, &error));
    RecentStore loaded;
    loaded.load(path, kNow);
    QCOMPARE(loaded.entries().size(), RecentStore::kMax);
    QCOMPARE(loaded.entries(), store.entries());
}

void NotificationsTest::recentPrunesOldEntries()
{
    RecentStore store;
    store.add(entry(QStringLiteral("Old"), kNow - 25 * kHour), kNow - 25 * kHour);
    store.add(entry(QStringLiteral("Edge"), kNow - 24 * kHour), kNow - 24 * kHour);
    store.add(entry(QStringLiteral("Recent"), kNow - kHour), kNow - kHour);
    QTemporaryDir dir;
    const QString path = RecentStore::path(dir.path());
    QString error;
    QVERIFY(store.save(path, &error));

    // Loading drops what is more than a day old; exactly a day stays.
    RecentStore loaded;
    QVERIFY(loaded.load(path, kNow).ok);
    QCOMPARE(loaded.entries().size(), 2);
    QCOMPARE(loaded.entries().at(0).title, QStringLiteral("Recent"));
    QCOMPARE(loaded.entries().at(1).title, QStringLiteral("Edge"));

    QVERIFY(!loaded.prune(kNow));
    QVERIFY(loaded.prune(kNow + 1));
    QCOMPARE(loaded.entries().size(), 1);

    RecentStore later;
    later.load(path, kNow + 30 * kHour);
    QVERIFY(later.entries().isEmpty());
}

void NotificationsTest::recentDismissAndClear()
{
    RecentStore store;
    const QString a = store.add(entry(QStringLiteral("A")), kNow);
    const QString b = store.add(entry(QStringLiteral("B")), kNow);
    QVERIFY(a != b);
    QVERIFY(!store.dismiss(QStringLiteral("nope")));
    QVERIFY(store.dismiss(a));
    QCOMPARE(store.entries().size(), 1);
    QCOMPARE(store.entries().first().id, b);
    QVERIFY(store.clear());
    QVERIFY(store.entries().isEmpty());
    QVERIFY(!store.clear());
}

void NotificationsTest::recentSkipsBrokenFile()
{
    QTemporaryDir dir;
    const QString path = RecentStore::path(dir.path());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("[1]\ntitle = \"No time\"\n\n[2]\ntitle = \"Fine\"\nat = \"1799999999000\"\n\nnot toml");
    file.close();
    RecentStore store;
    const auto result = store.load(path, kNow);
    QVERIFY(!result.ok);
    QVERIFY(!result.warnings.isEmpty());
    QVERIFY(store.entries().isEmpty());
}

void NotificationsTest::relativeTimes()
{
    using NotificationTime::relative;
    QCOMPARE(relative(kNow, kNow), QStringLiteral("Just now"));
    QCOMPARE(relative(kNow - 59'000, kNow), QStringLiteral("Just now"));
    QCOMPARE(relative(kNow - 2 * 60'000, kNow), QStringLiteral("2 min ago"));
    QCOMPARE(relative(kNow - kHour, kNow), QStringLiteral("1 h ago"));
    QCOMPARE(relative(kNow - 5 * kHour - 1000, kNow), QStringLiteral("5 h ago"));
    QCOMPARE(relative(kNow - 24 * kHour, kNow), QStringLiteral("Yesterday"));
    QCOMPARE(relative(kNow + 5000, kNow), QStringLiteral("Just now"));
}

QTEST_MAIN(NotificationsTest)
#include "notifications_test.moc"
