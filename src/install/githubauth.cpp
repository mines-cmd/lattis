#include "githubauth.h"
#include "atomicwrite.h"
#include "http.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

namespace {
const QString kClientId = QStringLiteral("Ov23liu68RaUl5i8Ipz7");
const QByteArray kGrantType = "urn:ietf:params:oauth:grant-type:device_code";
constexpr int kMinPollMs = 10;
constexpr int kSlowDownMs = 5000;
constexpr int kMaxPollFailures = 5;
constexpr int kTimeoutMs = 30000;

Http::Policy policy()
{
    Http::Policy policy;
    policy.redirect = Http::Redirect::SameOrigin;
    policy.timeoutMs = kTimeoutMs;
    policy.schemes = {QStringLiteral("https")};
    policy.localHttp = true;
    policy.appUserAgent = true;
    return policy;
}

QByteArray clientForm()
{
    return "client_id=" + QUrl::toPercentEncoding(kClientId);
}

QUrl at(QUrl base, const QString &path)
{
    base.setPath(base.path() + path);
    return base;
}

// A screenshot run's stand-in for the keyring: it never reaches the real one.
class FixtureStore : public MemorySecretStore
{
public:
    explicit FixtureStore(bool keyring) : m_keyring(keyring) {}
    bool persistent() const override { return m_keyring; }

private:
    const bool m_keyring;
};
}

GitHubAuth::GitHubAuth(std::shared_ptr<SecretStore> store, QString stateDir, QUrl webBase, QUrl apiBase, QObject *parent)
    : QObject(parent)
    , m_store(std::move(store))
    , m_stateDir(std::move(stateDir))
    , m_webBase(std::move(webBase))
    , m_apiBase(std::move(apiBase))
{
    m_pollTimer.setSingleShot(true);
    connect(&m_pollTimer, &QTimer::timeout, this, &GitHubAuth::poll);
    // The file says someone is signed in, so that asking needs no keyring read (which can prompt to unlock).
    QFile file(loginFile());
    if (m_store->persistent() && file.open(QIODevice::ReadOnly)) {
        m_login = QString::fromUtf8(file.readAll()).trimmed();
        m_status = Status::SignedIn;
        m_keptInKeyring = true;
    }
}

GitHubAuth *GitHubAuth::instance()
{
    static GitHubAuth *auth = [] {
        const QUrl fixture(qEnvironmentVariable("LATTIS_GITHUB_URL"));
        if (fixture.isEmpty())
            return new GitHubAuth(SecretStore::create(), s_stateDir, QUrl(QStringLiteral("https://github.com")),
                                  QUrl(QStringLiteral("https://api.github.com")), QCoreApplication::instance());
        const bool keyring = qEnvironmentVariable("LATTIS_GITHUB_KEYRING") != QLatin1String("0");
        return new GitHubAuth(std::make_shared<FixtureStore>(keyring), s_stateDir, fixture, fixture,
                              QCoreApplication::instance());
    }();
    return auth;
}

GitHubAuth::~GitHubAuth()
{
    stop();
}

SecretStore::Attributes GitHubAuth::itemAttributes()
{
    return {{QStringLiteral("application"), QStringLiteral("lattis")},
            {QStringLiteral("service"), QStringLiteral("github")}};
}

void GitHubAuth::send(const QNetworkRequest &request, const QByteArray &form, AnswerCallback done)
{
    QNetworkReply *reply = form.isEmpty() ? Http::get(request, policy(), this)
                                          : Http::post(request, form, policy(), this);
    if (!reply) {
        QMetaObject::invokeMethod(
            this,
            [this, generation = m_generation, done = std::move(done)] {
                if (generation == m_generation)
                    done({0, {}, QStringLiteral("GitHub address refused")});
            },
            Qt::QueuedConnection);
        return;
    }
    m_pending = reply;
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, generation = m_generation, done = std::move(done)] {
                reply->deleteLater();
                if (generation != m_generation)
                    return;
                Answer answer;
                answer.status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                answer.json = QJsonDocument::fromJson(reply->readAll()).object();
                if (answer.status == 0 || answer.status >= 500)
                    answer.networkError = Http::errorText(reply);
                done(answer);
            });
}

void GitHubAuth::post(const QString &path, const QByteArray &form, AnswerCallback done)
{
    QNetworkRequest request(at(m_webBase, path));
    request.setRawHeader("Accept", "application/json");
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    send(request, form, std::move(done));
}

void GitHubAuth::startSignIn()
{
    if (m_status == Status::SignedIn)
        return;
    cancel();
    post(QStringLiteral("/login/device/code"), clientForm(), [this](const Answer &answer) {
        const QString deviceCode = answer.json.value(QLatin1String("device_code")).toString();
        const QString userCode = answer.json.value(QLatin1String("user_code")).toString();
        if (!answer.networkError.isEmpty() || deviceCode.isEmpty() || userCode.isEmpty()) {
            setStatus(Status::SignedOut, answer.networkError.isEmpty()
                          ? QStringLiteral("GitHub refused the sign-in") : answer.networkError);
            return;
        }
        m_deviceCode = deviceCode;
        m_userCode = userCode;
        m_verificationUrl = answer.json.value(QLatin1String("verification_uri")).toString();
        m_pollIntervalMs = std::max(kMinPollMs, int(answer.json.value(QLatin1String("interval")).toDouble(5) * 1000));
        m_pollFailures = 0;
        emit userCodeChanged();
        setStatus(Status::Waiting);
        m_pollTimer.start(m_pollIntervalMs);
    });
}

void GitHubAuth::poll()
{
    const QByteArray form = clientForm() + "&device_code=" + QUrl::toPercentEncoding(m_deviceCode)
        + "&grant_type=" + QUrl::toPercentEncoding(QString::fromLatin1(kGrantType));
    post(QStringLiteral("/login/oauth/access_token"), form, [this](const Answer &answer) {
        const QString token = answer.json.value(QLatin1String("access_token")).toString();
        const QString error = answer.json.value(QLatin1String("error")).toString();
        if (!token.isEmpty()) {
            m_token = token;
            clearCode();
            storeToken();
            fetchLogin([this](int status) {
                if (status != 401) {
                    finishSignIn();
                    return;
                }
                forgetToken();
                setStatus(Status::SignedOut, QStringLiteral("GitHub refused the sign-in"));
            });
            return;
        }
        if (error == QLatin1String("slow_down")) {
            m_pollIntervalMs += kSlowDownMs;
        } else if (error == QLatin1String("expired_token")) {
            clearCode();
            setStatus(Status::CodeExpired);
            return;
        } else if (error == QLatin1String("access_denied")) {
            clearCode();
            setStatus(Status::SignedOut);
            return;
        } else if (error != QLatin1String("authorization_pending")) {
            const bool unanswered = !answer.networkError.isEmpty() || error.isEmpty();
            if (!unanswered || ++m_pollFailures >= kMaxPollFailures) {
                clearCode();
                setStatus(Status::SignedOut, !unanswered ? QStringLiteral("GitHub refused the sign-in (%1)").arg(error)
                              : answer.networkError.isEmpty() ? QStringLiteral("GitHub did not answer")
                                                              : answer.networkError);
                return;
            }
            m_pollTimer.start(m_pollIntervalMs);
            return;
        }
        m_pollFailures = 0;
        m_pollTimer.start(m_pollIntervalMs);
    });
}

void GitHubAuth::fetchLogin(std::function<void(int status)> done)
{
    QNetworkRequest request(at(m_apiBase, QStringLiteral("/user")));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    send(request, {}, [this, done = std::move(done)](const Answer &answer) {
        if (answer.status == 200)
            setLogin(answer.json.value(QLatin1String("login")).toString());
        done(answer.status);
    });
}

void GitHubAuth::finishSignIn()
{
    if (m_store->persistent() && !m_keyringRefused)
        writeLogin();
    setStatus(Status::SignedIn);
}

void GitHubAuth::stop()
{
    ++m_generation;
    m_pollTimer.stop();
    if (m_pending)
        m_pending->abort();
}

void GitHubAuth::cancel()
{
    if (m_status == Status::SignedIn)
        return;
    stop();
    // A token that arrived while its login name was still on the way.
    if (!m_token.isEmpty())
        forgetToken();
    clearCode();
    setStatus(Status::SignedOut);
}

void GitHubAuth::signOut()
{
    stop();
    forgetToken();
    clearCode();
    setStatus(Status::SignedOut);
    flushWaiting();
}

void GitHubAuth::tokenRefused(const QString &token)
{
    if (m_status == Status::SignedIn && token == m_token)
        signOut();
}

void GitHubAuth::forgetToken()
{
    m_token.clear();
    m_reading = false;
    m_keptInKeyring = false;
    deleteToken();
    removeLogin();
    setLogin({});
    if (m_keyringRefused) {
        m_keyringRefused = false;
        emit keyringRefusedChanged();
    }
}

void GitHubAuth::clearCode()
{
    m_deviceCode.clear();
    m_verificationUrl.clear();
    if (!m_userCode.isEmpty()) {
        m_userCode.clear();
        emit userCodeChanged();
    }
}

void GitHubAuth::storeToken()
{
    const auto store = m_store;
    const QString token = m_token;
    m_keyring.add<bool>(
        this,
        [store, token] {
            return store->store(QStringLiteral("Lattis GitHub sign-in"), itemAttributes(), token.toUtf8());
        },
        [this, token](bool kept) {
            if (token != m_token)
                return;
            m_keptInKeyring = kept && m_store->persistent();
            if (kept || !m_store->persistent())
                return;
            removeLogin();
            m_keyringRefused = true;
            emit keyringRefusedChanged();
        });
}

void GitHubAuth::deleteToken()
{
    const auto store = m_store;
    m_keyring.add<bool>(this, [store] { return store->remove(itemAttributes()); }, [](bool) {});
}

void GitHubAuth::token(QObject *context, TokenCallback done)
{
    if (m_status != Status::SignedIn || !m_token.isEmpty()) {
        done(m_status == Status::SignedIn ? m_token : QString());
        return;
    }
    m_waiting.append({context, std::move(done)});
    if (m_reading)
        return;
    m_reading = true;
    const auto store = m_store;
    m_keyring.add<std::optional<QByteArray>>(
        this, [store] { return store->read(itemAttributes()); },
        [this, generation = m_generation](const std::optional<QByteArray> &secret) {
            if (generation != m_generation)
                return;
            m_reading = false;
            if (secret && !secret->isEmpty()) {
                m_token = QString::fromUtf8(*secret);
                if (m_login.isEmpty()) {
                    fetchLogin([this](int status) {
                        if (status == 200)
                            writeLogin();
                    });
                }
            } else {
                m_keptInKeyring = false;
                removeLogin();
                setLogin({});
                setStatus(Status::SignedOut);
            }
            flushWaiting();
        });
}

void GitHubAuth::flushWaiting()
{
    const auto waiting = std::exchange(m_waiting, {});
    for (const auto &[context, callback] : waiting) {
        if (context)
            callback(m_token);
    }
}

void GitHubAuth::setStatus(Status status, const QString &error)
{
    const bool errored = m_error != error;
    m_error = error;
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
    if (errored)
        emit errorChanged();
}

void GitHubAuth::setLogin(const QString &login)
{
    if (m_login == login)
        return;
    m_login = login;
    emit loginChanged();
}

QString GitHubAuth::loginFile() const
{
    return m_stateDir + QStringLiteral("/github-login");
}

void GitHubAuth::writeLogin()
{
    QDir().mkpath(m_stateDir);
    const QString error = writeAtomically(loginFile(), m_login.toUtf8());
    if (!error.isEmpty())
        qWarning("Couldn't keep the GitHub login name: %s", qUtf8Printable(error));
}

void GitHubAuth::removeLogin()
{
    QFile::remove(loginFile());
}
