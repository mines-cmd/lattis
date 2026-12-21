#include "releasefetcher.h"

#include "atomicwrite.h"
#include "dateformat.h"
#include "githubauth.h"
#include "http.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QTimer>

namespace ReleaseFetcher {
namespace {
constexpr qint64 MaxBytes = qint64(4) * 1024 * 1024;

std::function<GitHubAuth *()> s_auth;

QString etagFile(const QString &cacheFile)
{
    return cacheFile + QStringLiteral(".etag");
}

QUrl urlOf(const Request &request)
{
    return request.url.isEmpty() ? request.source.apiUrl() : request.url;
}

QString limitText(qint64 reset, bool signedIn)
{
    const QString time = DateFormat::shortTime(QDateTime::fromSecsSinceEpoch(reset).time());
    const QString text =
        QCoreApplication::translate("ReleaseFetcher", "GitHub's request limit is used up until %1").arg(time);
    if (signedIn)
        return text;
    return text + QCoreApplication::translate("ReleaseFetcher", ". Sign in to GitHub in Settings for a higher one.");
}
}

Call::Call(Request request, std::function<void(const Answer &)> done, QObject *owner)
    : QObject(owner)
    , m_request(std::move(request))
    , m_done(std::move(done))
{
}

void Call::start()
{
    const QUrl url = urlOf(m_request);
    if (!s_auth || url.scheme() != QLatin1String("https") || url.host() != QLatin1String("api.github.com")) {
        send({});
        return;
    }
    s_auth()->token(this, [this](const QString &token) {
        if (!m_aborted)
            send(token);
    });
}

void Call::abort()
{
    m_aborted = true;
    if (m_reply)
        m_reply->abort();
    deleteLater();
}

void Call::send(const QString &token)
{
    QNetworkRequest asked(urlOf(m_request));
    asked.setRawHeader("Accept", "application/vnd.github+json");
    Http::Policy policy;
    policy.timeoutMs = m_request.timeoutMs;
    policy.maxBytes = MaxBytes;
    policy.appUserAgent = true;
    policy.abortOnQuit = true;
    QByteArray etag;
    if (!token.isEmpty()) {
        asked.setRawHeader("Authorization", "Bearer " + token.toUtf8());
        policy.redirect = Http::Redirect::SameOrigin;
        QFile file(etagFile(m_request.cacheFile));
        if (!m_request.cacheFile.isEmpty() && QFile::exists(m_request.cacheFile) && file.open(QIODevice::ReadOnly))
            etag = file.readAll().trimmed();
        if (!etag.isEmpty())
            asked.setRawHeader("If-None-Match", etag);
    }
    m_reply = Http::get(asked, policy, this);
    connect(m_reply, &QNetworkReply::finished, this, [this, token, etag] { answered(token, etag); });
}

void Call::answered(const QString &token, const QByteArray &sentEtag)
{
    QNetworkReply *reply = m_reply;
    reply->deleteLater();
    if (m_aborted)
        return;
    const QString service = m_request.source.label();
    // Before the abort's own error: an answer stopped for its size is one to tell about.
    if (Http::tooLarge(reply)) {
        finish({.networkError = Http::tooMuch(service)});
        return;
    }
    if (reply->error() == QNetworkReply::OperationCanceledError) {
        deleteLater();
        return;
    }
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (status == 401 && !token.isEmpty()) {
        s_auth()->tokenRefused(token);
        send({});
        return;
    }
    if (status == 304 && !sentEtag.isEmpty()) {
        QFile file(m_request.cacheFile);
        if (!file.open(QIODevice::ReadWrite)) {
            finish({.networkError = Http::unreadable(service)});
            return;
        }
        const QByteArray body = file.readAll();
        file.setFileTime(QDateTime::currentDateTime(), QFileDevice::FileModificationTime);
        finish({.json = body, .notModified = true, .etag = sentEtag});
        return;
    }
    if ((status == 403 || status == 429) && m_request.source.host == ReleaseSource::Host::GitHub
        && reply->rawHeader("x-ratelimit-remaining") == "0") {
        // Without the body: its own message would be shown instead of this one.
        finish({.networkError = limitText(reply->rawHeader("x-ratelimit-reset").toLongLong(), !token.isEmpty())});
        return;
    }
    const bool ok = reply->error() == QNetworkReply::NoError;
    finish({.json = reply->readAll(),
            .networkError = ok ? QString() : Http::errorText(reply),
            .etag = ok ? reply->rawHeader("ETag") : QByteArray()});
}

void Call::finish(const Answer &answer)
{
    deleteLater();
    const auto done = std::move(m_done);
    done(answer);
}

void setAuth(std::function<GitHubAuth *()> auth)
{
    s_auth = std::move(auth);
}

Call *fetch(const Request &request, QObject *owner, std::function<void(const Answer &)> done)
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
        if (info.exists() && info.lastModified().secsTo(QDateTime::currentDateTime()) < request.cacheMaxAgeSeconds
            && file.open(QIODevice::ReadOnly)) {
            const QByteArray body = file.readAll();
            QTimer::singleShot(0, owner, [body, done = std::move(done)] { done({.json = body, .fromCache = true}); });
            return nullptr;
        }
    }

    auto *call = new Call(request, std::move(done), owner);
    call->start();
    return call;
}

std::optional<Release> read(const Request &request, const Answer &answer, QString *reason)
{
    QString error;
    const auto release = ReleaseSources::parseRelease(request.source, answer.json, &error, request.assets);
    if (!release) {
        if ((answer.fromCache || answer.notModified) && request.fixtureFile.isEmpty()) {
            QFile::remove(request.cacheFile);
            QFile::remove(etagFile(request.cacheFile));
        }
        *reason = answer.json.isEmpty() && !answer.networkError.isEmpty() ? answer.networkError : error;
        return std::nullopt;
    }
    if (!answer.fromCache && !request.cacheFile.isEmpty()) {
        QDir().mkpath(QFileInfo(request.cacheFile).absolutePath());
        if (writeAtomically(request.cacheFile, answer.json).isEmpty()) {
            if (answer.etag.isEmpty())
                QFile::remove(etagFile(request.cacheFile));
            else
                writeAtomically(etagFile(request.cacheFile), answer.etag);
        }
    }
    return release;
}
}
