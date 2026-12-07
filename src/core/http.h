#pragma once

#include <QNetworkRequest>
#include <QStringList>

#include <functional>

class QNetworkAccessManager;
class QNetworkReply;
class QObject;

// See docs/code/core.md.
namespace Http {
enum class Redirect { NoLessSafe, SameOrigin };

enum class Timeout {
    Transfer, // QNetworkRequest's transfer timeout: the reply fails with Qt's own error
    Silence,  // aborted after timeoutMs without downloaded bytes; timedOut() tells
    Total,    // aborted timeoutMs after it was sent, however much has arrived
};

struct Policy
{
    Redirect redirect = Redirect::NoLessSafe;
    Timeout timeout = Timeout::Transfer;
    int timeoutMs = 0;    // 0: none
    qint64 maxBytes = 0;  // 0: no limit
    QStringList schemes;  // empty: any
    bool localHttp = false; // http: on 127.0.0.1 passes `schemes` too (a fixture's own server)
    bool appUserAgent = false;
    bool abortOnQuit = false;
    std::function<bool()> cancelled; // polled every 50 ms on the request's thread
    // Asked before anything is sent: true means the request is answered elsewhere, or not at all.
    std::function<bool(const QUrl &)> fixture;
};

// The app's one manager, made on first use. It belongs to the main thread.
QNetworkAccessManager *manager();

bool allows(const Policy &policy, const QUrl &url);

// Null when the policy's fixture answered or its schemes refuse the URL. The reply is deleted with `owner`, and is
// sent through `via` (null: manager()).
QNetworkReply *get(const QNetworkRequest &request, const Policy &policy, QObject *owner = nullptr,
                   QNetworkAccessManager *via = nullptr);
QNetworkReply *post(const QNetworkRequest &request, const QByteArray &body, const Policy &policy,
                    QObject *owner = nullptr, QNetworkAccessManager *via = nullptr);

// Runs a GET to its end on the calling thread, with a manager of its own (a manager stays on its thread), and hands
// the finished reply to `read`. Nothing is called when get() would give null.
void fetch(const QNetworkRequest &request, const Policy &policy, const std::function<void(QNetworkReply *)> &read);

// Why a finished reply was aborted by its policy.
bool timedOut(const QNetworkReply *reply);
bool tooLarge(const QNetworkReply *reply);
bool abortedOnQuit(const QNetworkReply *reply);

// reply->errorString() without the queries of the URLs it quotes, which can hold keys and signatures.
QString errorText(const QNetworkReply *reply);

// "<service> sent an answer the launcher couldn't read", for an answer that arrived and can't be understood.
QString unreadable(const QString &service);
// "<service> sent more than the launcher accepts", for an answer that was too large.
QString tooMuch(const QString &service);
}
