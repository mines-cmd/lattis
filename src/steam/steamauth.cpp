#include "steamauth.h"
#include "http.h"

#include <QFutureWatcher>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkCookie>
#include <QNetworkCookieJar>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QUuid>
#include <QtConcurrent>

class SteamCookieJar : public QNetworkCookieJar
{
public:
    void clear() { setAllCookies({}); }
};

namespace {
constexpr int kPlatformWebBrowser = 2;
constexpr int kOk = 1;
// The session Steam shows on the authorized devices page as a browser; bumped now and then. Browser-type sessions
// can't honestly send anything else, and an app-type one is what Steam flags as a possible takeover.
const QString kUserAgent = QStringLiteral("Mozilla/5.0 (X11; Linux x86_64; rv:146.0) Gecko/20100101 Firefox/146.0");
const QString kWebsiteId = QStringLiteral("Store");
const QString kLoginCookie = QStringLiteral("steamLoginSecure");
// The QR session ran out: Steam answers Expired, then DuplicateRequest once it's forgotten.
constexpr int kExpired = 27;
constexpr int kDuplicateRequest = 9;
// Answers that say Steam or the network had a problem, not that the sign-in is over.
const QList<int> kTransient = {2, 3, 16, 20, 84};
constexpr int kMinPollMs = 10;
constexpr int kMaxPollFailures = 5;
constexpr int kTokenMarginSeconds = 60;

Http::Policy webPolicy()
{
    Http::Policy policy;
    policy.schemes = {QStringLiteral("https")};
    policy.localHttp = true;
    return policy;
}

bool inDomain(const QString &host, const QString &domain)
{
    return host == domain || host.endsWith(u'.' + domain);
}

bool sameServer(const QUrl &a, const QUrl &b)
{
    return a.host() == b.host() && a.port(0) == b.port(0);
}

// The JWT in the login cookie: "<steamid>||<jwt>", URL-encoded.
QString cookieToken(const QList<QNetworkCookie> &cookies)
{
    for (const QNetworkCookie &cookie : cookies) {
        if (QString::fromUtf8(cookie.name()) == kLoginCookie) {
            const QString value = QUrl::fromPercentEncoding(cookie.value());
            const qsizetype split = value.lastIndexOf(QLatin1String("||"));
            return split < 0 ? value : value.mid(split + 2);
        }
    }
    return {};
}

QUrl storeRoot(QUrl store)
{
    store.setPath(QStringLiteral("/"));
    store.setQuery(QString());
    return store;
}

QString storeRedirect(const QUrl &store, const QString &path)
{
    return store.toString(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment) + u'/' + path;
}

QByteArray formBody(const QList<std::pair<QString, QString>> &fields)
{
    QByteArray body;
    for (const auto &[name, value] : fields) {
        if (!body.isEmpty())
            body += '&';
        body += name.toUtf8() + '=' + QUrl::toPercentEncoding(value);
    }
    return body;
}

QString interfaceMethod(const QString &name)
{
    return QStringLiteral("/IAuthenticationService/%1/v1/").arg(name);
}

// Runs `work` on a worker thread (the keyring can block on a prompt) and `done` on the main one, then `next`.
template<typename Result, typename Work, typename Done>
void inBackground(QObject *context, Work work, Done done, std::function<void()> next = {})
{
    auto *watcher = new QFutureWatcher<Result>(context);
    QObject::connect(watcher, &QFutureWatcherBase::finished, context, [watcher, done, next] {
        done(watcher->result());
        watcher->deleteLater();
        if (next)
            next();
    });
    watcher->setFuture(QtConcurrent::run(std::move(work)));
}
}

void SteamAuth::enqueue(std::function<void()> start)
{
    m_jobs.push_back(std::move(start));
    if (!m_jobRunning)
        jobFinished();
}

void SteamAuth::jobFinished()
{
    if (m_jobs.empty()) {
        m_jobRunning = false;
        return;
    }
    m_jobRunning = true;
    auto next = std::move(m_jobs.front());
    m_jobs.pop_front();
    next();
}

SteamAuth::SteamAuth(std::shared_ptr<SecretStore> store, QUrl apiBase, QUrl loginBase, QUrl storeBase, QObject *parent)
    : QObject(parent)
    , m_store(std::move(store))
    , m_base(std::move(apiBase))
    , m_loginBase(std::move(loginBase))
    , m_storeBase(std::move(storeBase))
    , m_net(new QNetworkAccessManager(this))
    , m_jar(new SteamCookieJar)
{
    m_net->setCookieJar(m_jar);
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &SteamAuth::poll);
}

SteamAuth::~SteamAuth()
{
    ++m_generation;
    if (m_pending)
        m_pending->abort();
}

SteamAuth::TokenClaims SteamAuth::parseToken(const QByteArray &jwt)
{
    TokenClaims claims;
    const QList<QByteArray> parts = jwt.split('.');
    if (parts.size() != 3)
        return claims;
    const QByteArray payload = QByteArray::fromBase64(parts.at(1), QByteArray::Base64UrlEncoding
                                                                       | QByteArray::OmitTrailingEquals);
    const QJsonObject object = QJsonDocument::fromJson(payload).object();
    if (!object.contains(QLatin1String("sub")) || !object.contains(QLatin1String("exp")))
        return claims;
    const QJsonValue audience = object.value(QLatin1String("aud"));
    if (audience.isString()) {
        claims.audience = {audience.toString()};
    } else {
        for (const QJsonValue &entry : audience.toArray())
            claims.audience.append(entry.toString());
    }
    claims.subject = object.value(QLatin1String("sub")).toString();
    claims.expires = QDateTime::fromSecsSinceEpoch(qint64(object.value(QLatin1String("exp")).toDouble()));
    claims.valid = !claims.subject.isEmpty();
    return claims;
}

SecretStore::Attributes SteamAuth::itemAttributes(const QString &steamId)
{
    return {{QStringLiteral("application"), QStringLiteral("lattis")}, {QStringLiteral("steamid"), steamId}};
}

void SteamAuth::post(const QString &method, const QJsonObject &input, AnswerCallback done)
{
    QUrl url = m_base;
    url.setPath(url.path() + interfaceMethod(method));
    const QByteArray body = "input_json="
        + QUrl::toPercentEncoding(QString::fromUtf8(QJsonDocument(input).toJson(QJsonDocument::Compact)));
    QNetworkReply *reply = Http::post(requestFor(url), body, webPolicy(), this, m_net);
    if (!reply) {
        QMetaObject::invokeMethod(this, [done = std::move(done)] { done({0, {}, QStringLiteral("Steam address refused")}); },
                                  Qt::QueuedConnection);
        return;
    }
    m_pending = reply;
    const int generation = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, done = std::move(done)] {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        Answer answer;
        const QByteArray eresult = reply->rawHeader("x-eresult");
        if (reply->error() != QNetworkReply::NoError && reply->error() != QNetworkReply::ProtocolInvalidOperationError
            && reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() != 200) {
            answer.networkError = Http::errorText(reply);
        } else if (eresult.isEmpty()) {
            answer.networkError = QStringLiteral("Steam sent no result");
        } else {
            answer.eresult = eresult.toInt();
            answer.response = QJsonDocument::fromJson(reply->readAll()).object().value(QLatin1String("response")).toObject();
        }
        done(answer);
    });
}

bool SteamAuth::isSteamHost(const QUrl &url) const
{
    const QString host = url.host().toLower();
    return inDomain(host, QStringLiteral("steampowered.com")) || inDomain(host, QStringLiteral("steamcommunity.com"))
        || sameServer(url, m_base) || sameServer(url, m_loginBase) || sameServer(url, m_storeBase);
}

QNetworkRequest SteamAuth::requestFor(const QUrl &url) const
{
    QNetworkRequest request(url);
    if (isSteamHost(url)) {
        request.setHeader(QNetworkRequest::UserAgentHeader, kUserAgent);
        const QByteArray origin = m_storeBase.toString(QUrl::RemovePath | QUrl::RemoveQuery | QUrl::RemoveFragment).toUtf8();
        request.setRawHeader("Origin", origin);
        request.setRawHeader("Referer", origin + "/");
    }
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    return request;
}

void SteamAuth::send(const QUrl &url, const std::optional<QByteArray> &body, RawCallback done)
{
    QNetworkReply *reply = body ? Http::post(requestFor(url), *body, webPolicy(), this, m_net)
                                : Http::get(requestFor(url), webPolicy(), this, m_net);
    if (!reply) {
        QMetaObject::invokeMethod(this, [done = std::move(done)] { done({0, {}, QStringLiteral("Steam address refused")}); },
                                  Qt::QueuedConnection);
        return;
    }
    m_pending = reply;
    const int generation = m_generation;
    connect(reply, &QNetworkReply::finished, this, [this, reply, generation, done = std::move(done)] {
        reply->deleteLater();
        if (generation != m_generation)
            return;
        Raw raw;
        raw.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        raw.body = reply->readAll();
        if (raw.status == 0 || raw.status >= 500)
            raw.networkError = Http::errorText(reply);
        done(raw);
    });
}

void SteamAuth::setStatus(Status status, const QString &error)
{
    m_error = error;
    if (m_status == status)
        return;
    m_status = status;
    emit statusChanged();
}

void SteamAuth::startSignIn()
{
    cancel();
    const int generation = m_generation;
    QJsonObject input;
    input.insert(QLatin1String("device_friendly_name"), kUserAgent);
    input.insert(QLatin1String("platform_type"), kPlatformWebBrowser);
    input.insert(QLatin1String("website_id"), kWebsiteId);
    input.insert(QLatin1String("device_details"),
                 QJsonObject{{"device_friendly_name", kUserAgent}, {"platform_type", kPlatformWebBrowser}});
    post(QStringLiteral("BeginAuthSessionViaQR"), input, [this, generation](const Answer &answer) {
        if (generation != m_generation)
            return;
        const QString url = answer.response.value(QLatin1String("challenge_url")).toString();
        if (!answer.networkError.isEmpty() || answer.eresult != kOk || url.isEmpty()) {
            setStatus(Status::SignedOut, answer.networkError.isEmpty()
                          ? QStringLiteral("Steam refused the sign-in (%1)").arg(answer.eresult)
                          : answer.networkError);
            return;
        }
        m_challengeUrl = url;
        m_clientId = answer.response.value(QLatin1String("client_id")).toString();
        m_requestId = answer.response.value(QLatin1String("request_id")).toString();
        m_pollIntervalMs = std::max(kMinPollMs, int(answer.response.value(QLatin1String("interval")).toDouble(5) * 1000));
        m_pollFailures = 0;
        emit challengeUrlChanged();
        setStatus(Status::Waiting);
        schedulePoll();
    });
}

void SteamAuth::schedulePoll()
{
    m_pollTimer.start(m_pollIntervalMs);
}

void SteamAuth::poll()
{
    const int generation = m_generation;
    QJsonObject input;
    input.insert(QLatin1String("client_id"), m_clientId);
    input.insert(QLatin1String("request_id"), m_requestId);
    post(QStringLiteral("PollAuthSessionStatus"), input, [this, generation](const Answer &answer) {
        if (generation != m_generation)
            return;
        if (!answer.networkError.isEmpty() || kTransient.contains(answer.eresult)) {
            if (++m_pollFailures >= kMaxPollFailures) {
                m_challengeUrl.clear();
                emit challengeUrlChanged();
                setStatus(Status::SignedOut, answer.networkError.isEmpty()
                              ? QStringLiteral("Steam did not answer") : answer.networkError);
                return;
            }
            schedulePoll();
            return;
        }
        m_pollFailures = 0;
        if (answer.eresult == kExpired || answer.eresult == kDuplicateRequest) {
            m_challengeUrl.clear();
            emit challengeUrlChanged();
            setStatus(Status::CodeExpired);
            return;
        }
        if (answer.eresult != kOk) {
            m_challengeUrl.clear();
            emit challengeUrlChanged();
            setStatus(Status::SignedOut, QStringLiteral("Steam refused the sign-in (%1)").arg(answer.eresult));
            return;
        }
        if (!answer.response.value(QLatin1String("refresh_token")).toString().isEmpty()) {
            finishSignIn(answer.response);
            return;
        }
        // The code rotates about every 20 s; the new one replaces it and is polled under its own client id.
        const QString rotated = answer.response.value(QLatin1String("new_challenge_url")).toString();
        if (!rotated.isEmpty()) {
            m_challengeUrl = rotated;
            m_clientId = answer.response.value(QLatin1String("new_client_id")).toString();
            emit challengeUrlChanged();
        }
        schedulePoll();
    });
}

void SteamAuth::finishSignIn(const QJsonObject &response)
{
    const QString refresh = response.value(QLatin1String("refresh_token")).toString();
    const TokenClaims claims = parseToken(refresh.toUtf8());
    if (!claims.valid) {
        m_challengeUrl.clear();
        emit challengeUrlChanged();
        setStatus(Status::SignedOut, QStringLiteral("Steam sent a sign-in Lattis can't read"));
        return;
    }
    m_pollTimer.stop();
    m_challengeUrl.clear();
    emit challengeUrlChanged();
    m_refreshToken = refresh;
    m_steamId = claims.subject;
    m_accountName = response.value(QLatin1String("account_name")).toString();
    m_appSession = false;
    m_jar->clear();
    m_accessToken.clear();
    m_accessExpires = {};
    storeItem(refresh);
    setStatus(Status::SignedIn);
}

void SteamAuth::storeItem(const QString &refreshToken)
{
    const auto store = m_store;
    const QString id = m_steamId;
    enqueue([this, store, id, refreshToken] {
        inBackground<bool>(
            this,
            [store, id, refreshToken] {
                return store->store(QStringLiteral("Lattis Steam sign-in"), itemAttributes(id),
                                    refreshToken.toUtf8());
            },
            [this, id](bool kept) {
                if (id != m_steamId || m_status != Status::SignedIn)
                    return;
                m_keptInKeyring = kept && m_store->persistent();
                const bool refused = !kept && m_store->persistent();
                if (refused != m_keyringRefused) {
                    m_keyringRefused = refused;
                    emit keyringRefusedChanged();
                }
            },
            [this] { jobFinished(); });
    });
}

void SteamAuth::deleteItem()
{
    if (m_steamId.isEmpty())
        return;
    const auto store = m_store;
    const QString id = m_steamId;
    enqueue([this, store, id] {
        inBackground<bool>(
            this, [store, id] { return store->remove(itemAttributes(id)); }, [](bool) {}, [this] { jobFinished(); });
    });
}

void SteamAuth::forgetTokens()
{
    m_refreshToken.clear();
    m_accessToken.clear();
    m_accessExpires = {};
    m_appSession = false;
    m_jar->clear();
    m_keptInKeyring = false;
    if (m_keyringRefused) {
        m_keyringRefused = false;
        emit keyringRefusedChanged();
    }
}

void SteamAuth::failWaiting(const QString &error)
{
    m_refreshing = false;
    const auto waiting = std::exchange(m_waiting, {});
    for (const auto &[context, callback] : waiting) {
        if (context)
            callback({}, error);
    }
}

void SteamAuth::cancel()
{
    ++m_generation;
    m_pollTimer.stop();
    if (m_pending)
        m_pending->abort();
    m_refreshing = false;
    if (m_status == Status::Waiting || m_status == Status::CodeExpired) {
        m_challengeUrl.clear();
        emit challengeUrlChanged();
        setStatus(Status::SignedOut);
    }
    failWaiting(QStringLiteral("Signed out"));
}

void SteamAuth::signOut()
{
    ++m_generation;
    m_pollTimer.stop();
    if (m_pending)
        m_pending->abort();
    m_refreshing = false;
    deleteItem();
    forgetTokens();
    m_accountName.clear();
    if (!m_challengeUrl.isEmpty()) {
        m_challengeUrl.clear();
        emit challengeUrlChanged();
    }
    setStatus(Status::SignedOut);
    failWaiting(QStringLiteral("Signed out"));
}

void SteamAuth::restore(const QString &steamId)
{
    if (m_status == Status::SignedIn || steamId.isEmpty())
        return;
    const auto store = m_store;
    inBackground<std::optional<QByteArray>>(
        this, [store, steamId] { return store->read(itemAttributes(steamId)); },
        [this, steamId](const std::optional<QByteArray> &secret) {
            if (m_status != Status::SignedOut || !secret) {
                emit restored();
                return;
            }
            const QString token = QString::fromUtf8(*secret);
            const TokenClaims claims = parseToken(*secret);
            m_steamId = steamId;
            if (!claims.valid || claims.subject != steamId || claims.expires <= QDateTime::currentDateTimeUtc()) {
                deleteItem();
                setStatus(Status::TokenRefused);
                emit restored();
                return;
            }
            m_refreshToken = token;
            m_appSession = claims.audience.contains(QLatin1String("client"))
                || claims.audience.contains(QLatin1String("mobile"));
            m_keptInKeyring = m_store->persistent();
            setStatus(Status::SignedIn);
            emit restored();
        });
}

void SteamAuth::accessToken(QObject *context, TokenCallback done)
{
    if (m_status != Status::SignedIn) {
        done({}, QStringLiteral("Not signed in to Steam"));
        return;
    }
    if (!m_accessToken.isEmpty() && m_accessExpires > QDateTime::currentDateTimeUtc().addSecs(kTokenMarginSeconds)) {
        done(m_accessToken, {});
        return;
    }
    m_waiting.append({context, std::move(done)});
    if (m_refreshing)
        return;
    m_refreshing = true;
    if (m_appSession)
        refreshAppToken();
    else
        refreshBrowserToken();
}

void SteamAuth::finishRefresh(const QString &error)
{
    m_refreshing = false;
    const QString token = error.isEmpty() ? m_accessToken : QString();
    const auto waiting = std::exchange(m_waiting, {});
    for (const auto &[context, callback] : waiting) {
        if (context)
            callback(token, error);
    }
}

void SteamAuth::refuseSignIn()
{
    const QString error = QStringLiteral("Your Steam sign-in expired");
    deleteItem();
    forgetTokens();
    setStatus(Status::TokenRefused, error);
    finishRefresh(error);
}

// A refresh token from an earlier version's app session: Steam only renews it over the Web API.
void SteamAuth::refreshAppToken()
{
    const int generation = m_generation;
    QJsonObject input;
    input.insert(QLatin1String("refresh_token"), m_refreshToken);
    input.insert(QLatin1String("steamid"), m_steamId);
    post(QStringLiteral("GenerateAccessTokenForApp"), input, [this, generation](const Answer &answer) {
        if (generation != m_generation)
            return;
        const QString fresh = answer.response.value(QLatin1String("access_token")).toString();
        if (!answer.networkError.isEmpty()) {
            finishRefresh(answer.networkError);
        } else if (answer.eresult == kOk && !fresh.isEmpty()) {
            const TokenClaims claims = parseToken(fresh.toUtf8());
            m_accessToken = fresh;
            m_accessExpires = claims.valid ? claims.expires : QDateTime::currentDateTimeUtc().addSecs(3600);
            finishRefresh({});
        } else if (kTransient.contains(answer.eresult)) {
            finishRefresh(QStringLiteral("Steam did not answer (%1)").arg(answer.eresult));
        } else {
            refuseSignIn();
        }
    });
}

bool SteamAuth::takeCookieToken()
{
    const QString jwt = cookieToken(m_jar->cookiesForUrl(storeRoot(m_storeBase)));
    const TokenClaims claims = parseToken(jwt.toUtf8());
    if (!claims.valid || claims.expires <= QDateTime::currentDateTimeUtc().addSecs(kTokenMarginSeconds))
        return false;
    m_accessToken = jwt;
    m_accessExpires = claims.expires;
    return true;
}

// Steam gives a browser session no Web API token of its own: the JWT inside the store's login cookie is the one the
// website's own calls use, and it works as access_token= (GenerateAccessTokenForApp refuses this session type).
void SteamAuth::refreshBrowserToken()
{
    if (cookieToken(m_jar->cookiesForUrl(storeRoot(m_storeBase))).isEmpty()) {
        finalizeLogin();
        return;
    }
    QUrl url = m_loginBase;
    url.setPath(url.path() + QStringLiteral("/jwt/refresh"));
    url.setQuery(QStringLiteral("redir=")
                 + QString::fromLatin1(QUrl::toPercentEncoding(storeRedirect(m_storeBase, QString()))));
    send(url, std::nullopt, [this](const Raw &) {
        if (takeCookieToken())
            finishRefresh({});
        else
            finalizeLogin();
    });
}

void SteamAuth::finalizeLogin()
{
    m_jar->clear();
    QUrl url = m_loginBase;
    url.setPath(url.path() + QStringLiteral("/jwt/finalizelogin"));
    const QByteArray body = formBody({{QStringLiteral("nonce"), m_refreshToken},
                                      {QStringLiteral("sessionid"),
                                       QUuid::createUuid().toString(QUuid::Id128).left(24)},
                                      {QStringLiteral("redir"), storeRedirect(m_storeBase, QStringLiteral("login/home/?goto="))}});
    const int generation = m_generation;
    send(url, body, [this, generation](const Raw &raw) {
        if (!raw.networkError.isEmpty()) {
            finishRefresh(raw.networkError);
            return;
        }
        const QJsonObject json = QJsonDocument::fromJson(raw.body).object();
        const QJsonArray transfers = json.value(QLatin1String("transfer_info")).toArray();
        if (!transfers.isEmpty()) {
            const QJsonValue id = json.value(QLatin1String("steamID"));
            transfer(transfers, 0, id.isString() ? id.toString() : m_steamId, generation);
            return;
        }
        const int code = json.value(QLatin1String("error")).toInt();
        if (json.isEmpty() || kTransient.contains(code))
            finishRefresh(QStringLiteral("Steam did not answer"));
        else
            refuseSignIn();
    });
}

void SteamAuth::transfer(const QJsonArray &transfers, qsizetype index, const QString &steamId, int generation)
{
    if (generation != m_generation)
        return;
    if (index >= transfers.size()) {
        finishRefresh(takeCookieToken() ? QString() : QStringLiteral("Steam sent no session"));
        return;
    }
    const QJsonObject item = transfers.at(index).toObject();
    const QUrl url(item.value(QLatin1String("url")).toString());
    const QJsonObject params = item.value(QLatin1String("params")).toObject();
    const auto next = [this, transfers, index, steamId, generation] { transfer(transfers, index + 1, steamId, generation); };
    // The nonce and auth are session secrets and the browser user agent belongs to Steam's hosts alone.
    if (!isSteamHost(url)) {
        next();
        return;
    }
    const QByteArray body = formBody({{QStringLiteral("nonce"), params.value(QLatin1String("nonce")).toString()},
                                      {QStringLiteral("auth"), params.value(QLatin1String("auth")).toString()},
                                      {QStringLiteral("steamID"), steamId}});
    send(url, body, [next](const Raw &) { next(); });
}
