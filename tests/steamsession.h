#pragma once

#include "fakehttpserver.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

// A token as Steam's sign-in makes them: only `sub`, `exp` and `aud` matter to the launcher.
inline QByteArray steamJwt(const QString &subject, qint64 expiresIn, const QStringList &audience = {})
{
    const auto part = [](const QJsonObject &o) {
        return QJsonDocument(o).toJson(QJsonDocument::Compact).toBase64(QByteArray::Base64UrlEncoding
                                                                         | QByteArray::OmitTrailingEquals);
    };
    QJsonObject claims{{"sub", subject}, {"exp", QDateTime::currentSecsSinceEpoch() + expiresIn}};
    if (!audience.isEmpty())
        claims.insert(QStringLiteral("aud"), QJsonArray::fromStringList(audience));
    return part({{"alg", "none"}}) + "." + part(claims) + ".sig";
}

// What the store sends back from a transfer post: the login cookie, "<steamid>||<jwt>" as the website writes it.
inline FakeHttpServer::Response storeCookie(const QString &subject, qint64 expiresIn)
{
    return {200, QByteArray(R"({"result":1})"), 0,
            "Set-Cookie: steamLoginSecure=" + subject.toUtf8() + "%7C%7C" + steamJwt(subject, expiresIn, {"web:store"})
                + "; Path=/\r\n"};
}

inline FakeHttpServer::Response finalizeAnswer(const FakeHttpServer &server, const QString &subject,
                                               const QString &transferPath = QStringLiteral("/transfer/store"))
{
    const QJsonObject transfer{{"url", server.url(transferPath).toString()},
                               {"params", QJsonObject{{"nonce", "transfer-nonce"}, {"auth", "transfer-auth"}}}};
    return {200, QJsonDocument(QJsonObject{{"steamID", subject}, {"transfer_info", QJsonArray{transfer}}})
                     .toJson(QJsonDocument::Compact)};
}

// finalizelogin and one transfer to the store, whose cookie lasts `expiresIn` seconds.
inline void answerBrowserSession(FakeHttpServer &server, const QString &subject, qint64 expiresIn = 86400)
{
    server.on("/jwt/finalizelogin", finalizeAnswer(server, subject));
    server.on("/transfer/store", storeCookie(subject, expiresIn));
}
