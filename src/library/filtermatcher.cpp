#include "filtermatcher.h"
#include "listsettings.h"

#include <algorithm>

QString statusOf(const Game &game)
{
    return game.status.isEmpty() ? QStringLiteral("none") : game.status;
}

bool matchesFilters(const Game &game, const FilterConditions &c, const QDateTime &now,
                    const AchievementStateOf &achievementState)
{
    if (!c.platform.isEmpty() && game.platform != c.platform)
        return false;
    if (c.installedOnly && !game.installed)
        return false;
    if (c.favoritesOnly && !game.favorite)
        return false;
    if (!c.statuses.isEmpty() && !c.statuses.contains(statusOf(game)))
        return false;
    if (!c.steamOwnership.isEmpty() && !c.steamOwnership.contains(game.steamOwnership))
        return false;
    if ((c.yearFrom > 0 || c.yearTo > 0)
        && (game.year <= 0 || (c.yearFrom > 0 && game.year < c.yearFrom) || (c.yearTo > 0 && game.year > c.yearTo)))
        return false;
    if (c.minRating >= 0 && (game.rating < 0 || game.rating < c.minRating))
        return false;
    if (!c.playTimes.isEmpty() && !c.playTimes.contains(playTimeBucket(game.groupPlayMinutes)))
        return false;
    if (!c.lastPlayed.isEmpty() && !playedWithin(c.lastPlayed, game.groupLastPlayed, now))
        return false;
    if (c.excludedStatuses.contains(statusOf(game)) || c.excludedSteamOwnership.contains(game.steamOwnership)
        || c.excludedPlayTimes.contains(playTimeBucket(game.groupPlayMinutes)))
        return false;
    if (!c.achievements.isEmpty() || !c.excludedAchievements.isEmpty()) {
        const QString state = achievementState ? achievementState(game) : QStringLiteral("none");
        if (c.excludedAchievements.contains(state) || (!c.achievements.isEmpty() && !c.achievements.contains(state)))
            return false;
    }
    const auto has = [&](const QString &tag) {
        return std::any_of(game.tags.cbegin(), game.tags.cend(), [&](const GameTag &t) { return t.name == tag; });
    };
    if (std::any_of(c.excludedTags.cbegin(), c.excludedTags.cend(), has))
        return false;
    if (c.tags.isEmpty())
        return true;
    return c.matchAllTags ? std::all_of(c.tags.cbegin(), c.tags.cend(), has)
                          : std::any_of(c.tags.cbegin(), c.tags.cend(), has);
}
