#pragma once

#include "game.h"

#include <QDateTime>
#include <QString>
#include <QStringList>

#include <functional>

// See docs/code/library.md. Empty and default values don't narrow.
struct FilterConditions
{
    QStringList platforms;
    QStringList excludedPlatforms;
    bool installedOnly = false;
    bool favoritesOnly = false;
    QStringList statuses;
    QStringList tags;
    bool matchAllTags = false;
    QStringList steamOwnership;
    int yearFrom = 0; // 0 = no bound
    int yearTo = 0;
    double minRating = -1; // 0-5 in half steps, -1 = off
    QStringList playTimes;
    QString lastPlayed; // "" = any
    QStringList achievements;
    QStringList excludedStatuses;
    QStringList excludedTags;
    QStringList excludedSteamOwnership;
    QStringList excludedPlayTimes;
    QStringList excludedAchievements;
    bool matchAny = false;

    bool operator==(const FilterConditions &) const = default;
};

// "none" for a game with no status.
QString statusOf(const Game &game);

using AchievementStateOf = std::function<QString(const Game &)>;

// Without `achievementState` every game's state is "none".
bool matchesFilters(const Game &game, const FilterConditions &conditions, const QDateTime &now,
                    const AchievementStateOf &achievementState = {});
