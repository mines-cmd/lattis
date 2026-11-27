#include "atomicwrite.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

#include <unistd.h>

using namespace Qt::StringLiterals;

class AtomicWriteTest : public QObject
{
    Q_OBJECT

private slots:
    void init();
    void makesAndReplacesAFile();
    void writesAnEmptyFile();
    void keepsThePermissionsOfTheFileItReplaces();
    void setsTheGivenPermissions();
    void aMissingFolderIsAnErrorAndIsNotMade();
    void aFolderAtThePathIsAnError();
    void aReadOnlyFileIsLeftAsItWas();

private:
    QString path() const { return m_dir->filePath(u"file.toml"_s); }
    QByteArray bytes() const
    {
        QFile f(path());
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    QStringList entries() const
    {
        return QDir(m_dir->path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot);
    }

    std::unique_ptr<QTemporaryDir> m_dir;
};

void AtomicWriteTest::init()
{
    m_dir = std::make_unique<QTemporaryDir>();
    QVERIFY(m_dir->isValid());
}

void AtomicWriteTest::makesAndReplacesAFile()
{
    QCOMPARE(writeAtomically(path(), "one, the longer\n"), QString());
    QCOMPARE(bytes(), QByteArray("one, the longer\n"));
    QCOMPARE(writeAtomically(path(), "two\n"), QString());
    QCOMPARE(bytes(), QByteArray("two\n"));
    QCOMPARE(entries(), QStringList{u"file.toml"_s});
}

void AtomicWriteTest::writesAnEmptyFile()
{
    QCOMPARE(writeAtomically(path(), {}), QString());
    QVERIFY(QFile::exists(path()));
    QCOMPARE(bytes(), QByteArray());
}

void AtomicWriteTest::keepsThePermissionsOfTheFileItReplaces()
{
    QCOMPARE(writeAtomically(path(), "one"), QString());
    QVERIFY(QFile::setPermissions(path(), QFile::ReadOwner | QFile::WriteOwner));
    QCOMPARE(writeAtomically(path(), "two"), QString());
    QVERIFY(!(QFile::permissions(path()) & (QFile::ReadGroup | QFile::ReadOther)));
}

void AtomicWriteTest::setsTheGivenPermissions()
{
    QCOMPARE(writeAtomically(path(), "secret", QFile::ReadOwner | QFile::WriteOwner), QString());
    QCOMPARE(bytes(), QByteArray("secret"));
    QVERIFY(!(QFile::permissions(path()) & (QFile::ReadGroup | QFile::ReadOther)));
}

void AtomicWriteTest::aMissingFolderIsAnErrorAndIsNotMade()
{
    QVERIFY(!writeAtomically(m_dir->filePath(u"gone/file.toml"_s), "x").isEmpty());
    QCOMPARE(entries(), QStringList());
}

void AtomicWriteTest::aFolderAtThePathIsAnError()
{
    QVERIFY(QDir().mkpath(path()));
    QVERIFY(!writeAtomically(path(), "x").isEmpty());
    QVERIFY(QFileInfo(path()).isDir());
    QCOMPARE(entries(), QStringList{u"file.toml"_s});
}

void AtomicWriteTest::aReadOnlyFileIsLeftAsItWas()
{
    if (geteuid() == 0)
        QSKIP("root may write any file");
    QCOMPARE(writeAtomically(path(), "old"), QString());
    QVERIFY(QFile::setPermissions(path(), QFile::ReadOwner));
    QVERIFY(!writeAtomically(path(), "new").isEmpty());
    QCOMPARE(bytes(), QByteArray("old"));
    QCOMPARE(entries(), QStringList{u"file.toml"_s});
}

QTEST_GUILESS_MAIN(AtomicWriteTest)
#include "atomicwrite_test.moc"
