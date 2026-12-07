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
    if ((!c.platforms.isEmpty() && !c.platforms.contains(game.platform)) || c.excludedPlatforms.contains(game.platform))
        return false;
    if (c.installedOnly && !game.installed)
        return false;
    if (c.favoritesOnly && !game.favorite)
        return false;
    if (c.excludedStatuses.contains(statusOf(game)) || c.excludedSteamOwnership.contains(game.steamOwnership)
        || c.excludedPlayTimes.contains(playTimeBucket(game.groupPlayMinutes)))
        return false;
    const auto stateOf = [&] { return achievementState ? achievementState(game) : QStringLiteral("none"); };
    if (!c.excludedAchievements.isEmpty() && c.excludedAchievements.contains(stateOf()))
        return false;
    const auto has = [&](const QString &tag) {
        return std::any_of(game.tags.cbegin(), game.tags.cend(), [&](const GameTag &t) { return t.name == tag; });
    };
    if (std::any_of(c.excludedTags.cbegin(), c.excludedTags.cend(), has))
        return false;

    bool anySection = false;
    // True once the answer is known: a section missed under All, or met under Any.
    const auto settles = [&](bool set, const auto &meets) {
        if (!set)
            return false;
        anySection = true;
        return meets() == c.matchAny;
    };
    if (settles(!c.statuses.isEmpty(), [&] { return c.statuses.contains(statusOf(game)); })
        || settles(!c.steamOwnership.isEmpty(), [&] { return c.steamOwnership.contains(game.steamOwnership); })
        || settles(c.yearFrom > 0 || c.yearTo > 0,
                   [&] {
                       return game.year > 0 && (c.yearFrom <= 0 || game.year >= c.yearFrom)
                              && (c.yearTo <= 0 || game.year <= c.yearTo);
                   })
        || settles(c.minRating >= 0, [&] { return game.rating >= 0 && game.rating >= c.minRating; })
        || settles(!c.playTimes.isEmpty(), [&] { return c.playTimes.contains(playTimeBucket(game.groupPlayMinutes)); })
        || settles(!c.lastPlayed.isEmpty(), [&] { return playedWithin(c.lastPlayed, game.groupLastPlayed, now); })
        || settles(!c.achievements.isEmpty(), [&] { return c.achievements.contains(stateOf()); })
        || settles(!c.tags.isEmpty(), [&] {
               return c.matchAllTags ? std::all_of(c.tags.cbegin(), c.tags.cend(), has)
                                     : std::any_of(c.tags.cbegin(), c.tags.cend(), has);
           }))
        return c.matchAny;
    return !c.matchAny || !anySection;
}
