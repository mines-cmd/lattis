#include "dateformat.h"

#include <QLocale>

namespace {
bool g_systemLocale = true;
QString g_style = QStringLiteral("auto");

struct Patterns
{
    QString full;
    QString compact;
    QString weekday;
    QString input;
    QString dayMonth;
};

// Which of day, month and year the language writes first: 'd', 'M' or 'y'.
QChar localeOrder()
{
    if (!g_systemLocale)
        return u'd';
    const QString format = QLocale().dateFormat(QLocale::ShortFormat);
    for (const QChar c : format) {
        if (c == u'd' || c == u'M' || c == u'y')
            return c;
    }
    return u'd';
}

QString resolved(const QString &style)
{
    if (style != QLatin1String("auto"))
        return style;
    switch (localeOrder().unicode()) {
    case 'M': return QStringLiteral("month_day");
    case 'y': return QStringLiteral("iso");
    default: return QStringLiteral("day_month");
    }
}

Patterns patterns(const QString &style)
{
    const QString s = resolved(style);
    if (s == QLatin1String("month_day"))
        return {QStringLiteral("MMM d, yyyy"), QStringLiteral("MMM d, yy"), QStringLiteral("ddd, MMM d"),
                QStringLiteral("MM/dd/yyyy"), QStringLiteral("MMM d")};
    if (s == QLatin1String("iso"))
        return {QStringLiteral("yyyy-MM-dd"), QStringLiteral("yyyy-MM-dd"), QStringLiteral("ddd MM-dd"),
                QStringLiteral("yyyy-MM-dd"), QStringLiteral("MM-dd")};
    if (s == QLatin1String("numeric")) {
        switch (localeOrder().unicode()) {
        case 'M':
            return {QStringLiteral("MM/dd/yyyy"), QStringLiteral("MM/dd/yy"), QStringLiteral("ddd MM/dd"),
                    QStringLiteral("MM/dd/yyyy"), QStringLiteral("MM/dd")};
        case 'y':
            return {QStringLiteral("yyyy/MM/dd"), QStringLiteral("yy/MM/dd"), QStringLiteral("ddd MM/dd"),
                    QStringLiteral("yyyy/MM/dd"), QStringLiteral("MM/dd")};
        default:
            return {QStringLiteral("dd/MM/yyyy"), QStringLiteral("dd/MM/yy"), QStringLiteral("ddd dd/MM"),
                    QStringLiteral("dd/MM/yyyy"), QStringLiteral("dd/MM")};
        }
    }
    return {QStringLiteral("d MMM yyyy"), QStringLiteral("d MMM yy"), QStringLiteral("ddd d MMM"),
            QStringLiteral("dd/MM/yyyy"), QStringLiteral("d MMM")};
}
}

void DateFormat::setSystemLocale(bool system)
{
    g_systemLocale = system;
}

const QStringList &DateFormat::styles()
{
    static const QStringList ids = {QStringLiteral("auto"), QStringLiteral("day_month"), QStringLiteral("month_day"),
                                    QStringLiteral("numeric"), QStringLiteral("iso")};
    return ids;
}

void DateFormat::setStyle(const QString &style)
{
    g_style = styles().contains(style) ? style : QStringLiteral("auto");
}

QString DateFormat::style()
{
    return g_style;
}

QString DateFormat::shortFormat()
{
    return patterns(g_style).full;
}

QString DateFormat::compactFormat()
{
    return patterns(g_style).compact;
}

QString DateFormat::weekdayFormat()
{
    return patterns(g_style).weekday;
}

QString DateFormat::inputFormat()
{
    return patterns(g_style).input;
}

QString DateFormat::shortDate(const QDate &date)
{
    return QLocale().toString(date, shortFormat());
}

QString DateFormat::compactDate(const QDate &date)
{
    return QLocale().toString(date, compactFormat());
}

QString DateFormat::weekdayDate(const QDate &date)
{
    return QLocale().toString(date, weekdayFormat());
}

QString DateFormat::shortTime(const QTime &time)
{
    return g_systemLocale ? QLocale().toString(time, QLocale::ShortFormat) : time.toString(QStringLiteral("HH:mm"));
}

QString DateFormat::preview(const QString &style, const QDate &date)
{
    return QLocale().toString(date, patterns(style).compact);
}

QString DateFormat::dayMonthFormat()
{
    return patterns(g_style).dayMonth;
}
