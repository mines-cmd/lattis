#include "problemsread.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <thread>

class ProblemsTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void loadedReplacesWhatTheSourceHad();
    void failedWritesStayUntilTheFileIsWritten();
    void savedWordsTheReason();
    void everySaveThatDidNotHappenIsCounted();
    void onlyFailedWritesCanBeDismissed();
    void theDotIsForWhatTheSourceSaysAndForFailedWrites();
    void namedFiles();
    void entriesMergeTheSameMessage();
    void entriesSplitOffTheFileAndLine();
    void otherThreads();
};

void ProblemsTest::init()
{
    Problems::instance()->clear();
}

void ProblemsTest::loadedReplacesWhatTheSourceHad()
{
    QSignalSpy changed(Problems::instance(), &Problems::changed);
    Problems::setLoaded("theme", {}, {}, {});
    QCOMPARE(changed.size(), 0);

    Problems::setLoaded("theme", {"one", "two"}, {}, {});
    Problems::setLoaded("library", {"three"}, {}, {});
    QCOMPARE(changed.size(), 2);
    QCOMPARE(Problems::instance()->count(), 3);

    Problems::setLoaded("theme", {"one", "two"}, {}, {});
    QCOMPARE(changed.size(), 2);

    Problems::setLoaded("theme", {"four"}, {}, {});
    QCOMPARE(problemsFrom("theme"), QStringList{"four"});
    QCOMPARE(problemsFrom("library"), QStringList{"three"});

    Problems::setLoaded("theme", {}, {}, {});
    Problems::setLoaded("library", {}, {}, {});
    QCOMPARE(Problems::instance()->count(), 0);
    QCOMPARE(changed.size(), 5);
}

void ProblemsTest::failedWritesStayUntilTheFileIsWritten()
{
    QSignalSpy changed(Problems::instance(), &Problems::changed);
    Problems::report("general", "/data/settings.toml", {});
    QCOMPARE(changed.size(), 0);

    Problems::report("general", "/data/settings.toml", "full disk");
    Problems::report("general", "/data//settings.toml", "full disk");
    QCOMPARE(changed.size(), 1);

    // A load says nothing about a write.
    Problems::setLoaded("general", {"a warning"}, {}, {});
    Problems::setLoaded("general", {}, {}, {});
    QCOMPARE(problemsFrom("general"), QStringList{"full disk"});

    // The newest failure of a file stands in for the one before, and the newest of all comes first.
    Problems::report("general", "/data/other.toml", "other");
    Problems::report("general", "/data/settings.toml", "still full");
    QCOMPARE(problemsFrom("general"), (QStringList{"still full", "other"}));

    // Another source's success leaves it.
    Problems::report("theme", "/data/settings.toml", {});
    QCOMPARE(Problems::instance()->count(), 2);

    Problems::report("general", "/data/settings.toml", {});
    QCOMPARE(problemsFrom("general"), QStringList{"other"});
}

void ProblemsTest::savedWordsTheReason()
{
    QCOMPARE(Problems::saved("general", "/data/settings.toml", "No space left"), QString("No space left"));
    QCOMPARE(problemsFrom("general", "/data/settings.toml"),
             QStringList{"Couldn't save settings.toml: No space left"});
    QCOMPARE(Problems::saved("general", "/data/settings.toml", {}), QString());
    QCOMPARE(Problems::instance()->count(), 0);
}

void ProblemsTest::everySaveThatDidNotHappenIsCounted()
{
    const Problems *problems = Problems::instance();
    int before = problems->failedSaves();
    const auto added = [&] { return problems->failedSaves() - std::exchange(before, problems->failedSaves()); };

    Problems::report("general", "/data/settings.toml", {});
    Problems::setLoaded("general", {"a warning"}, {}, {});
    QCOMPARE(added(), 0);

    Problems::report("general", "/data/settings.toml", "full disk");
    QCOMPARE(added(), 1);
    // The same failure again changes nothing in the list, but it is another save that didn't happen.
    Problems::report("general", "/data/settings.toml", "full disk");
    QCOMPARE(added(), 1);

    // A refusal wrote nothing on purpose: counted, not listed.
    Problems::refused();
    QCOMPARE(added(), 1);
    QCOMPARE(problems->count(), 2);

    std::thread([] { Problems::refused(); }).join();
    QTRY_COMPARE(problems->failedSaves(), before + 1);
}

void ProblemsTest::onlyFailedWritesCanBeDismissed()
{
    Problems *problems = Problems::instance();
    Problems::report("general", "/data/settings.toml", "full disk");
    Problems::report("theme", "/data/themes/a.toml", "full disk");
    Problems::report("library", "/data/library/a.toml", "read only");
    Problems::report("library", "/data/library/b.toml", "found and failed");
    Problems::setLoaded("library", {"found and failed", "found"}, {}, {});
    const auto dismissable = [&] {
        QStringList out;
        for (const QVariant &entry : problems->entries()) {
            if (entry.toMap().value("dismissable").toBool())
                out.append(entry.toMap().value("message").toString());
        }
        return out;
    };
    // What a read also found would be back with the next read.
    QCOMPARE(dismissable(), (QStringList{"read only", "full disk"}));

    QSignalSpy changed(problems, &Problems::changed);
    problems->dismiss("found");
    problems->dismiss("found and failed");
    problems->dismiss("no such message");
    QCOMPARE(changed.size(), 0);
    QCOMPARE(problems->count(), 4);

    // Every failed write that says the same goes with its one row.
    problems->dismiss("full disk");
    QCOMPARE(changed.size(), 1);
    QCOMPARE(problemsFrom("general"), QStringList());
    QCOMPARE(problemsFrom("theme"), QStringList());
    QCOMPARE(problems->count(), 3);

    // The next failure is listed again.
    Problems::report("general", "/data/settings.toml", "full disk");
    QCOMPARE(problemsFrom("general"), QStringList{"full disk"});
    QCOMPARE(dismissable().first(), QString("full disk"));
}

void ProblemsTest::theDotIsForWhatTheSourceSaysAndForFailedWrites()
{
    Problems *problems = Problems::instance();
    QSignalSpy changed(problems, &Problems::changed);
    Problems::setLoaded("library", {"ignored line", "unreadable file"}, {}, {});
    QVERIFY(!problems->serious());
    QCOMPARE(problems->count(), 2);

    // The same messages, one of them now said to be serious.
    Problems::setLoaded("library", {"ignored line", "unreadable file"}, {"unreadable file", "not listed"}, {});
    QCOMPARE(changed.size(), 2);
    QVERIFY(problems->serious());
    QCOMPARE(seriousFrom("library"), QStringList{"unreadable file"});
    QCOMPARE(problems->count(), 2);

    Problems::setLoaded("library", {"ignored line"}, {}, {});
    QVERIFY(!problems->serious());

    Problems::report("general", "/data/settings.toml", "full disk");
    QVERIFY(problems->serious());
    QCOMPARE(seriousFrom("general"), QStringList{"full disk"});
    problems->dismiss("full disk");
    QVERIFY(!problems->serious());
    QCOMPARE(problems->count(), 1);

    Problems::report("general", "/data/settings.toml", "full disk");
    Problems::report("general", "/data/settings.toml", {});
    QVERIFY(!problems->serious());
}

void ProblemsTest::namedFiles()
{
    QTemporaryDir dir;
    QVERIFY(QDir(dir.path()).mkpath("library/games"));
    const QString game = dir.filePath("library/games/linux-supertuxkart.toml");
    QFile file(game);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    QCOMPARE(Problems::fileNamed(dir.path(), "library/games/linux-supertuxkart.toml:3: expected a value"), game);
    QCOMPARE(Problems::fileNamed(dir.path(), "library/games/gone.toml:3: expected a value"), QString());
    QCOMPARE(Problems::fileNamed(dir.path(), "Steam isn't found"), QString());

    Problems::setLoaded("library", {"library/games/linux-supertuxkart.toml:3: bad", "no file"}, {}, dir.path());
    Problems::setLoaded("steam_collections", {"unreadable"}, {}, dir.path(), game);
    const QList<Problems::Problem> all = Problems::instance()->all();
    QCOMPARE(all.size(), 3);
    QCOMPARE(all[0].file, game);
    QCOMPARE(all[1].file, QString());
    QCOMPARE(all[2].file, game);
}

void ProblemsTest::entriesMergeTheSameMessage()
{
    QTemporaryDir dir;
    const QString settings = dir.filePath("settings.toml");
    QFile file(settings);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    Problems::report("theme", dir.filePath("themes/gone.toml"), "could not create it");
    Problems::setLoaded("general", {"settings.toml:2: broken"}, {}, dir.path());
    Problems::setLoaded("shortcuts", {"settings.toml:2: broken"}, {}, dir.path());

    QCOMPARE(Problems::instance()->count(), 2);
    const QVariantList entries = Problems::instance()->entries();
    QCOMPARE(entries.size(), 2);
    QCOMPARE(entries[0].toMap().value("message").toString(), QString("could not create it"));
    // No file to open: it isn't there.
    QCOMPARE(entries[0].toMap().value("file").toString(), QString());
    QCOMPARE(entries[1].toMap().value("file").toString(), settings);
    QCOMPARE(entries[1].toMap().value("sources").toStringList(), (QStringList{"general", "shortcuts"}));

    // Nothing that opening could run.
    const QString image = dir.filePath("Emu.AppImage");
    QFile program(image);
    QVERIFY(program.open(QIODevice::WriteOnly));
    program.close();
    Problems::report("install", image, "no menu entry");
    QCOMPARE(Problems::instance()->entries()[0].toMap().value("file").toString(), QString());
    QCOMPARE(problemsFrom("install", image), QStringList{"no menu entry"});
}

void ProblemsTest::entriesSplitOffTheFileAndLine()
{
    Problems::setLoaded("theme",
                        {"themes/styles/My Style.toml:12: unknown setting grid.gap",
                         "library/games/a.toml:1: expected value, saw ':3: '\nhere",
                         "settings.toml: could not read: gone",
                         "Couldn't save x.toml: disk full"},
                        {}, {});

    const QVariantList entries = Problems::instance()->entries();
    QCOMPARE(entries.size(), 4);
    const auto field = [&](int row, const char *key) { return entries[row].toMap().value(key).toString(); };
    QCOMPARE(field(0, "text"), QString("unknown setting grid.gap"));
    QCOMPARE(field(0, "path"), QString("themes/styles/My Style.toml"));
    QCOMPARE(entries[0].toMap().value("line").toInt(), 12);
    QCOMPARE(field(0, "message"), QString("themes/styles/My Style.toml:12: unknown setting grid.gap"));
    QCOMPARE(field(1, "text"), QString("expected value, saw ':3: '\nhere"));
    QCOMPARE(field(1, "path"), QString("library/games/a.toml"));
    for (int row : {2, 3}) {
        QCOMPARE(field(row, "text"), field(row, "message"));
        QCOMPARE(field(row, "path"), QString());
    }
}

void ProblemsTest::otherThreads()
{
    std::thread([] {
        Problems::report("library", "/data/favorites.toml", "from a thread");
        Problems::setLoaded("library", {"loaded in a thread"}, {}, {});
    }).join();
    QCOMPARE(Problems::instance()->count(), 0);
    QTRY_COMPARE(Problems::instance()->count(), 2);
    QCOMPARE(problemsFrom("library"), (QStringList{"from a thread", "loaded in a thread"}));
}

QTEST_GUILESS_MAIN(ProblemsTest)
#include "problems_test.moc"
