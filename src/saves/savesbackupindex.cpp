#include "savesbackupindex.h"
#include "savesbackup.h"
#include "searchtext.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>

namespace SavesBackupIndex {
namespace {
QDateTime whenOf(const QFileInfo &file)
{
    const QDateTime stamp = QDateTime::fromString(file.fileName().left(17), QStringLiteral("yyyy-MM-dd-HHmmss"));
    return stamp.isValid() ? stamp : file.lastModified();
}

bool before(const Key &a, const Key &b, Order order)
{
    if (a.nothingFound != b.nothingFound)
        return b.nothingFound;
    switch (order) {
    case Order::Size:
        if (a.bytes != b.bytes)
            return a.bytes > b.bytes;
        break;
    case Order::Last:
        if (a.newest != b.newest)
            return a.newest > b.newest;
        break;
    case Order::Title:
        break;
    }
    const QString titleA = SearchText::fold(a.title);
    const QString titleB = SearchText::fold(b.title);
    if (titleA != titleB)
        return titleA < titleB;
    return a.key < b.key;
}
}

QSet<QString> Listing::backedUp() const
{
    QSet<QString> out;
    for (const Key &key : keys) {
        if (!key.archives.isEmpty())
            out.insert(key.key);
    }
    return out;
}

QSet<QString> Listing::nothingFound() const
{
    QSet<QString> out;
    for (const Key &key : keys) {
        if (key.nothingFound)
            out.insert(key.key);
    }
    return out;
}

Listing read(const QString &folder, const QHash<QString, Owner> &owners,
             const std::function<QString(const QString &archive)> &titleOf)
{
    Listing out;
    out.folder = folder;
    const QDir root(folder);
    out.exists = !folder.isEmpty() && root.exists();
    if (!out.exists)
        return out;
    for (const QString &name : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name)) {
        const QDir dir(root.filePath(name));
        const QFileInfoList files = dir.entryInfoList({QStringLiteral("*.tar.zst")}, QDir::Files, QDir::Name);
        Key key;
        key.key = name;
        for (auto it = files.crbegin(); it != files.crend(); ++it) {
            Archive archive;
            archive.path = it->filePath();
            archive.when = whenOf(*it);
            archive.modified = it->lastModified();
            archive.name = SavesBackup::backupName(archive.path);
            archive.size = it->size();
            key.archives.append(archive);
            key.bytes += archive.size;
            key.named += archive.name.isEmpty() ? 0 : 1;
            if (!key.last.isValid() || archive.modified > key.last)
                key.last = archive.modified;
        }
        if (key.archives.isEmpty()) {
            const QFileInfo marker(dir.filePath(SavesBackup::kNothingFound));
            if (!marker.exists())
                continue; // a folder with no archive and no marker has nothing to list
            key.nothingFound = true;
            key.checked = marker.lastModified();
            key.newest = key.checked;
        } else {
            key.newest = key.archives.first().when;
        }

        const auto owner = owners.constFind(name);
        if (owner != owners.cend()) {
            key.kind = owner->emulator ? Key::Kind::Emulator : Key::Kind::Game;
            key.title = owner->title;
            key.gameId = owner->gameId;
            key.games = owner->games;
            key.platform = owner->platform;
            key.backUpVia = owner->backUpVia;
        } else {
            key.title = !key.nothingFound && titleOf ? titleOf(key.archives.first().path) : QString();
            if (key.title.isEmpty()) {
                key.title = name;
                key.untitled = true;
            }
        }
        out.archives += key.archives.size();
        out.bytes += key.bytes;
        out.named += key.named;
        if (key.last.isValid() && (!out.last.isValid() || key.last > out.last))
            out.last = key.last;
        out.keys.append(key);
    }
    return out;
}

void sortKeys(QList<Key> &keys, Order order)
{
    std::stable_sort(keys.begin(), keys.end(), [order](const Key &a, const Key &b) {
        if ((a.kind == Key::Kind::Stranger) != (b.kind == Key::Kind::Stranger))
            return b.kind == Key::Kind::Stranger;
        return before(a, b, order);
    });
}

Order orderFrom(const QString &name)
{
    if (name == QLatin1String("title"))
        return Order::Title;
    if (name == QLatin1String("last"))
        return Order::Last;
    return Order::Size;
}
}
