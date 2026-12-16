#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>

#include <functional>

// What is in the saves backup folder, key by key. See docs/code/saves.md.
namespace SavesBackupIndex {
struct Archive
{
    QString path;
    QDateTime when; // from the file name; the file's time when the name isn't a stamp
    QDateTime modified;
    QString name; // the user's, empty = automatic
    qint64 size = 0;
};

// What the library knows about a key: a game (main copy of its group) or an emulator.
struct Owner
{
    QString title;
    bool emulator = false;
    QString gameId; // a game's library id
    int games = 0; // an emulator's games in the library
    QString platform; // the platform name of those games, when they share one
    QString backUpVia; // an emulator's game whose backup covers the emulator's own saves
};

struct Key
{
    enum class Kind { Game, Emulator, Stranger };
    QString key; // the folder's name
    Kind kind = Kind::Stranger;
    QString title;
    bool untitled = false; // a stranger with no title in its backups: `title` is the folder name
    QString gameId;
    int games = 0;
    QString platform;
    QString backUpVia;
    QList<Archive> archives; // newest first
    qint64 bytes = 0;
    int named = 0;
    bool nothingFound = false; // only the marker: nothing to open
    QDateTime checked; // the marker's time
    QDateTime newest; // the newest archive's `when`, else `checked`
    QDateTime last; // the newest file time, what the overview calls the last backup
};

struct Listing
{
    QString folder;
    bool exists = false;
    QList<Key> keys; // by folder name
    int archives = 0;
    qint64 bytes = 0;
    QDateTime last;
    int named = 0;

    // Keys holding an archive: the games and emulators that have been backed up.
    QSet<QString> backedUp() const;
    QSet<QString> nothingFound() const;
};

enum class Order { Size, Last, Title };

// One listing of `folder`; no archive is opened unless `titleOf` is given, which then names a key the library
// doesn't know from its newest archive (empty: none). Blocks, so call it off the main thread. `owners` empty
// leaves every key a stranger, whose title only `titleOf` can supply.
Listing read(const QString &folder, const QHash<QString, Owner> &owners = {},
             const std::function<QString(const QString &archive)> &titleOf = {});

// Sorts `keys` for the list: your keys first (Strangers last), then by `order`; Size largest first, Last newest
// first, Title A to Z. A nothing-found key is always after the ones with archives.
void sortKeys(QList<Key> &keys, Order order);
Order orderFrom(const QString &name);
}
