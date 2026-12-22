#pragma once

#include "parsed.h"

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

// See docs/code/core.md.

namespace NotificationPlace {
inline const QString kAuto = QStringLiteral("auto");
inline const QString kToolbar = QStringLiteral("toolbar");
inline const QString kRail = QStringLiteral("rail");
inline const QString kLogo = QStringLiteral("logo");

struct Input
{
    QString choice = kAuto;
    bool toolbarOn = false;
    bool toolbarBellHidden = false;
    bool railHidden = false;
    bool railBellHidden = false;
};

struct Result
{
    // "toolbar", "rail" or "logo": where the bell is now.
    QString place;
    // Why it isn't where the user chose, or empty.
    QString note;

    bool operator==(const Result &) const = default;
};

Result resolve(const Input &input);
}

namespace NotificationText {
// "Notifications: 2 need you, 3 friends wrote, 5 updates, 1 import to tidy up", or "Notifications: All caught up".
QString tooltip(int needsYou, int friends, int updates, int imports);
}

// One finished event kept under Recent.
struct RecentEntry
{
    QString id;
    // What finished: "updated", "failed", "steam", "heroic", "backup"...
    QString kind;
    QString icon;
    // The updated item's own picture (an image URL), shown in place of `icon`; empty: none.
    QString image;
    QString title;
    // The part of `title` drawn bold when the rest is lighter (the name of what was updated); empty: all of it.
    QString strong;
    QString detail;
    qint64 at = 0; // ms since the epoch
    // The item and version whose release notes can be shown again, as "<item>|<version>"; empty: none.
    QString notesRef;
    // The release notes (Markdown) and release page notesRef names, kept here because the update they came with is
    // gone from the installer's lists once it is done; empty: none.
    QString notes;
    QString notesUrl;

    bool operator==(const RecentEntry &) const = default;
};

// The Recent section's store: newest first, at most kMax entries, none older than kMaxAgeMs once loaded.
class RecentStore
{
public:
    static constexpr int kMax = 20;
    static constexpr qint64 kMaxAgeMs = 24 * 60 * 60 * 1000;

    static QString path(const QString &stateDir);

    const QList<RecentEntry> &entries() const { return m_entries; }

    // Adds `entry` (its id is made, and its `at` is `nowMs` when 0) at the top; the oldest go once past kMax.
    // Gives the id.
    QString add(RecentEntry entry, qint64 nowMs);
    bool dismiss(const QString &id);
    bool clear();
    // Drops what is older than kMaxAgeMs; whether anything went.
    bool prune(qint64 nowMs);

    // A missing file is empty. Prunes and caps what it reads.
    Parsed<bool> load(const QString &path, qint64 nowMs);
    bool save(const QString &path, QString *error) const;

private:
    QList<RecentEntry> m_entries;
    qint64 m_lastId = 0;
};

namespace NotificationTime {
// "Just now", "2 min ago", "1 h ago", "Yesterday" (more than a day ago, which Recent never keeps long).
QString relative(qint64 atMs, qint64 nowMs);
}
