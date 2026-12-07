#include "http.h"
#include "redact.h"

#include <QCoreApplication>
#include <QEventLoop>
#include <QLoggingCategory>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QTimer>

#include <memory>

Q_LOGGING_CATEGORY(lcHttp, "lattis.http")

namespace Http {
namespace {
constexpr int kCancelPollMs = 50;
constexpr const char *kTimedOut = "timedOut";
constexpr const char *kTooLarge = "tooLarge";
constexpr const char *kQuit = "abortedOnQuit";

QNetworkRequest prepared(QNetworkRequest request, const Policy &policy)
{
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         policy.redirect == Redirect::SameOrigin ? QNetworkRequest::SameOriginRedirectPolicy
                                                                 : QNetworkRequest::NoLessSafeRedirectPolicy);
    if (policy.timeout == Timeout::Transfer && policy.timeoutMs > 0)
        request.setTransferTimeout(policy.timeoutMs);
    if (policy.appUserAgent) {
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QCoreApplication::applicationName() + u'/' + QCoreApplication::applicationVersion());
    }
    return request;
}

bool refused(const Policy &policy, const QUrl &url)
{
    return (policy.fixture && policy.fixture(url)) || !allows(policy, url);
}

void enforce(QNetworkReply *reply, const Policy &policy, QObject *owner)
{
    if (owner)
        QObject::connect(owner, &QObject::destroyed, reply, [reply] { delete reply; });

    if (const qint64 limit = policy.maxBytes; limit > 0) {
        QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply, limit](qint64 received, qint64 total) {
            if ((received > limit || total > limit) && !tooLarge(reply)) {
                reply->setProperty(kTooLarge, true);
                // Without the query, which can hold a key.
                qCDebug(lcHttp).noquote() << "stopped" << reply->url().toString(QUrl::RemoveQuery | QUrl::RemoveUserInfo)
                                          << "after" << received << "bytes: the limit is" << limit;
                reply->abort();
            }
        });
    }

    if (policy.timeout != Timeout::Transfer && policy.timeoutMs > 0) {
        auto *timer = new QTimer(reply);
        timer->setSingleShot(true);
        QObject::connect(timer, &QTimer::timeout, reply, [reply] {
            reply->setProperty(kTimedOut, true);
            reply->abort();
        });
        if (policy.timeout == Timeout::Silence)
            QObject::connect(reply, &QNetworkReply::downloadProgress, timer, qOverload<>(&QTimer::start));
        QObject::connect(reply, &QNetworkReply::finished, timer, &QTimer::stop);
        timer->start(policy.timeoutMs);
    }

    if (policy.cancelled) {
        auto *poll = new QTimer(reply);
        QObject::connect(poll, &QTimer::timeout, reply, [reply, cancelled = policy.cancelled] {
            if (cancelled())
                reply->abort();
        });
        QObject::connect(reply, &QNetworkReply::finished, poll, &QTimer::stop);
        poll->start(kCancelPollMs);
    }

    if (auto *app = QCoreApplication::instance(); app && policy.abortOnQuit) {
        QObject::connect(app, &QCoreApplication::aboutToQuit, reply, [reply] {
            if (reply->isFinished())
                return;
            reply->setProperty(kQuit, true);
            reply->abort();
        });
    }
}
}

QNetworkAccessManager *manager()
{
    static QPointer<QNetworkAccessManager> shared;
    if (!shared) {
        qCDebug(lcHttp) << "network manager created";
        shared = new QNetworkAccessManager(QCoreApplication::instance());
    }
    return shared;
}

bool allows(const Policy &policy, const QUrl &url)
{
    return policy.schemes.isEmpty() || policy.schemes.contains(url.scheme())
           || (policy.localHttp && url.scheme() == QLatin1String("http") && url.host() == QLatin1String("127.0.0.1"));
}

QString errorText(const QNetworkReply *reply)
{
    QString text = reply->errorString();
    // Qt quotes the URL decoded, spaces and all, so only the exact string finds where its query ends.
    for (const QUrl &url : {reply->url(), reply->request().url()})
        text.replace(url.toString(), url.toString(QUrl::RemoveQuery | QUrl::RemoveUserInfo));
    return Redact::text(text);
}

QNetworkReply *get(const QNetworkRequest &request, const Policy &policy, QObject *owner, QNetworkAccessManager *via)
{
    if (refused(policy, request.url()))
        return nullptr;
    QNetworkReply *reply = (via ? via : manager())->get(prepared(request, policy));
    enforce(reply, policy, owner);
    return reply;
}

QNetworkReply *post(const QNetworkRequest &request, const QByteArray &body, const Policy &policy, QObject *owner,
                    QNetworkAccessManager *via)
{
    if (refused(policy, request.url()))
        return nullptr;
    QNetworkReply *reply = (via ? via : manager())->post(prepared(request, policy), body);
    enforce(reply, policy, owner);
    return reply;
}

void fetch(const QNetworkRequest &request, const Policy &policy, const std::function<void(QNetworkReply *)> &read)
{
    QNetworkAccessManager network;
    const std::unique_ptr<QNetworkReply> reply(get(request, policy, nullptr, &network));
    if (!reply)
        return;
    QEventLoop loop;
    QObject::connect(reply.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    read(reply.get());
}

bool timedOut(const QNetworkReply *reply)
{
    return reply->property(kTimedOut).toBool();
}

bool tooLarge(const QNetworkReply *reply)
{
    return reply->property(kTooLarge).toBool();
}

bool abortedOnQuit(const QNetworkReply *reply)
{
    return reply->property(kQuit).toBool();
}

QString unreadable(const QString &service)
{
    return QCoreApplication::translate("Http", "%1 sent an answer the launcher couldn't read").arg(service);
}

QString tooMuch(const QString &service)
{
    return QCoreApplication::translate("Http", "%1 sent more than the launcher accepts").arg(service);
}
}
