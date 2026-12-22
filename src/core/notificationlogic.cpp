#include "notificationlogic.h"
#include "tomlrecords.h"

#include <QCoreApplication>

#include <algorithm>

namespace NotificationPlace {
namespace {
QString name(const QString &place)
{
    if (place == kToolbar)
        return QCoreApplication::translate("Notifications", "The toolbar");
    if (place == kRail)
        return QCoreApplication::translate("Notifications", "The rail");
    return QCoreApplication::translate("Notifications", "The logo menu");
}

QString nameInSentence(const QString &place)
{
    if (place == kToolbar)
        return QCoreApplication::translate("Notifications", "the toolbar");
    if (place == kRail)
        return QCoreApplication::translate("Notifications", "the rail");
    return QCoreApplication::translate("Notifications", "the logo menu");
}
}

Result resolve(const Input &input)
{
    const QStringList all = {kToolbar, kRail, kLogo};
    const QString chosen = all.contains(input.choice) ? input.choice : kAuto;
    const auto on = [&](const QString &place) {
        if (place == kToolbar)
            return input.toolbarOn && !input.toolbarBellHidden;
        if (place == kRail)
            return !input.railHidden && !input.railBellHidden;
        return true;
    };
    QStringList order = all;
    if (chosen != kAuto) {
        order.removeOne(chosen);
        order.prepend(chosen);
    }
    Result out;
    for (const QString &place : std::as_const(order)) {
        if (on(place)) {
            out.place = place;
            break;
        }
    }
    if (chosen != kAuto && out.place != chosen)
        out.note = QCoreApplication::translate("Notifications", "%1 is off, so the bell is in %2 for now.")
                       .arg(name(chosen), nameInSentence(out.place));
    return out;
}
}

namespace NotificationText {
QString tooltip(int needsYou, int friends, int updates, int imports)
{
    QStringList parts;
    if (needsYou > 0)
        parts.append(needsYou == 1 ? QCoreApplication::translate("Notifications", "1 needs you")
                                   : QCoreApplication::translate("Notifications", "%1 need you").arg(needsYou));
    if (friends > 0)
        parts.append(friends == 1 ? QCoreApplication::translate("Notifications", "1 friend wrote")
                                  : QCoreApplication::translate("Notifications", "%1 friends wrote").arg(friends));
    if (updates > 0)
        parts.append(updates == 1 ? QCoreApplication::translate("Notifications", "1 update")
                                  : QCoreApplication::translate("Notifications", "%1 updates").arg(updates));
    if (imports > 0)
        parts.append(imports == 1 ? QCoreApplication::translate("Notifications", "1 import to tidy up")
                                  : QCoreApplication::translate("Notifications", "%1 imports to tidy up").arg(imports));
    return QCoreApplication::translate("Notifications", "Notifications: %1")
        .arg(parts.isEmpty() ? QCoreApplication::translate("Notifications", "All caught up")
                             : parts.join(QLatin1String(", ")));
}
}

namespace {
const TomlRecords<RecentEntry> &file()
{
    static const TomlRecords<RecentEntry> file{
        QStringLiteral("recent-notifications.toml"),
        "# What the notification center lists under Recent; written by the app.",
        {{"kind", &RecentEntry::kind},
         {"icon", &RecentEntry::icon},
         {"image", &RecentEntry::image},
         {"title", &RecentEntry::title},
         {"strong", &RecentEntry::strong},
         {"detail", &RecentEntry::detail},
         {"at", &RecentEntry::at},
         {"notes", &RecentEntry::notesRef},
         {"notes_text", &RecentEntry::notes},
         {"notes_url", &RecentEntry::notesUrl}},
        [](const RecentEntry &r) { return !r.title.isEmpty() && r.at > 0; }};
    return file;
}
}

QString RecentStore::path(const QString &stateDir)
{
    return stateDir + QStringLiteral("/recent-notifications.toml");
}

QString RecentStore::add(RecentEntry entry, qint64 nowMs)
{
    if (entry.at <= 0)
        entry.at = nowMs;
    // Ids only grow, so they order the entries even when two come in the same millisecond.
    m_lastId = std::max(m_lastId + 1, nowMs);
    entry.id = QString::number(m_lastId);
    m_entries.prepend(entry);
    while (m_entries.size() > kMax)
        m_entries.removeLast();
    return entry.id;
}

bool RecentStore::dismiss(const QString &id)
{
    for (qsizetype i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].id == id) {
            m_entries.removeAt(i);
            return true;
        }
    }
    return false;
}

bool RecentStore::clear()
{
    const bool had = !m_entries.isEmpty();
    m_entries.clear();
    return had;
}

bool RecentStore::prune(qint64 nowMs)
{
    const qsizetype before = m_entries.size();
    m_entries.removeIf([&](const RecentEntry &e) { return nowMs - e.at > kMaxAgeMs; });
    return m_entries.size() != before;
}

Parsed<bool> RecentStore::load(const QString &path, qint64 nowMs)
{
    const Parsed<QMap<QString, RecentEntry>> read = file().read(path);
    Parsed<bool> out{read.ok, read.ok, read.warnings};
    m_entries.clear();
    for (auto it = read.value.cbegin(); it != read.value.cend(); ++it) {
        RecentEntry entry = it.value();
        entry.id = it.key();
        m_entries.append(entry);
        m_lastId = std::max(m_lastId, entry.id.toLongLong());
    }
    std::sort(m_entries.begin(), m_entries.end(),
              [](const RecentEntry &a, const RecentEntry &b) { return a.id.toLongLong() > b.id.toLongLong(); });
    prune(nowMs);
    while (m_entries.size() > kMax)
        m_entries.removeLast();
    return out;
}

bool RecentStore::save(const QString &path, QString *error) const
{
    QMap<QString, RecentEntry> records;
    for (const RecentEntry &entry : m_entries)
        records.insert(entry.id, entry);
    return file().write(path, records, error);
}

namespace NotificationTime {
QString relative(qint64 atMs, qint64 nowMs)
{
    const qint64 minutes = std::max<qint64>(0, nowMs - atMs) / 60000;
    if (minutes < 1)
        return QCoreApplication::translate("Notifications", "Just now");
    if (minutes < 60)
        return QCoreApplication::translate("Notifications", "%1 min ago").arg(minutes);
    if (minutes < 24 * 60)
        return QCoreApplication::translate("Notifications", "%1 h ago").arg(minutes / 60);
    return QCoreApplication::translate("Notifications", "Yesterday");
}
}
