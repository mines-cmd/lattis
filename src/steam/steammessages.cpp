#include "steammessages.h"
#include "metadatahttp.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QLoggingCategory>
#include <QTimeZone>
#include <QUrl>

#include <algorithm>
#include <chrono>

Q_LOGGING_CATEGORY(lcSteamMessages, "lattis.steam.messages")

SteamMessages::Setup &SteamMessages::pending()
{
    static Setup setup;
    return setup;
}

SteamMessages *SteamMessages::instance()
{
    if (!s_instance)
        s_instance = new SteamMessages(pending(), QCoreApplication::instance());
    return s_instance;
}

SteamMessages::SteamMessages(const Setup &setup, QObject *parent) : QObject(parent), m_setup(setup)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &SteamMessages::tick);
}

SteamSettings SteamMessages::settings() const
{
    QFile file(QDir(m_setup.dataDir).filePath(QStringLiteral("settings.toml")));
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    return parseSteamSettings(bytes, QStringLiteral("settings.toml")).value;
}

bool SteamMessages::enabled() const
{
    return settings().friendMessages;
}

bool SteamMessages::textShown() const
{
    return settings().messageText;
}

void SteamMessages::start(int delayMs)
{
    schedule(delayMs);
}

void SteamMessages::pollNow()
{
    tick();
}

qint64 SteamMessages::now() const
{
    if (m_setup.nowMs)
        return m_setup.nowMs();
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void SteamMessages::activeChanged()
{
    if (!isActive() || m_busy || m_failures > 0 || m_lastStart < 0)
        return;
    if (isHeld() || !m_setup.steamId || m_setup.steamId().isEmpty() || !settings().friendMessages)
        return;
    const qint64 wait = m_setup.minGapMs - (now() - m_lastStart);
    if (wait <= 0)
        tick();
    else
        schedule(int(wait));
}

void SteamMessages::schedule(int ms)
{
    m_nextDelayMs = ms;
    const int generation = ++m_generation;
    if (m_setup.after) {
        m_setup.after(ms, [this, generation] {
            if (generation == m_generation)
                tick();
        });
        return;
    }
    m_timer.start(ms);
}

void SteamMessages::clearAll()
{
    const bool had = !m_unread.isEmpty();
    m_unread.clear();
    m_texts.clear();
    m_dismissed.clear();
    m_timestamp = 0;
    m_published.clear();
    if (had)
        emit changed();
}

void SteamMessages::finishPoll(bool failed)
{
    m_busy = false;
    m_pollToken.clear();
    int delay = isActive() ? m_setup.activeIntervalMs : m_setup.pollIntervalMs;
    if (failed) {
        ++m_failures;
        if (!m_setup.backoffMs.isEmpty())
            delay = m_setup.backoffMs.at(qMin<qsizetype>(m_failures, m_setup.backoffMs.size()) - 1);
    } else {
        m_failures = 0;
    }
    schedule(delay);
    emit polled();
}

void SteamMessages::tick()
{
    if (m_busy)
        return;
    m_busy = true;
    m_lastStart = now();
    m_timer.stop();
    // A tick that came from pollNow() makes the scheduled one stale.
    ++m_generation;

    const QString id = m_setup.steamId ? m_setup.steamId() : QString();
    if (id != m_account) {
        clearAll();
        m_account = id;
    }
    if (!id.isEmpty())
        loadContacts();
    MetadataHttp *http = m_setup.http ? m_setup.http() : nullptr;
    if (isHeld() || id.isEmpty() || !http || !m_setup.accessToken) {
        finishPoll(false);
        return;
    }
    if (!settings().friendMessages) {
        clearAll();
        finishPoll(false);
        return;
    }
    if (!m_setup.fixturesDir.isEmpty())
        http->setSteamWebFixturesDir(m_setup.fixturesDir);

    const QString account = m_account;
    m_setup.accessToken(this, [this, account, http](const QString &token) {
        if (account != m_account) {
            finishPoll(false);
            return;
        }
        if (token.isEmpty()) {
            clearAll();
            finishPoll(false);
            return;
        }
        // Reading a conversation elsewhere doesn't move its last message, so while anyone is unread every poll asks for
        // all the sessions; with none unread, only the ones with news.
        const qint64 since = m_unread.isEmpty() ? m_timestamp : 0;
        const SteamWebApi::Request request = SteamWebApi::activeMessageSessionsRequest(since, token);
        http->steamWeb(request.path, request.query, this, [this, since, token, http](const MetadataReply &reply) {
            // No x-eresult at all is not an eresult; only a different one is refused.
            if (!reply.ok() || (reply.eresult != 0 && reply.eresult != SteamWebApi::kEresultOk)) {
                qCInfo(lcSteamMessages) << "the messages poll failed:" << reply.status << reply.eresult;
                finishPoll(true);
                return;
            }
            const SteamWebApi::MessageSessions sessions = SteamWebApi::parseMessageSessions(reply.json);
            if (!sessions.ok) {
                qCInfo(lcSteamMessages) << "the messages answer was not readable";
                finishPoll(true);
                return;
            }
            apply(sessions, since);
            QStringList wanted;
            if (!settings().messageText) {
                m_texts.clear();
            } else {
                for (const auto &session : std::as_const(m_unread)) {
                    const auto text = m_texts.constFind(session.steamId());
                    if (text == m_texts.cend() || text->lastMessage != session.lastMessage)
                        wanted.append(session.steamId());
                }
            }
            m_pollToken = token;
            fetchTexts(wanted);
        });
    });
}

void SteamMessages::apply(const SteamWebApi::MessageSessions &sessions, qint64 since)
{
    if (since == 0)
        m_unread.clear();
    for (const SteamWebApi::MessageSession &session : sessions.items) {
        if (session.unread > 0)
            m_unread.insert(session.steamId(), session);
        else
            m_unread.remove(session.steamId());
    }
    if (sessions.timestamp > 0)
        m_timestamp = sessions.timestamp;
    for (auto it = m_texts.begin(); it != m_texts.end();) {
        it = m_unread.contains(it.key()) ? std::next(it) : m_texts.erase(it);
    }
}

// One at a time; a failure ends the poll as failed but still shows what is known.
void SteamMessages::fetchTexts(QStringList ids)
{
    if (ids.isEmpty()) {
        settle(false);
        return;
    }
    const QString friendId = ids.takeFirst();
    const auto session = m_unread.constFind(friendId);
    MetadataHttp *http = m_setup.http ? m_setup.http() : nullptr;
    if (session == m_unread.cend() || !http) {
        fetchTexts(ids);
        return;
    }
    const qint64 lastMessage = session->lastMessage;
    const SteamWebApi::Request request
        = SteamWebApi::recentMessagesRequest(m_account, friendId, 1, m_pollToken);
    http->steamWeb(request.path, request.query, this, [this, ids, friendId, lastMessage](const MetadataReply &reply) {
        if (!reply.ok() || (reply.eresult != 0 && reply.eresult != SteamWebApi::kEresultOk)) {
            qCInfo(lcSteamMessages) << "a message's text could not be fetched:" << reply.status << reply.eresult;
            // The rest would meet the same answer; the next poll tries again.
            settle(true);
            return;
        }
        const SteamWebApi::RecentMessages recent = SteamWebApi::parseRecentMessages(reply.json);
        if (!recent.ok) {
            settle(true);
            return;
        }
        if (!recent.items.isEmpty())
            m_texts.insert(friendId, {lastMessage, recent.items.last().text});
        fetchTexts(ids);
    });
}

void SteamMessages::settle(bool failed)
{
    const QStringList ask = sendersToLookUp();
    QStringList watch = ask;
    for (const QString &id : sendersToWatch()) {
        if (!watch.contains(id))
            watch.append(id);
    }
    watch = watch.mid(0, SteamWebApi::kUserSummariesBatch);
    // The rows show at once ("Steam user" for a sender with no entry yet). A stale entry keeps its old name meanwhile and
    // is refreshed in the same request.
    publish();
    lookUpSenders(watch, ask, [this, failed] {
        fetchSenderPictures(sendersWithoutPicture(), [this, failed] {
            publish();
            finishPoll(failed);
        });
    });
}

bool SteamMessages::contactIsKnown(const QString &id) const
{
    const Contact contact = m_setup.contact ? m_setup.contact(id) : Contact();
    return contact.known && !contact.name.isEmpty();
}

// The senders that are in neither the friends cache nor the contacts cache, or whose entry is a week old.
QStringList SteamMessages::sendersToLookUp() const
{
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QStringList ids;
    for (const SteamWebApi::MessageSession &session : m_unread) {
        const QString id = session.steamId();
        const auto dismissed = m_dismissed.constFind(id);
        if (dismissed != m_dismissed.cend() && session.lastMessage <= dismissed.value())
            continue;
        if (contactIsKnown(id))
            continue;
        const auto entry = m_contacts.contacts.constFind(id);
        if (entry == m_contacts.contacts.cend() || !entry->fetched.isValid()
            || entry->fetched.secsTo(now) > SteamWebApi::kContactMaxAgeSeconds)
            ids.append(id);
    }
    ids.sort();
    return ids.mid(0, SteamWebApi::kUserSummariesBatch);
}

QStringList SteamMessages::sendersToWatch() const
{
    QStringList ids;
    for (const SteamWebApi::MessageSession &session : m_unread) {
        const QString id = session.steamId();
        const auto dismissed = m_dismissed.constFind(id);
        if (dismissed != m_dismissed.cend() && session.lastMessage <= dismissed.value())
            continue;
        if (contactIsKnown(id))
            continue;
        ids.append(id);
    }
    ids.sort();
    return ids;
}

// Cached senders whose picture isn't on disk yet and wasn't tried this run.
QStringList SteamMessages::sendersWithoutPicture() const
{
    QStringList ids;
    for (const SteamWebApi::MessageSession &session : m_unread) {
        const QString id = session.steamId();
        const auto entry = m_contacts.contacts.constFind(id);
        if (entry == m_contacts.contacts.cend() || contactIsKnown(id) || m_pictureTried.contains(id))
            continue;
        if (const QString file = avatarFile(entry->avatarUrl); !file.isEmpty() && !QFile::exists(file))
            ids.append(id);
    }
    return ids;
}

QString SteamMessages::contactsPath() const
{
    return m_setup.cacheDir.isEmpty() || m_setup.cacheKey.isEmpty()
        ? QString()
        : SteamWebApi::contactsCachePath(m_setup.cacheDir, m_setup.cacheKey);
}

// The cache of another account is ignored (and replaced at the next save).
void SteamMessages::loadContacts()
{
    if (m_contactsFor == m_account)
        return;
    m_contactsFor = m_account;
    m_contacts = {};
    m_pictureTried.clear();
    m_presence.clear();
    SteamWebApi::ContactsCache loaded;
    if (const QString path = contactsPath(); !path.isEmpty() && SteamWebApi::loadContactsCache(path, &loaded)
        && loaded.steamId == m_account)
        m_contacts = loaded;
    m_contacts.steamId = m_account;
}

void SteamMessages::lookUpSenders(const QStringList &ids, const QStringList &named, std::function<void()> done)
{
    MetadataHttp *http = m_setup.http ? m_setup.http() : nullptr;
    if (ids.isEmpty() || !http || m_pollToken.isEmpty()) {
        done();
        return;
    }
    const SteamWebApi::Request request = SteamWebApi::userSummariesRequest(ids, m_pollToken);
    http->steamWeb(request.path, request.query, this, [this, ids, named, done = std::move(done)](const MetadataReply &reply) {
        // A failed lookup is not a failed poll: a new sender stays "Steam user", an old entry stays as it was, and the
        // next poll asks again.
        if (!reply.ok() || (reply.eresult != 0 && reply.eresult != SteamWebApi::kEresultOk)) {
            qCInfo(lcSteamMessages) << "the senders' names could not be fetched:" << reply.status << reply.eresult;
            done();
            return;
        }
        const SteamWebApi::Parsed<SteamWebApi::UserSummary> summaries = SteamWebApi::parseUserSummaries(reply.json);
        if (!summaries.ok) {
            qCInfo(lcSteamMessages) << "the senders' names answer was not readable";
            done();
            return;
        }
        const QDateTime now = QDateTime::currentDateTimeUtc();
        bool any = false;
        for (const SteamWebApi::UserSummary &s : summaries.items) {
            // Only what was asked for: an answer never names someone else.
            if (!ids.contains(s.steamId))
                continue;
            if (s.personaState >= 0)
                m_presence.insert(s.steamId, s.gameId > 0 ? QStringLiteral("playing")
                                  : s.personaState > 0 ? QStringLiteral("online") : QStringLiteral("offline"));
            if (!named.contains(s.steamId))
                continue;
            m_contacts.contacts.insert(s.steamId, {s.name, s.avatarUrl, now});
            m_pictureTried.remove(s.steamId);
            any = true;
        }
        if (any && !contactsPath().isEmpty() && !SteamWebApi::saveContactsCache(contactsPath(), m_contacts))
            qCWarning(lcSteamMessages) << "could not save the contacts cache";
        done();
    });
}

QString SteamMessages::avatarFile(const QString &url) const
{
    const QString name = SteamWebApi::pictureName(url);
    return name.isEmpty() || m_setup.cacheDir.isEmpty()
        ? QString()
        : QDir(m_setup.cacheDir).filePath(QStringLiteral("steam-avatars/") + name);
}

// The pictures share SteamFriends' folder; its cleanup keeps what a steam-contacts-*.json names.
void SteamMessages::fetchSenderPictures(QStringList ids, std::function<void()> done)
{
    if (ids.isEmpty()) {
        done();
        return;
    }
    const QString id = ids.takeFirst();
    m_pictureTried.insert(id);
    const QString url = m_contacts.contacts.value(id).avatarUrl;
    const QString path = avatarFile(url);
    QDir().mkpath(QFileInfo(path).absolutePath());
    MetadataHttp *http = m_setup.http ? m_setup.http() : nullptr;
    auto next = [this, ids, done = std::move(done)]() mutable { fetchSenderPictures(ids, std::move(done)); };

    if (!m_setup.fixturesDir.isEmpty()) {
        const QString given = QDir(m_setup.fixturesDir).filePath(QStringLiteral("avatars/") + SteamWebApi::pictureName(url));
        if (!QFile::exists(given) || !QFile::copy(given, path)) {
            QImage image(64, 64, QImage::Format_RGB32);
            image.fill(QColor::fromHsv(int(qHash(url) % 360), 120, 200));
            image.save(path, "PNG");
        }
        next();
        return;
    }
    if (!http) {
        next();
        return;
    }
    http->download(QUrl(url), SteamWebApi::pictureName(url), this,
                   [path, next = std::move(next)](const QString &file, const QString &error, int) mutable {
                       if (error.isEmpty() && !file.isEmpty()) {
                           QFile::remove(path);
                           if (!QFile::rename(file, path))
                               QFile::copy(file, path);
                           QFile::remove(file);
                       }
                       next();
                   }, QStringLiteral("senders"));
}

SteamMessages::Message SteamMessages::messageOf(const SteamWebApi::MessageSession &session) const
{
    Message m;
    m.steamId = session.steamId();
    const Contact contact = m_setup.contact ? m_setup.contact(m.steamId) : Contact();
    if (contact.known && !contact.name.isEmpty()) {
        m.name = contact.name;
        m.avatar = contact.avatarPath;
        m.presence = contact.presence;
    } else if (const auto entry = m_contacts.contacts.constFind(m.steamId); entry != m_contacts.contacts.cend()) {
        m.name = entry->name;
        if (const QString file = avatarFile(entry->avatarUrl); !file.isEmpty() && QFile::exists(file))
            m.avatar = file;
    } else {
        m.name = tr("Steam user");
        m.avatar = contact.known ? contact.avatarPath : QString();
    }
    if (m.presence.isEmpty())
        m.presence = m_presence.value(m.steamId);
    if (const auto text = m_texts.constFind(m.steamId); text != m_texts.cend() && text->lastMessage == session.lastMessage)
        m.text = text->text;
    m.count = session.unread;
    m.lastMessage = session.lastMessage;
    m.at = QDateTime::fromSecsSinceEpoch(session.lastMessage, QTimeZone::UTC);
    return m;
}

QList<SteamMessages::Message> SteamMessages::messages() const
{
    QList<Message> out;
    for (const SteamWebApi::MessageSession &session : m_unread) {
        const auto dismissed = m_dismissed.constFind(session.steamId());
        if (dismissed != m_dismissed.cend() && session.lastMessage <= dismissed.value())
            continue;
        out.append(messageOf(session));
    }
    std::ranges::sort(out, [](const Message &a, const Message &b) {
        return a.lastMessage != b.lastMessage ? a.lastMessage > b.lastMessage : a.steamId < b.steamId;
    });
    return out;
}

void SteamMessages::dismiss(const QString &steamId)
{
    const auto session = m_unread.constFind(steamId);
    if (session == m_unread.cend())
        return;
    m_dismissed.insert(steamId, session->lastMessage);
    m_published = messages();
    emit changed();
}

void SteamMessages::publish()
{
    const QList<Message> now = messages();
    // What was dismissed and has been read since needs no memory.
    for (auto it = m_dismissed.begin(); it != m_dismissed.end();)
        it = m_unread.contains(it.key()) ? std::next(it) : m_dismissed.erase(it);
    if (now != m_published) {
        m_published = now;
        emit changed();
    }
}
