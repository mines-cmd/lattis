#pragma once

#include <QDate>
#include <QString>
#include <QStringList>
#include <QTime>

// See docs/code/core.md.
namespace DateFormat {
// Set once at start, from the same setting that picks the default QLocale: that locale doesn't
// change while running, so neither does this.
void setSystemLocale(bool system);

// The ids `[general] date_format` takes: auto, day_month, month_day, numeric, iso.
const QStringList &styles();
void setStyle(const QString &style);
QString style();

QString shortFormat();
QString compactFormat();
QString weekdayFormat();
QString inputFormat();
QString dayMonthFormat();

QString shortDate(const QDate &date);
QString compactDate(const QDate &date);
QString weekdayDate(const QDate &date);
QString shortTime(const QTime &time);

// How `date` reads in `style`, for the setting's choices.
QString preview(const QString &style, const QDate &date);
}
