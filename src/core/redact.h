#pragma once

#include <QRegularExpression>
#include <QString>

// For text a log is about to hold that came from somewhere else: a command line, a program's output.
namespace Redact {
inline QString text(QString text)
{
    static const QRegularExpression userInfo(QStringLiteral("(://)[^/\\s\"'<>]*@"));
    // From the last '/' before the '?', so a path alone ("with url: /a?b=c") is caught as well as a whole URL.
    static const QRegularExpression query(QStringLiteral("(/[^/\\s?\"'<>]*)\\?[^\\s\"'<>]*=[^\\s\"'<>)]*"));
    static const QString name = QStringLiteral("[\\w-]*(?:password|passwd|token|secret|api[_-]?key|cookie|caldera)[\\w-]*");
    static const QString value = QStringLiteral("(?:\"[^\"]*\"|'[^']*'|[^\\s\"'&,;]+)");
    static const QRegularExpression assigned(QStringLiteral("(%1=)%2").arg(name, value),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression option(QStringLiteral("((?:^|\\s)(?:--?|\\+)%1\\s+)(?![-+])%2").arg(name, value),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression field(QStringLiteral("([\"']%1[\"']\\s*:\\s*)(?:\"[^\"]*\"|'[^']*')").arg(name),
                                          QRegularExpression::CaseInsensitiveOption);

    text.replace(userInfo, QStringLiteral("\\1"));
    text.replace(query, QStringLiteral("\\1?…"));
    for (const QRegularExpression *secret : {&assigned, &option, &field})
        text.replace(*secret, QStringLiteral("\\1…"));
    return text;
}
}
