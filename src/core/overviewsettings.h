#pragma once

#include "parsed.h"

#include <QByteArray>
#include <QString>
#include <QStringList>

constexpr int kDefaultNewDays = 14;
constexpr int kMaxNewDays = 365;

// See docs/code/core.md.
struct OverviewSettings
{
    QStringList left;
    QStringList right;
    QStringList hidden;
    QStringList above = {QStringLiteral("tiles"), QStringLiteral("continue_playing")};
    QStringList below;
    QString shelf = QStringLiteral("continue_playing");   // what the Continue playing card lists
    QStringList expanded;                                  // the shelves shown three rows tall
    int newDays = kDefaultNewDays;                         // `[library] new_days`; 0 = no New badge

    bool operator==(const OverviewSettings &) const = default;
};

// The page's layout once every card has a place.
struct OverviewLayout
{
    bool automatic = true;   // no left/right: the page deals the cards into the columns itself
    QStringList left;
    QStringList right;
    QStringList above;
    QStringList below;
    QStringList hidden;
    QString shelf;
    QStringList expanded;
    int newDays = kDefaultNewDays;

    bool operator==(const OverviewLayout &) const = default;
};

const QStringList &overviewColumnCards();
const QStringList &overviewRowCards();
// The Continue playing card's modes: `shelf` and each entry of `expanded` is one of these.
const QStringList &overviewShelves();

Parsed<OverviewSettings> parseOverviewSettings(const QByteArray &bytes, const QString &displayPath);
OverviewLayout resolveOverview(const OverviewSettings &settings);
