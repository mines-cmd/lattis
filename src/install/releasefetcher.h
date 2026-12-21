#pragma once

#include "releasesource.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class GitHubAuth;
class QNetworkReply;

// See docs/code/install.md.
namespace ReleaseFetcher {
struct Request
{
    ReleaseSource source;
    // The file patterns, which pick among a list of pre-releases (ReleaseSources::parseRelease).
    QString assets = QString();
    // Asked instead of source.apiUrl().
    QUrl url = QUrl();
    // Where an answer from the network is kept; empty: it isn't.
    QString cacheFile = QString();
    // Answer from cacheFile while it is younger than cacheMaxAgeSeconds.
    bool useCache = false;
    qint64 cacheMaxAgeSeconds = 3600;
    // Answer from this file after fixtureDelayMs, leaving the network and the cache alone.
    QString fixtureFile = QString();
    QString fixtureMissing = QString(); // the error when that file isn't there
    int fixtureDelayMs = 0;
    int timeoutMs = 15000;
};

struct Answer
{
    QByteArray json = QByteArray();
    QString networkError = QString();
    // Not fresh from the network: the cache's, or a fixture's.
    bool fromCache = false;
    // GitHub said the cached answer is still the newest; json is that answer.
    bool notModified = false;
    QByteArray etag = QByteArray();
};

// A request on its way, from reading the token to the answer. Deletes itself when done or aborted.
class Call : public QObject
{
public:
    Call(Request request, std::function<void(const Answer &)> done, QObject *owner);
    void start();
    // `done` is not called any more.
    void abort();

private:
    void send(const QString &token);
    void answered(const QString &token, const QByteArray &sentEtag);
    void finish(const Answer &answer);

    Request m_request;
    std::function<void(const Answer &)> m_done;
    QPointer<QNetworkReply> m_reply;
    bool m_aborted = false;
};

// Where api.github.com requests get their token; without one they go unsigned.
void setAuth(std::function<GitHubAuth *()> auth);

// Asks for the release. `done` comes later, for `owner`, and not at all once the call is aborted. Returns that call;
// null when the cache or a fixture answers.
Call *fetch(const Request &request, QObject *owner, std::function<void(const Answer &)> done);

// The release in an answer, keeping a good one from the network in the cache and dropping a cached one that doesn't
// parse. `reason` says why there is none.
std::optional<Release> read(const Request &request, const Answer &answer, QString *reason);
}
