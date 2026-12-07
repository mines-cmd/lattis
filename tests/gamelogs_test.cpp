#include "gamelogs.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <QTest>

#include <sys/stat.h>

namespace {
void write(const QString &path, const QByteArray &bytes)
{
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(bytes), bytes.size());
}

QByteArray read(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

quint64 inode(const QString &path)
{
    struct stat info{};
    return ::stat(QFile::encodeName(path).constData(), &info) == 0 ? info.st_ino : 0;
}

QByteArray numberedLines(int count)
{
    QByteArray bytes;
    for (int i = 0; i < count; ++i)
        bytes += "line " + QByteArray::number(i) + '\n';
    return bytes;
}
}

class GameLogsTest : public QObject
{
    Q_OBJECT
private slots:
    void masksInPlace();
    void leavesAWriterAlone();
    void masksPastTheFirstChunk();
    void trimsToTheNewest();
    void keepsAFileInUse();
    void sweepsTheFolder();

private:
    QTemporaryDir m_dir;
};

void GameLogsTest::masksInPlace()
{
    const QString path = m_dir.filePath("a.log");
    // Bytes that are not UTF-8, and no newline at the end.
    write(path, "\xff\xfe junk\r\ngame -AUTH_PASSWORD=made-up -x\r\nrefresh_token=abc\xc3\xa9");
    const quint64 before = inode(path);
    GameLogs::mask(path);
    QCOMPARE(read(path), QByteArray("\xff\xfe junk\r\ngame -AUTH_PASSWORD=******* -x\r\nrefresh_token=*****"));
    QCOMPARE(inode(path), before);
}

void GameLogsTest::leavesAWriterAlone()
{
    const QString path = m_dir.filePath("live.log");
    QFile writer(path);
    QVERIFY(writer.open(QIODevice::WriteOnly | QIODevice::Unbuffered));
    writer.write("token=made-up\n");
    GameLogs::mask(path);
    writer.write("more\n");
    QCOMPARE(read(path), QByteArray("token=*******\nmore\n"));
}

void GameLogsTest::masksPastTheFirstChunk()
{
    const QString path = m_dir.filePath("big.log");
    // A secret across the first megabyte, in lines and then in one long line.
    const QByteArray lines = QByteArray(1024 * 1024 - 11, 'x').replace(100, 1, "\n") + "\ntoken=made-up\n";
    write(path, lines);
    GameLogs::mask(path);
    QCOMPARE(read(path), QByteArray(lines).replace("made-up", "*******"));

    const QByteArray one = QByteArray(1024 * 1024 - 9, 'x') + " token=made-up " + QByteArray(2 * 1024 * 1024, 'y');
    write(path, one);
    GameLogs::mask(path);
    QCOMPARE(read(path), QByteArray(one).replace("made-up", "*******"));
}

void GameLogsTest::trimsToTheNewest()
{
    const QString path = m_dir.filePath("steam.log");
    const QByteArray lines = numberedLines(1000) + "token=made-up\n";
    write(path, lines);
    GameLogs::trim(path, lines.size());
    QCOMPARE(read(path), lines);

    GameLogs::trim(path, 2000);
    const QByteArray trimmed = read(path);
    QVERIFY(trimmed.size() <= 1100);
    QVERIFY(trimmed.startsWith("[Lattis removed the older output]\nline "));
    QVERIFY(trimmed.endsWith("line 999\ntoken=*******\n"));
}

void GameLogsTest::keepsAFileInUse()
{
    const QString path = m_dir.filePath("used.log");
    const QByteArray lines = numberedLines(1000);
    write(path, lines);
    QProcess holder;
    holder.setStandardOutputFile(path, QIODevice::Append);
    holder.start(QStringLiteral("sleep"), {QStringLiteral("30")});
    QVERIFY(holder.waitForStarted());
    GameLogs::trim(path, 2000);
    QCOMPARE(read(path), lines);

    holder.kill();
    QVERIFY(holder.waitForFinished());
    GameLogs::trim(path, 2000);
    QVERIFY(read(path).size() < 1100);
}

void GameLogsTest::sweepsTheFolder()
{
    const QString folder = m_dir.filePath("launch");
    QVERIFY(QDir().mkpath(folder));
    write(folder + "/game.log", "password=made-up\n");
    write(folder + "/steam.log", QByteArray(AppLog::kMaxBytes, 'x') + "\nnewest\n");
    write(m_dir.filePath("outside"), "password=made-up\n");
    QVERIFY(QFile::link(m_dir.filePath("outside"), folder + "/link.log"));
    GameLogs::sweep(folder);
    QCOMPARE(read(folder + "/game.log"), QByteArray("password=*******\n"));
    QCOMPARE(read(folder + "/steam.log"), QByteArray("[Lattis removed the older output]\nnewest\n"));
    QCOMPARE(read(m_dir.filePath("outside")), QByteArray("password=made-up\n"));
}

QTEST_GUILESS_MAIN(GameLogsTest)
#include "gamelogs_test.moc"
