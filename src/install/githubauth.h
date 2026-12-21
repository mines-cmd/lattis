#pragma once

#include "backgroundjobs.h"
#include "secretstore.h"

#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration>

#include <functional>
#include <memory>

class QNetworkReply;
class QNetworkRequest;
class QJSEngine;
class QQmlEngine;

// See docs/code/install.md.
class GitHubAuth : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(QString userCode READ userCode NOTIFY userCodeChanged)
    Q_PROPERTY(QString verificationUrl READ verificationUrl NOTIFY userCodeChanged)
    Q_PROPERTY(QString login READ login NOTIFY loginChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(bool keyringAvailable READ keyringAvailable CONSTANT)
    Q_PROPERTY(bool keyringRefused READ keyringRefused NOTIFY keyringRefusedChanged)

public:
    enum class Status { SignedOut, Waiting, CodeExpired, SignedIn };
    Q_ENUM(Status)

    using TokenCallback = std::function<void(const QString &token)>;

    GitHubAuth(std::shared_ptr<SecretStore> store, QString stateDir,
               QUrl webBase = QUrl(QStringLiteral("https://github.com")),
               QUrl apiBase = QUrl(QStringLiteral("https://api.github.com")), QObject *parent = nullptr);
    ~GitHubAuth() override;

    Status status() const { return m_status; }
    QString userCode() const { return m_userCode; }
    QString verificationUrl() const { return m_verificationUrl; }
    // Empty when signed out, and when GitHub didn't say who signed in.
    QString login() const { return m_login; }
    QString error() const { return m_error; }
    // Whether the token is in the keyring, not only in memory.
    bool keptInKeyring() const { return m_keptInKeyring; }
    // A keyring answers but refused the write: the sign-in lasts until Lattis quits.
    bool keyringRefused() const { return m_keyringRefused; }
    // A Secret Service answers; without one the sign-in lasts until Lattis quits.
    bool keyringAvailable() const { return m_store->persistent(); }
    int pollIntervalMs() const { return m_pollIntervalMs; }

    static SecretStore::Attributes itemAttributes();

    static void setup(const QString &stateDir) { s_stateDir = stateDir; }
    // The app's one sign-in, made on first use.
    static GitHubAuth *instance();
    static GitHubAuth *create(QQmlEngine *, QJSEngine *) { return instance(); }

    Q_INVOKABLE void startSignIn();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void signOut();
    // GitHub refused this token: signs out, unless another one has replaced it.
    void tokenRefused(const QString &token);
    // Calls back with the token, or an empty string when signed out; the first call reads the keyring off the
    // main thread.
    void token(QObject *context, TokenCallback done);

signals:
    void statusChanged();
    void userCodeChanged();
    void loginChanged();
    void errorChanged();
    void keyringRefusedChanged();

private:
    struct Answer
    {
        int status = 0;
        QJsonObject json;
        QString networkError;
    };
    using AnswerCallback = std::function<void(const Answer &)>;

    // A POST of `form`, or a GET without one.
    void send(const QNetworkRequest &request, const QByteArray &form, AnswerCallback done);
    void post(const QString &path, const QByteArray &form, AnswerCallback done);
    void poll();
    void fetchLogin(std::function<void(int status)> done);
    void finishSignIn();
    void stop();
    void forgetToken();
    void clearCode();
    void storeToken();
    void deleteToken();
    void flushWaiting();
    void setStatus(Status status, const QString &error = {});
    void setLogin(const QString &login);
    QString loginFile() const;
    void writeLogin();
    void removeLogin();

    static inline QString s_stateDir;
    std::shared_ptr<SecretStore> m_store;
    QString m_stateDir;
    QUrl m_webBase;
    QUrl m_apiBase;
    QTimer m_pollTimer;
    QPointer<QNetworkReply> m_pending;
    BackgroundQueue m_keyring;
    int m_generation = 0;
    Status m_status = Status::SignedOut;
    QString m_userCode;
    QString m_verificationUrl;
    QString m_deviceCode;
    QString m_login;
    QString m_error;
    QString m_token;
    int m_pollIntervalMs = 5000;
    int m_pollFailures = 0;
    bool m_reading = false;
    bool m_keptInKeyring = false;
    bool m_keyringRefused = false;
    QList<std::pair<QPointer<QObject>, TokenCallback>> m_waiting;
};
