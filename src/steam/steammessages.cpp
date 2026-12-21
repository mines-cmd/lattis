#include "steammessages.h"
#include "metadatahttp.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QTimeZone>

#include <algorithm>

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
    m_told.clear();
    m_timestamp = 0;
    m_published.clear();
    if (had)
        emit changed();
}

void SteamMessages::finishPoll(bool failed)
{
    m_busy = false;
    m_pollToken.clear();
    int delay = m_setup.pollIntervalMs;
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
    m_timer.stop();
    // A tick that came from pollNow() makes the scheduled one stale.
    ++m_generation;

    const QString id = m_setup.steamId ? m_setup.steamId() : QString();
    if (id != m_account) {
        clearAll();
        m_account = id;
    }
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
        publish();
        finishPoll(false);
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
            publish();
            finishPoll(true);
            return;
        }
        const SteamWebApi::RecentMessages recent = SteamWebApi::parseRecentMessages(reply.json);
        if (!recent.ok) {
            publish();
            finishPoll(true);
            return;
        }
        if (!recent.items.isEmpty())
            m_texts.insert(friendId, {lastMessage, recent.items.last().text});
        fetchTexts(ids);
    });
}

SteamMessages::Message SteamMessages::messageOf(const SteamWebApi::MessageSession &session) const
{
    Message m;
    m.steamId = session.steamId();
    const Contact contact = m_setup.contact ? m_setup.contact(m.steamId) : Contact();
    m.name = contact.known && !contact.name.isEmpty() ? contact.name : tr("Steam user");
    m.avatar = contact.known ? contact.avatarPath : QString();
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
    for (const Message &m : now) {
        if (m_told.value(m.steamId) >= m.lastMessage)
            continue;
        m_told.insert(m.steamId, m.lastMessage);
        emit arrived(m);
    }
}
