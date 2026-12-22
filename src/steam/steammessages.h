#pragma once

#include "steampresets.h"
#include "steamwebapi.h"

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QTimer>

#include <functional>

class MetadataHttp;

// See docs/code/steam.md.
class SteamMessages : public QObject
{
    Q_OBJECT

public:
    // Who an account is, for the row: SteamFriends' list, which wins. Not known is looked up with the access token and
    // is "Steam user" with no avatar until the lookup answers (or when it fails).
    struct Contact
    {
        bool known = false;
        QString name;
        QString avatarPath;
        // "playing", "online" or "offline" for a friend; empty for someone whose presence Steam did not tell us.
        QString presence;
    };

    struct Setup
    {
        QString dataDir;
        // The contacts cache (<cacheDir>/steam-contacts-<cacheKey>.json) and the pictures in <cacheDir>/steam-avatars.
        QString cacheDir;
        QString cacheKey;
        std::function<QString()> steamId;
        // The setup guide is still open: nothing is asked.
        std::function<bool()> held;
        std::function<MetadataHttp *()> http;
        // Calls done with a token, or with an empty one when there is no sign-in (or Steam refused it): that is not an
        // error to show.
        std::function<void(QObject *context, std::function<void(const QString &token)> done)> accessToken;
        std::function<Contact(const QString &steamId)> contact;
        // Tests: runs `go` after `ms` instead of the object's own timer, so a test holds the clock.
        std::function<void(int ms, std::function<void()> go)> after;
        // LATTIS_STEAM_WEB_FIXTURES: a folder of canned answers.
        QString fixturesDir;
        // Between polls while the application is not active.
        int pollIntervalMs = 60000;
        // Between polls while it is (a Lattis window has focus).
        int activeIntervalMs = 30000;
        // Becoming active polls at once, but never sooner than this after the last poll started.
        int minGapMs = 10000;
        std::function<bool()> active;
        // Tests: a clock in ms; the default is steady.
        std::function<qint64()> nowMs;
        // After a failed poll, by how many failures in a row (the last one repeats).
        QList<int> backoffMs = {60000, 120000, 300000};
    };

    // One friend with messages not read yet. `text` is empty with Show message text off, or until it is fetched.
    struct Message
    {
        QString steamId;
        QString name;
        QString avatar;
        // The contact's presence, as in Contact.
        QString presence;
        QString text;
        int count = 0;
        QDateTime at;
        // Steam's time of the newest message: a friend writing again is a larger value.
        qint64 lastMessage = 0;

        bool operator==(const Message &) const = default;
    };

    static void setup(const Setup &setup) { pending() = setup; }
    static SteamMessages *instance();

    explicit SteamMessages(const Setup &setup, QObject *parent = nullptr);

    // [steam] friend_messages (on unless it says false).
    bool enabled() const;
    // [steam] message_text (on unless it says false).
    bool textShown() const;

    // The first poll runs delayMs from now, then one pollIntervalMs (or a backoff) after each ends.
    void start(int delayMs = 10000);
    // Polls now. Does nothing during a poll.
    void pollNow();
    // Call when the application became active or inactive. Active polls at once, or when minGapMs has passed since the
    // last poll started; not before the first poll, during one, after a failure, without a sign-in or with the switch off.
    void activeChanged();
    // The delay the next poll was scheduled with; tests read it.
    int nextDelayMs() const { return m_nextDelayMs; }
    // Failed polls in a row.
    int failures() const { return m_failures; }
    bool busy() const { return m_busy; }

    // Friends with unread messages, newest first, without those the user hid until they write again.
    QList<Message> messages() const;
    // Hides the friend's row until they write something newer.
    void dismiss(const QString &steamId);

signals:
    // The list changed (also when only a name, an avatar or a text did).
    void changed();
    // A poll ended, well or not.
    void polled();

private:
    struct Text
    {
        qint64 lastMessage = 0;
        QString text;
    };

    void tick();
    qint64 now() const;
    bool isActive() const { return m_setup.active && m_setup.active(); }
    void schedule(int ms);
    void finishPoll(bool failed);
    void apply(const SteamWebApi::MessageSessions &sessions, qint64 since);
    void fetchTexts(QStringList ids);
    // Ends a poll: looks up the senders nobody knows, then publishes.
    void settle(bool failed);
    QStringList sendersToLookUp() const;
    // Everyone with unread messages who is not in the friends cache: their presence is asked at every poll.
    QStringList sendersToWatch() const;
    QStringList sendersWithoutPicture() const;
    bool contactIsKnown(const QString &id) const;
    // Asks about `ids`; only `named` get a name and a picture from the answer, all get their presence.
    void lookUpSenders(const QStringList &ids, const QStringList &named, std::function<void()> done);
    void fetchSenderPictures(QStringList ids, std::function<void()> done);
    QString avatarFile(const QString &url) const;
    QString contactsPath() const;
    void loadContacts();
    void publish();
    void clearAll();
    SteamSettings settings() const;
    Message messageOf(const SteamWebApi::MessageSession &session) const;
    bool isHeld() const { return m_setup.held && m_setup.held(); }

    Setup m_setup;
    QTimer m_timer;
    int m_generation = 0;
    int m_nextDelayMs = 0;
    int m_failures = 0;
    qint64 m_lastStart = -1;
    bool m_busy = false;
    // Steam's clock at the last good answer.
    qint64 m_timestamp = 0;
    QString m_account;
    // Only while a poll runs; never kept.
    QString m_pollToken;
    // What `changed` last announced, so a poll that found nothing new says nothing.
    QList<Message> m_published;
    QHash<QString, SteamWebApi::MessageSession> m_unread;
    QHash<QString, Text> m_texts;
    // Who the senders are that the friends cache doesn't know: the contacts cache, loaded for m_contactsFor.
    SteamWebApi::ContactsCache m_contacts;
    QString m_contactsFor;
    // Senders whose picture was tried this run (a failed download is not retried until the next run).
    QSet<QString> m_pictureTried;
    // "playing", "online" or "offline" by account, as the last lookup said; not kept between runs.
    QHash<QString, QString> m_presence;
    QHash<QString, qint64> m_dismissed;

    static Setup &pending();
    static inline SteamMessages *s_instance = nullptr;
};

Q_DECLARE_METATYPE(SteamMessages::Message)
