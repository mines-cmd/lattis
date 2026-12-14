#include "peicon.h"

#include <QBuffer>
#include <QtEndian>
#include <QtTest>

namespace {
void put16(QByteArray &b, quint16 v)
{
    char c[2];
    qToLittleEndian(v, c);
    b.append(c, 2);
}

void put32(QByteArray &b, quint32 v)
{
    char c[4];
    qToLittleEndian(v, c);
    b.append(c, 4);
}

QByteArray header(int w, int h, int bits, int colors)
{
    QByteArray b;
    put32(b, 40);
    put32(b, quint32(w));
    put32(b, quint32(h * 2));
    put16(b, 1);
    put16(b, quint16(bits));
    put32(b, 0);
    put32(b, 0);
    put32(b, 0);
    put32(b, 0);
    put32(b, quint32(colors));
    put32(b, 0);
    return b;
}

// BGRA pixels, no mask: the alpha channel is the cut-out.
QByteArray dib32(int side, QRgb color)
{
    QByteArray b = header(side, side, 32, 0);
    for (int i = 0; i < side * side; ++i) {
        b.append(char(qBlue(color)));
        b.append(char(qGreen(color)));
        b.append(char(qRed(color)));
        b.append(char(0xff));
    }
    b.append(QByteArray(((side + 31) / 32) * 4 * side, '\0'));
    return b;
}

// Every pixel is palette entry 1 (green); the mask hides the left 12 columns.
QByteArray dib8Masked()
{
    constexpr int side = 24;
    QByteArray b = header(side, side, 8, 256);
    for (int i = 0; i < 256; ++i) {
        b.append(char(0));
        b.append(i == 1 ? char(0xff) : char(0));
        b.append(char(0));
        b.append(char(0));
    }
    b.append(QByteArray(side * side, '\1'));
    QByteArray row(4, '\0');
    row[0] = char(0xff);
    row[1] = char(0xf0);
    for (int y = 0; y < side; ++y)
        b.append(row);
    return b;
}

QByteArray png(int side, QRgb color)
{
    QImage image(side, side, QImage::Format_ARGB32);
    image.fill(color);
    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    image.save(&buffer, "PNG");
    return out;
}

struct Icon
{
    int width;
    int bits;
    QByteArray data;
};

QByteArray directory(const QList<std::pair<quint32, quint32>> &entries)
{
    QByteArray b;
    put32(b, 0);
    put32(b, 0);
    put32(b, 0);
    put16(b, 0);
    put16(b, quint16(entries.size()));
    for (const auto &[id, target] : entries) {
        put32(b, id);
        put32(b, target);
    }
    return b;
}

// A PE32 file with one section, `.rsrc`, holding the icons and a group that lists them all.
QByteArray program(const QList<Icon> &icons)
{
    constexpr quint32 sectionRva = 0x1000;
    const quint32 subdirectory = 0x80000000;
    const int n = icons.size();

    // Offsets in the section: root, the RT_ICON level, its language levels, the group's two levels, then the data
    // entries and the blobs.
    const quint32 rootSize = 16 + 2 * 8;
    const quint32 iconLevel = rootSize;
    const quint32 iconLevelSize = 16 + quint32(n) * 8;
    const quint32 languages = iconLevel + iconLevelSize;
    const quint32 languageSize = 16 + 8;
    const quint32 groupLevel = languages + quint32(n) * languageSize;
    const quint32 groupLanguage = groupLevel + languageSize;
    const quint32 entries = groupLanguage + languageSize;
    const quint32 blobs = entries + quint32(n + 1) * 16;

    QByteArray group;
    put16(group, 0);
    put16(group, 1);
    put16(group, quint16(n));
    for (int i = 0; i < n; ++i) {
        group.append(char(icons[i].width == 256 ? 0 : icons[i].width));
        group.append(char(icons[i].width == 256 ? 0 : icons[i].width));
        group.append(char(0));
        group.append(char(0));
        put16(group, 1);
        put16(group, quint16(icons[i].bits));
        put32(group, quint32(icons[i].data.size()));
        put16(group, quint16(i + 1));
    }

    QByteArray data;
    QList<quint32> blobAt;
    QList<QByteArray> all;
    for (const Icon &icon : icons)
        all.append(icon.data);
    all.append(group);
    for (const QByteArray &blob : all) {
        blobAt.append(blobs + quint32(data.size()));
        data.append(blob);
        while (data.size() % 4 != 0)
            data.append('\0');
    }

    QByteArray rsrc = directory({{3, subdirectory | iconLevel}, {14, subdirectory | groupLevel}});
    QList<std::pair<quint32, quint32>> ids;
    for (int i = 0; i < n; ++i)
        ids.append({quint32(i + 1), subdirectory | (languages + quint32(i) * languageSize)});
    rsrc.append(directory(ids));
    for (int i = 0; i < n; ++i)
        rsrc.append(directory({{0x409, entries + quint32(i) * 16}}));
    rsrc.append(directory({{1, subdirectory | groupLanguage}}));
    rsrc.append(directory({{0x409, entries + quint32(n) * 16}}));
    for (int i = 0; i <= n; ++i) {
        put32(rsrc, sectionRva + blobAt[i]);
        put32(rsrc, quint32(all[i].size()));
        put32(rsrc, 0);
        put32(rsrc, 0);
    }
    rsrc.append(data);

    QByteArray file(0x40, '\0');
    file.replace(0, 2, "MZ");
    qToLittleEndian<quint32>(0x40, file.data() + 0x3c);
    file.append("PE\0\0", 4);
    put16(file, 0x14c);
    put16(file, 1);
    put32(file, 0);
    put32(file, 0);
    put32(file, 0);
    put16(file, 224);
    put16(file, 0x102);
    QByteArray optional(224, '\0');
    qToLittleEndian<quint16>(0x10b, optional.data());
    qToLittleEndian<quint32>(16, optional.data() + 92);
    qToLittleEndian<quint32>(sectionRva, optional.data() + 96 + 16);
    qToLittleEndian<quint32>(quint32(rsrc.size()), optional.data() + 96 + 20);
    file.append(optional);
    QByteArray section(40, '\0');
    section.replace(0, 5, ".rsrc");
    qToLittleEndian<quint32>(quint32(rsrc.size()), section.data() + 8);
    qToLittleEndian<quint32>(sectionRva, section.data() + 12);
    qToLittleEndian<quint32>(quint32(rsrc.size()), section.data() + 16);
    qToLittleEndian<quint32>(0x200, section.data() + 20);
    file.append(section);
    file.append(QByteArray(0x200 - file.size(), '\0'));
    file.append(rsrc);
    return file;
}

QImage load(const QByteArray &exe, int size)
{
    QBuffer buffer;
    buffer.setData(exe);
    buffer.open(QIODevice::ReadOnly);
    return PeIcon::load(buffer, size);
}

const QList<Icon> kIcons = {
    {16, 32, dib32(16, qRgb(255, 0, 0))},
    {48, 32, dib32(48, qRgb(0, 0, 255))},
    {32, 32, png(32, qRgb(0, 255, 0))},
    {24, 8, dib8Masked()},
};
}

class PeIconTest : public QObject
{
    Q_OBJECT
private slots:
    void picksTheSmallestAtLeastAsBig()
    {
        const QByteArray exe = program(kIcons);
        const QImage small = load(exe, 16);
        QCOMPARE(small.width(), 16);
        QCOMPARE(small.pixel(3, 3), qRgb(255, 0, 0));
        const QImage png = load(exe, 30);
        QCOMPARE(png.width(), 32);
        QCOMPARE(png.pixel(3, 3), qRgb(0, 255, 0));
        QCOMPARE(load(exe, 40).width(), 48);
    }

    void takesTheBiggestWhenNoneIsAsBigAsAsked()
    {
        const QImage image = load(program(kIcons), 256);
        QCOMPARE(image.width(), 48);
        QCOMPARE(image.pixel(10, 10), qRgb(0, 0, 255));
    }

    void cutsAPaletteIconOutByItsMask()
    {
        const QImage image = load(program(kIcons), 24);
        QCOMPARE(image.size(), QSize(24, 24));
        QCOMPARE(qAlpha(image.pixel(0, 0)), 0);
        QCOMPARE(qAlpha(image.pixel(11, 5)), 0);
        QCOMPARE(image.pixel(12, 5), qRgb(0, 255, 0));
    }

    void givesNothingForWhatIsntAProgramWithIcons()
    {
        QVERIFY(load("not a program at all", 32).isNull());
        QVERIFY(load(QByteArray(), 32).isNull());
        QVERIFY(load(program({}), 32).isNull());
        const QByteArray exe = program(kIcons);
        QVERIFY(load(exe.left(exe.size() / 2), 32).isNull());
        QVERIFY(load(exe.left(0x80), 32).isNull());
    }
};

QTEST_GUILESS_MAIN(PeIconTest)
#include "peicon_test.moc"
