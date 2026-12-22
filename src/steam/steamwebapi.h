#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QJsonDocument>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUrlQuery>

// See docs/code/steam.md.
namespace SteamWebApi {

// The store type of an app the store has nothing on (delisted); kept as a game.
constexpr int kTypeNoStoreData = -2;
// The store's type for a game.
constexpr int kTypeGame = 0;

struct Request
{
    QString path;
    QUrlQuery query;
};

// How a request proves who asks: a signed-in session's access token, or the user's own Web API key.
struct Auth
{
    QString accessToken;
    QString key;

    bool isEmpty() const { return accessToken.isEmpty() && key.isEmpty(); }
};

struct OwnedGame
{
    qint64 appId = 0;
    QString name;
    int playMinutes = 0;
    qint64 lastPlayed = 0;

    bool operator==(const OwnedGame &) const = default;
};

struct SharedApp
{
    qint64 appId = 0;
    QString name;
    QStringList owners;
    int appType = 1;
    int playMinutes = 0;
    qint64 lastPlayed = 0;
    qint64 acquired = 0;

    bool operator==(const SharedApp &) const = default;
};

struct FamilyGroup
{
    bool ok = false;
    bool member = false;
    QString groupId;
};

template<typename T>
struct Parsed
{
    bool ok = false; // the answer had the shape of an answer
    QList<T> items;
};

Request ownedGamesRequest(const QString &steamId, const Auth &auth);
Request familyGroupForUserRequest(const QString &steamId, const QString &accessToken);
Request familyGroupRequest(const QString &groupId, const QString &accessToken);
Request userSummariesRequest(const QStringList &steamIds, const QString &accessToken);
Request playerSummariesRequest(const QStringList &steamIds, const QString &key);
Request sharedAppsRequest(const QString &steamId, const QString &groupId, const QString &accessToken);
Request clientAppsRequest(const QString &accessToken);
// `appIds` is at most itemsBatch() long.
Request itemsRequest(const QList<qint64> &appIds);
constexpr int itemsBatch() { return 100; }
// Needs no key.
Request achievementPercentagesRequest(qint64 appId);

// An answer with no games (`{"response":{}}`) is ok with no items: it can't be told from a private profile.
Parsed<OwnedGame> parseOwnedGames(const QJsonDocument &json);
FamilyGroup parseFamilyGroup(const QJsonDocument &json);
QStringList parseFamilyMembers(const QJsonDocument &json);
QHash<QString, QString> parseUserNames(const QJsonDocument &json);
Parsed<SharedApp> parseSharedApps(const QJsonDocument &json);
QHash<qint64, qint64> parseClientApps(const QJsonDocument &json);
// The share of all players (0–100) that unlocked each achievement, by API name.
QHash<QString, double> parseAchievementPercentages(const QJsonDocument &json);
// The store's type of each requested app; one the answer doesn't show is kTypeNoStoreData.
QHash<qint64, int> parseItemTypes(const QJsonDocument &json, const QList<qint64> &requested);

// What the last fetches brought, kept in <cache dir>/steam-library-<data dir key>.json, one per library. A part that failed or came back
// empty keeps what the fetch before it brought.
struct Cache
{
    QDateTime fetched;
    QString steamId;
    QList<OwnedGame> owned;
    QList<SharedApp> shared;
    QHash<QString, QString> names;
    QHash<qint64, qint64> sizes;
    QHash<qint64, int> types;

    bool isEmpty() const { return owned.isEmpty() && shared.isEmpty(); }
    bool operator==(const Cache &) const = default;
};

QString cachePath(const QString &cacheDir, const QString &libraryKey);
// The cache was one shared steam-library.json before it was kept per library; a library without its own yet
// starts from a copy, since the family games and lenders' names can't be fetched without the sign-in.
void adoptLegacyCache(const QString &cacheDir, const QString &libraryKey);
QByteArray formatCache(const Cache &cache);
bool parseCache(const QByteArray &bytes, Cache *out);
bool loadCache(const QString &path, Cache *out);
bool saveCache(const QString &path, const Cache &cache);

// Apps of a shared list that are games or software.
bool isGameType(int appType);

// A friend's game with some play time; games owned and never played are not kept.
struct FriendGame
{
    qint64 appId = 0;
    int recentMinutes = 0; // the last two weeks
    int totalMinutes = 0;

    bool operator==(const FriendGame &) const = default;
};

enum class FriendGroup { None, Recent, Previous };
FriendGroup groupOf(const FriendGame &game);

struct FriendSummary
{
    QString steamId;
    QString name;
    QString avatarUrl;
    // The game being played now; 0 = none. Not an app of the store for a non-Steam game.
    qint64 gameId = 0;
    QString gameName;
    // Any state but offline; a friend set to Invisible looks offline.
    bool online = false;

    bool operator==(const FriendSummary &) const = default;
};

struct Friend
{
    QString steamId;
    QString name;
    QString avatarUrl;
    QList<FriendGame> games;

    bool operator==(const Friend &) const = default;
};

// Needs the user's Web API key.
Request friendListRequest(const QString &steamId, const QString &key);
// `steamIds` is at most friendSummariesBatch() long.
constexpr int friendSummariesBatch() { return 100; }
// Without the games' names, which a friend's list doesn't need.
Request friendGamesRequest(const QString &steamId, const QString &key);

// A list with no friends is ok with no items: it can't be told from one that hides them.
Parsed<QString> parseFriendList(const QJsonDocument &json);
Parsed<FriendSummary> parseFriendSummaries(const QJsonDocument &json);
// An answer with no games (`{"response":{}}`) is ok with no items: it can't be told from a private profile.
Parsed<FriendGame> parseFriendGames(const QJsonDocument &json);

// <cache dir>/steam-friends-<data dir key>.json, one per library. Other people's activity: never in a backup.
struct FriendsCache
{
    QDateTime fetched;
    QString steamId;
    QList<Friend> friends;

    bool isEmpty() const { return friends.isEmpty(); }
    bool operator==(const FriendsCache &) const = default;
};

QString friendsCachePath(const QString &cacheDir, const QString &libraryKey);
QByteArray formatFriendsCache(const FriendsCache &cache);
bool parseFriendsCache(const QByteArray &bytes, FriendsCache *out);
bool loadFriendsCache(const QString &path, FriendsCache *out);
bool saveFriendsCache(const QString &path, const FriendsCache &cache);

// Friends' chat messages (IFriendMessagesService): unofficial, read with the sign-in's access token only.
// `x-eresult` 1 is a good answer (MetadataReply::eresult); the parsers only look at the body.
constexpr int kEresultOk = 1;
// steamid64 = kAccountIdBase + account id.
constexpr qint64 kAccountIdBase = 76561197960265728;

struct MessageSession
{
    qint64 accountId = 0; // the friend's account id
    qint64 lastMessage = 0;
    qint64 lastView = 0;
    int unread = 0;

    QString steamId() const { return QString::number(kAccountIdBase + accountId); }
    bool operator==(const MessageSession &) const = default;
};

struct MessageSessions
{
    bool ok = false; // the answer had the shape of an answer
    QList<MessageSession> items;
    qint64 timestamp = 0; // Steam's clock: the next call's `since`
};

struct ChatMessage
{
    qint64 accountId = 0; // the sender
    qint64 timestamp = 0;
    QString text;

    bool operator==(const ChatMessage &) const = default;
};

struct RecentMessages
{
    bool ok = false;
    QList<ChatMessage> items; // oldest first, as Steam sends them
    bool moreAvailable = false;
};

// `since` 0 asks for every session; later, only those with a message newer than it.
Request activeMessageSessionsRequest(qint64 since, const QString &accessToken);
// `selfSteamId` and `steamId` (the friend) are steamid64s. The newest `count` messages.
Request recentMessagesRequest(const QString &selfSteamId, const QString &steamId, int count, const QString &accessToken);

// A session without an account id is skipped. An answer without a message_sessions array is not ok; an empty array is
// ok with no items.
MessageSessions parseMessageSessions(const QJsonDocument &json);
RecentMessages parseRecentMessages(const QJsonDocument &json);

// Who an account is, by the sign-in's access token alone (ISteamUserOAuth, unofficial like the messages): any account,
// a friend or not. At most kUserSummariesBatch ids go in one request.
constexpr int kUserSummariesBatch = 100;

struct UserSummary
{
    QString steamId;
    QString name;
    QString avatarUrl; // the medium picture; empty when the answer has none
    // Steam's persona state (0 offline, 1 online, ...); -1 when the answer has none.
    int personaState = -1;
    // What they play now; 0 for nothing.
    qint64 gameId = 0;

    bool operator==(const UserSummary &) const = default;
};

// The request is the one family sharing uses. Read bare or wrapped in `response`. An answer without a players array is
// not ok; a player without an id or a name is left out, so a lookup never yields a wrong name.
Parsed<UserSummary> parseUserSummaries(const QJsonDocument &json);

// <cache dir>/steam-contacts-<data dir key>.json: who the senders the friends cache doesn't know are, looked up by the
// sign-in. Names and picture URLs only (the picture is named by pictureName()), never message text; never in a backup.
struct ContactEntry
{
    QString name;
    QString avatarUrl;
    QDateTime fetched;

    bool operator==(const ContactEntry &) const = default;
};

struct ContactsCache
{
    QString steamId; // the signed-in account the lookups were made for; another account's cache is ignored
    QHash<QString, ContactEntry> contacts;

    bool operator==(const ContactsCache &) const = default;
};

// An entry older than this is looked up again (people rename themselves).
constexpr qint64 kContactMaxAgeSeconds = 7 * 86400;

QString contactsCachePath(const QString &cacheDir, const QString &libraryKey);
QByteArray formatContactsCache(const ContactsCache &cache);
bool parseContactsCache(const QByteArray &bytes, ContactsCache *out);
bool loadContactsCache(const QString &path, ContactsCache *out);
bool saveContactsCache(const QString &path, const ContactsCache &cache);

// The file name of a picture URL (http or https, a plain .jpg/.jpeg/.png name), or empty: a name must stay a plain
// name inside a pictures folder.
QString pictureName(const QString &url);
}
