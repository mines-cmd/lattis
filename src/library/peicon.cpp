#include "peicon.h"

#include <QByteArray>
#include <QFile>
#include <QIODevice>
#include <QList>
#include <QtEndian>

#include <optional>

namespace {
constexpr int kResourceTypeIcon = 3;
constexpr int kResourceTypeGroupIcon = 14;
constexpr qint64 kMaxResourceBytes = 4 * 1024 * 1024;
constexpr int kMaxSide = 256;

class Reader
{
public:
    explicit Reader(QIODevice &device) : m_device(device) {}

    QByteArray at(qint64 offset, qint64 length) const
    {
        if (offset < 0 || length < 0 || length > kMaxResourceBytes || offset + length > m_device.size()
            || !m_device.seek(offset))
            return {};
        const QByteArray bytes = m_device.read(length);
        return bytes.size() == length ? bytes : QByteArray();
    }

    std::optional<quint32> u32(qint64 offset) const
    {
        const QByteArray b = at(offset, 4);
        if (b.isEmpty())
            return std::nullopt;
        return qFromLittleEndian<quint32>(b.constData());
    }

    std::optional<quint16> u16(qint64 offset) const
    {
        const QByteArray b = at(offset, 2);
        if (b.isEmpty())
            return std::nullopt;
        return qFromLittleEndian<quint16>(b.constData());
    }

private:
    QIODevice &m_device;
};

struct Section
{
    quint32 virtualAddress = 0;
    quint32 span = 0;
    quint32 rawOffset = 0;
};

struct Entry
{
    quint32 id = 0;
    qint64 target = 0; // from the start of the resource section
    bool directory = false;
};

struct Resources
{
    const Reader &file;
    QList<Section> sections;
    qint64 base = 0;

    std::optional<qint64> offsetOf(quint32 rva) const
    {
        for (const Section &s : sections) {
            if (rva >= s.virtualAddress && rva - s.virtualAddress < s.span)
                return qint64(s.rawOffset) + (rva - s.virtualAddress);
        }
        return std::nullopt;
    }

    QList<Entry> entries(qint64 directory) const
    {
        const QByteArray head = file.at(base + directory, 16);
        if (head.isEmpty())
            return {};
        const int count = qFromLittleEndian<quint16>(head.constData() + 12) + qFromLittleEndian<quint16>(head.constData() + 14);
        const QByteArray rows = file.at(base + directory + 16, qint64(count) * 8);
        if (rows.isEmpty() && count > 0)
            return {};
        QList<Entry> out;
        for (int i = 0; i < count; ++i) {
            const quint32 name = qFromLittleEndian<quint32>(rows.constData() + i * 8);
            const quint32 target = qFromLittleEndian<quint32>(rows.constData() + i * 8 + 4);
            out.append({name & 0x7fffffff, target & 0x7fffffff, (target & 0x80000000) != 0});
        }
        return out;
    }

    // The bytes of the first thing under `entry`: its languages are the next level down.
    QByteArray dataOf(const Entry &entry) const
    {
        qint64 at = entry.target;
        bool directory = entry.directory;
        for (int depth = 0; directory && depth < 4; ++depth) {
            const QList<Entry> below = entries(at);
            if (below.isEmpty())
                return {};
            at = below.first().target;
            directory = below.first().directory;
        }
        if (directory)
            return {};
        const QByteArray item = file.at(base + at, 8);
        if (item.isEmpty())
            return {};
        const std::optional<qint64> where = offsetOf(qFromLittleEndian<quint32>(item.constData()));
        return where ? file.at(*where, qFromLittleEndian<quint32>(item.constData() + 4)) : QByteArray();
    }

    std::optional<Entry> ofType(int type) const
    {
        for (const Entry &e : entries(0)) {
            if (e.id == quint32(type) && e.directory)
                return e;
        }
        return std::nullopt;
    }
};

struct GroupEntry
{
    int width = 0;
    int bits = 0;
    quint16 id = 0;
};

// Closest to `size` from above, the deepest colors among those; below it only when nothing is as big.
GroupEntry bestOf(const QByteArray &group, int size)
{
    GroupEntry best;
    qint64 bestScore = -1;
    if (group.size() < 6)
        return best;
    const int count = qFromLittleEndian<quint16>(group.constData() + 4);
    for (int i = 0; i < count && 6 + (i + 1) * 14 <= group.size(); ++i) {
        const char *e = group.constData() + 6 + i * 14;
        const int width = quint8(e[0]) == 0 ? 256 : quint8(e[0]);
        const int bits = qFromLittleEndian<quint16>(e + 6);
        const qint64 score = (width >= size ? qint64(width - size) : qint64(size - width) + 100000) * 1000 + (64 - bits);
        if (bestScore < 0 || score < bestScore) {
            bestScore = score;
            best = {width, bits, qFromLittleEndian<quint16>(e + 12)};
        }
    }
    return best;
}

// An icon's image as stored in an .ico: a PNG, or a bitmap without its file header and with its mask under it.
QImage decode(const QByteArray &data)
{
    if (data.startsWith("\x89PNG"))
        return QImage::fromData(data, "PNG");
    if (data.size() < 40)
        return {};
    const char *h = data.constData();
    const quint32 headSize = qFromLittleEndian<quint32>(h);
    const int width = qFromLittleEndian<qint32>(h + 4);
    const int height = qFromLittleEndian<qint32>(h + 8) / 2;
    const int bits = qFromLittleEndian<quint16>(h + 14);
    const quint32 compression = qFromLittleEndian<quint32>(h + 16);
    const quint32 used = qFromLittleEndian<quint32>(h + 32);
    if (headSize < 40 || width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide || compression != 0
        || (bits != 1 && bits != 4 && bits != 8 && bits != 24 && bits != 32))
        return {};
    const int colors = bits <= 8 ? (used != 0 ? int(qMin<quint32>(used, 1u << bits)) : (1 << bits)) : 0;
    const qint64 palette = headSize;
    const qint64 pixels = palette + qint64(colors) * 4;
    const qint64 stride = ((qint64(width) * bits + 31) / 32) * 4;
    const qint64 maskStride = ((qint64(width) + 31) / 32) * 4;
    const qint64 mask = pixels + stride * height;
    if (mask > data.size())
        return {};
    const bool hasMask = mask + maskStride * height <= data.size();

    QImage image(width, height, QImage::Format_ARGB32);
    bool anyAlpha = false;
    for (int y = 0; y < height; ++y) {
        const quint8 *row = reinterpret_cast<const quint8 *>(data.constData() + pixels + stride * (height - 1 - y));
        auto *out = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < width; ++x) {
            int b = 0, g = 0, r = 0, a = 255;
            if (bits == 32 || bits == 24) {
                const quint8 *p = row + x * (bits / 8);
                b = p[0];
                g = p[1];
                r = p[2];
                a = bits == 32 ? p[3] : 255;
            } else {
                const int shift = bits == 8 ? 0 : bits == 4 ? (x % 2 == 0 ? 4 : 0) : 7 - x % 8;
                const int index = bits == 8 ? row[x] : bits == 4 ? (row[x / 2] >> shift) & 0xf : (row[x / 8] >> shift) & 1;
                if (index < colors) {
                    const quint8 *c = reinterpret_cast<const quint8 *>(data.constData() + palette + index * 4);
                    b = c[0];
                    g = c[1];
                    r = c[2];
                }
            }
            anyAlpha = anyAlpha || (bits == 32 && a != 0);
            out[x] = qRgba(r, g, b, a);
        }
    }
    // An icon from before alpha channels, or a 32-bit one that left it empty, is cut out by its mask.
    if (hasMask && !anyAlpha) {
        for (int y = 0; y < height; ++y) {
            const quint8 *maskRow = reinterpret_cast<const quint8 *>(data.constData() + mask + maskStride * (height - 1 - y));
            auto *out = reinterpret_cast<QRgb *>(image.scanLine(y));
            for (int x = 0; x < width; ++x)
                out[x] = qRgba(qRed(out[x]), qGreen(out[x]), qBlue(out[x]), (maskRow[x / 8] >> (7 - x % 8)) & 1 ? 0 : 255);
        }
    }
    return image;
}
}

QImage PeIcon::load(const QString &path, int size)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? load(file, size) : QImage();
}

QImage PeIcon::load(QIODevice &device, int size)
{
    const Reader file(device);
    if (file.at(0, 2) != "MZ")
        return {};
    const std::optional<quint32> peAt = file.u32(0x3c);
    if (!peAt || file.at(*peAt, 4) != QByteArray("PE\0\0", 4))
        return {};
    const qint64 coff = qint64(*peAt) + 4;
    const std::optional<quint16> sectionCount = file.u16(coff + 2);
    const std::optional<quint16> optionalSize = file.u16(coff + 16);
    const std::optional<quint16> magic = file.u16(coff + 20);
    if (!sectionCount || !optionalSize || !magic || (*magic != 0x10b && *magic != 0x20b) || *sectionCount > 96)
        return {};
    const qint64 optional = coff + 20;
    const qint64 directories = optional + (*magic == 0x10b ? 96 : 112);
    const std::optional<quint32> directoryCount = file.u32(directories - 4);
    const std::optional<quint32> resourceRva = file.u32(directories + 2 * 8);
    if (!directoryCount || *directoryCount < 3 || !resourceRva || *resourceRva == 0)
        return {};

    Resources resources{file, {}, 0};
    const qint64 table = optional + *optionalSize;
    for (int i = 0; i < *sectionCount; ++i) {
        const QByteArray s = file.at(table + qint64(i) * 40, 40);
        if (s.isEmpty())
            return {};
        const quint32 virtualSize = qFromLittleEndian<quint32>(s.constData() + 8);
        const quint32 rawSize = qFromLittleEndian<quint32>(s.constData() + 16);
        resources.sections.append({qFromLittleEndian<quint32>(s.constData() + 12), qMax(virtualSize, rawSize),
                                   qFromLittleEndian<quint32>(s.constData() + 20)});
    }
    const std::optional<qint64> base = resources.offsetOf(*resourceRva);
    if (!base)
        return {};
    resources.base = *base;

    const std::optional<Entry> groups = resources.ofType(kResourceTypeGroupIcon);
    const std::optional<Entry> icons = resources.ofType(kResourceTypeIcon);
    if (!groups || !icons)
        return {};
    const QList<Entry> groupList = resources.entries(groups->target);
    if (groupList.isEmpty())
        return {};
    const GroupEntry pick = bestOf(resources.dataOf(groupList.first()), size);
    if (pick.width == 0)
        return {};
    for (const Entry &icon : resources.entries(icons->target)) {
        if (icon.id == pick.id)
            return decode(resources.dataOf(icon));
    }
    return {};
}
