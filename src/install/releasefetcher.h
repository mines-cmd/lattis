#pragma once

#include "releasesource.h"

#include <QByteArray>
#include <QString>
#include <QUrl>

#include <functional>
#include <optional>

class QNetworkReply;
class QObject;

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
};

// Asks for the release. `done` comes later, for `owner`, and not at all once the reply is aborted. Returns that reply;
// null when the cache or a fixture answers.
QNetworkReply *fetch(const Request &request, QObject *owner, std::function<void(const Answer &)> done);

// The release in an answer, keeping a good one from the network in the cache and dropping a cached one that doesn't
// parse. `reason` says why there is none.
std::optional<Release> read(const Request &request, const Answer &answer, QString *reason);
}
