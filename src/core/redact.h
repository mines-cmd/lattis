#pragma once

#include <QList>
#include <QRegularExpression>
#include <QString>

#include <algorithm>

// For text a log holds that came from somewhere else: a command line, a program's output.
namespace Redact {
namespace detail {
struct Secret {
    // Group 1 and the `kept` characters after it stay; the rest of a match is the secret.
    QRegularExpression pattern;
    qsizetype kept;
    QString replacement;
};

inline const QList<Secret> &secrets()
{
    static const QList<Secret> list = [] {
        const QString name = QStringLiteral("[\\w-]*(?:password|passwd|token|secret|api[_-]?key|cookie|caldera)[\\w-]*");
        const QString value = QStringLiteral("(?:\"[^\"]*\"|'[^']*'|[^\\s\"'&,;]+)");
        const auto insensitive = QRegularExpression::CaseInsensitiveOption;
        const QString dots = QStringLiteral("\\1…");
        return QList<Secret>{
            {QRegularExpression(QStringLiteral("(://)[^/\\s\"'<>]*@")), 0, QStringLiteral("\\1")},
            // From the last '/' before the '?', so a path alone ("with url: /a?b=c") is caught as well as a whole URL.
            {QRegularExpression(QStringLiteral("(/[^/\\s?\"'<>]*)\\?[^\\s\"'<>]*=[^\\s\"'<>)]*")), 1,
             QStringLiteral("\\1?…")},
            // The look-behind keeps a long unbroken word (base64) from being tried from each of its characters.
            {QRegularExpression(QStringLiteral("(?<![\\w-])(%1=)%2").arg(name, value), insensitive), 0, dots},
            {QRegularExpression(QStringLiteral("((?:^|\\s)(?:--?|\\+)%1\\s+)(?![-+])%2").arg(name, value), insensitive),
             0, dots},
            {QRegularExpression(QStringLiteral("([\"']%1[\"']\\s*:\\s*)(?:\"[^\"]*\"|'[^']*')").arg(name), insensitive),
             0, dots},
        };
    }();
    return list;
}
}

inline QString text(QString text)
{
    for (const detail::Secret &secret : detail::secrets())
        text.replace(secret.pattern, secret.replacement);
    return text;
}

// The same secrets overwritten with '*', so that nothing in the text moves.
inline void mask(QString &text)
{
    for (const detail::Secret &secret : detail::secrets()) {
        QList<std::pair<qsizetype, qsizetype>> found;
        for (auto it = secret.pattern.globalMatch(text); it.hasNext();) {
            const QRegularExpressionMatch match = it.next();
            found.append({match.capturedEnd(1) + secret.kept, match.capturedEnd()});
        }
        for (const auto &[from, to] : std::as_const(found))
            std::fill(text.begin() + from, text.begin() + to, QLatin1Char('*'));
    }
}
}
