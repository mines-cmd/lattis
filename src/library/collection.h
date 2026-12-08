#pragma once

#include "filtermatcher.h"
#include "game.h"
#include "parsed.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>

#include <optional>
#include <utility>

// See docs/code/library.md.
using CollectionRules = FilterConditions;

struct Collection
{
    QString id;
    QString name;
    std::optional<CollectionRules> rules;
    QStringList added;
    QStringList removed;
    // Empty = the list's current sort / grouping stays while the collection is open.
    QString sort;
    bool sortDescending = false;
    QString groupBy;
    // The id Steam gave it, for an imported collection.
    QString steamId;
    // The name Icons.qml knows it by; empty = the default.
    QString icon;
    // Its place among the rail's pins, from 1; 0 = not pinned.
    int pinRail = 0;
    // Its place there is in [general] toolbar_button_order, as "collection:<id>".
    bool pinToolbar = false;

    bool operator==(const Collection &) const = default;
};

Parsed<QList<Collection>> parseCollections(const QByteArray &bytes, const QString &displayPath);

// The [[collection]] block's keys as TOML text, for TomlPatch. `remove` lists keys the collection
// doesn't use, which a block written earlier may still have.
struct CollectionValues
{
    QList<std::pair<QString, QString>> set;
    QStringList remove;
};
CollectionValues collectionValues(const Collection &collection);

// Membership of many games in one collection: the id lists are looked up in sets. With `knownTags`, a
// rule's tags that aren't in it (a deleted tag) are ignored; a rule whose tags are all gone matches no game
// (the games added by hand still belong), so a collection never turns into every game.
//
// `achievementState` answers a game's achievements state (not_started, in_progress, completed, none).
// Without it every game is "none", which is also what a Steam game's count not read yet counts as.
class CollectionMatcher
{
public:
    using AchievementState = AchievementStateOf;
    explicit CollectionMatcher(const Collection &collection, const QSet<QString> *knownTags = nullptr,
                               AchievementState achievementState = {});
    bool isMember(const Game &game) const;

private:
    CollectionRules m_rules;
    bool m_hasRules = false;
    QSet<QString> m_added;
    QSet<QString> m_removed;
    AchievementState m_achievementState;
};

bool isMember(const Game &game, const Collection &collection);
