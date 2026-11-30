#include "releasefetcher.h"

#include "atomicwrite.h"
#include "http.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QTimer>

namespace ReleaseFetcher {
namespace {
constexpr qint64 CacheSeconds = 3600;
constexpr qint64 MaxBytes = qint64(4) * 1024 * 1024;
}

QNetworkReply *fetch(const Request &request, QObject *owner, std::function<void(const Answer &)> done)
{
    if (!request.fixtureFile.isEmpty()) {
        QTimer::singleShot(request.fixtureDelayMs, owner,
                           [path = request.fixtureFile, missing = request.fixtureMissing, done = std::move(done)] {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly))
                done({.networkError = missing, .fromCache = true});
            else
                done({.json = file.readAll(), .fromCache = true});
        });
        return nullptr;
    }

    if (request.useCache && !request.cacheFile.isEmpty()) {
        const QFileInfo info(request.cacheFile);
        QFile file(request.cacheFile);
        if (info.exists() && info.lastModified().secsTo(QDateTime::currentDateTime()) < CacheSeconds
            && file.open(QIODevice::ReadOnly)) {
            const QByteArray body = file.readAll();
            QTimer::singleShot(0, owner, [body, done = std::move(done)] { done({.json = body, .fromCache = true}); });
            return nullptr;
        }
    }

    QNetworkRequest asked(request.url.isEmpty() ? request.source.apiUrl() : request.url);
    asked.setRawHeader("Accept", "application/vnd.github+json");
    Http::Policy policy;
    policy.timeoutMs = request.timeoutMs;
    policy.maxBytes = MaxBytes;
    policy.appUserAgent = true;
    policy.abortOnQuit = request.abortOnQuit;
    QNetworkReply *reply = Http::get(asked, policy, owner);
    const QString service = request.source.label();
    QObject::connect(reply, &QNetworkReply::finished, owner, [reply, service, done = std::move(done)] {
        reply->deleteLater();
        // Before the abort's own error: an answer stopped for its size is one to tell about.
        if (Http::tooLarge(reply)) {
            done({.networkError = Http::tooMuch(service)});
            return;
        }
        if (reply->error() == QNetworkReply::OperationCanceledError)
            return;
        const QByteArray body = reply->readAll();
        done({.json = body,
              .networkError = reply->error() == QNetworkReply::NoError ? QString() : reply->errorString()});
    });
    return reply;
}

std::optional<Release> read(const Request &request, const Answer &answer, QString *reason)
{
    QString error;
    const auto release = ReleaseSources::parseRelease(request.source, answer.json, &error, request.assets);
    if (!release) {
        if (answer.fromCache && request.fixtureFile.isEmpty())
            QFile::remove(request.cacheFile);
        *reason = answer.json.isEmpty() && !answer.networkError.isEmpty() ? answer.networkError : error;
        return std::nullopt;
    }
    if (!answer.fromCache && !request.cacheFile.isEmpty()) {
        QDir().mkpath(QFileInfo(request.cacheFile).absolutePath());
        writeAtomically(request.cacheFile, answer.json);
    }
    return release;
}
}
