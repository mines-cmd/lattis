#include "winlnk.h"

#include <QFile>
#include <QtEndian>

#include <cstring>

namespace WinLnk {
namespace {
constexpr quint32 kHeaderSize = 0x4C;
constexpr quint32 kHasIdList = 0x1;
constexpr quint32 kHasLinkInfo = 0x2;
constexpr quint32 kHasName = 0x4;
constexpr quint32 kHasRelativePath = 0x8;
constexpr quint32 kHasWorkingDir = 0x10;
constexpr quint32 kHasArguments = 0x20;
constexpr quint32 kHasIconLocation = 0x40;
constexpr quint32 kIsUnicode = 0x80;
constexpr quint32 kLocalBasePath = 0x1;

const char kClsid[] = "\x01\x14\x02\x00\x00\x00\x00\x00\xC0\x00\x00\x00\x00\x00\x00\x46";

class Reader
{
public:
    explicit Reader(const QByteArray &bytes) : m_bytes(bytes) {}

    bool has(qsizetype offset, qsizetype size) const
    {
        return offset >= 0 && size >= 0 && offset <= m_bytes.size() && size <= m_bytes.size() - offset;
    }
    quint32 u32(qsizetype offset) const
    {
        quint32 v = 0;
        std::memcpy(&v, m_bytes.constData() + offset, 4);
        return qFromLittleEndian(v);
    }
    quint16 u16(qsizetype offset) const
    {
        quint16 v = 0;
        std::memcpy(&v, m_bytes.constData() + offset, 2);
        return qFromLittleEndian(v);
    }
    // A zero-ended string at `offset`; empty when it runs off the end.
    QString ansi(qsizetype offset, qsizetype end) const
    {
        if (!has(offset, 0) || offset >= end)
            return {};
        const qsizetype stop = m_bytes.indexOf('\0', offset);
        if (stop < 0 || stop > end)
            return {};
        return QString::fromUtf8(m_bytes.constData() + offset, stop - offset);
    }
    QString utf16(qsizetype offset, qsizetype end) const
    {
        QString out;
        for (qsizetype at = offset; has(at, 2) && at + 2 <= end; at += 2) {
            const quint16 unit = u16(at);
            if (unit == 0)
                return out;
            out.append(QChar(unit));
        }
        return {};
    }
    // A StringData entry: a character count, then that many characters. `offset` moves past it.
    bool string(qsizetype &offset, bool unicode, QString &out) const
    {
        if (!has(offset, 2))
            return false;
        const qsizetype count = u16(offset);
        const qsizetype width = unicode ? 2 : 1;
        if (!has(offset + 2, count * width))
            return false;
        const char *data = m_bytes.constData() + offset + 2;
        out = unicode ? QString::fromUtf16(reinterpret_cast<const char16_t *>(data), count)
                      : QString::fromUtf8(data, count);
        offset += 2 + count * width;
        // Some writers count a terminator in the length; Steam's binary shortcuts can't hold a NUL.
        if (const qsizetype nul = out.indexOf(QChar(0)); nul >= 0)
            out.truncate(nul);
        return true;
    }

private:
    const QByteArray &m_bytes;
};
}

Link parse(const QByteArray &bytes)
{
    const Reader r(bytes);
    if (!r.has(0, kHeaderSize) || r.u32(0) != kHeaderSize || std::memcmp(bytes.constData() + 4, kClsid, 16) != 0)
        return {};
    const quint32 flags = r.u32(20);
    qsizetype at = kHeaderSize;
    if (flags & kHasIdList) {
        if (!r.has(at, 2))
            return {};
        at += 2 + r.u16(at);
    }

    Link link;
    if (flags & kHasLinkInfo) {
        if (!r.has(at, 28))
            return {};
        const qsizetype size = r.u32(at);
        if (size < 28 || !r.has(at, size))
            return {};
        const qsizetype end = at + size;
        const quint32 headerSize = r.u32(at + 4);
        if (r.u32(at + 8) & kLocalBasePath) {
            const quint32 baseOffset = r.u32(at + 16);
            const quint32 suffixOffset = r.u32(at + 24);
            const quint32 baseUnicode = headerSize >= 0x24 && r.has(at + 28, 8) ? r.u32(at + 28) : 0;
            const quint32 suffixUnicode = headerSize >= 0x24 && r.has(at + 28, 8) ? r.u32(at + 32) : 0;
            if (baseUnicode)
                link.target = r.utf16(at + baseUnicode, end) + (suffixUnicode ? r.utf16(at + suffixUnicode, end) : QString());
            else if (baseOffset)
                link.target = r.ansi(at + baseOffset, end) + (suffixOffset ? r.ansi(at + suffixOffset, end) : QString());
        }
        at = end;
    }

    const bool unicode = flags & kIsUnicode;
    QString name;
    QString relative;
    QString icon;
    bool complete = true;
    const auto next = [&](quint32 bit, QString &out) {
        if ((flags & bit) && complete)
            complete = r.string(at, unicode, out);
    };
    next(kHasName, name);
    next(kHasRelativePath, relative);
    next(kHasWorkingDir, link.workingDir);
    next(kHasArguments, link.arguments);
    next(kHasIconLocation, icon);
    if (!complete) {
        link.workingDir.clear();
        link.arguments.clear();
    }
    return link;
}

Link read(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return parse(file.read(1 << 20));
}
}
