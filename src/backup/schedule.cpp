#include "schedule.h"
#include "atomicwrite.h"
#include "backuparchive.h"
#include "problems.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTimeZone>

#include <toml++/toml.hpp>

#include <algorithm>
#include <sstream>

namespace Schedule {
namespace {
QString text(const char *source)
{
    return QCoreApplication::translate("Schedule", source);
}

QDateTime fromToml(const toml::date_time &dt)
{
    const QDate date(dt.date.year, dt.date.month, dt.date.day);
    const QTime time(dt.time.hour, dt.time.minute, dt.time.second);
    return dt.offset ? QDateTime(date, time, QTimeZone::fromSecondsAheadOfUtc(dt.offset->minutes * 60))
                     : QDateTime(date, time);
}

toml::date_time toToml(const QDateTime &time)
{
    const QDate d = time.date();
    const QTime t = time.time();
    return toml::date_time(toml::date(d.year(), unsigned(d.month()), unsigned(d.day())),
                           toml::time(unsigned(t.hour()), unsigned(t.minute()), unsigned(t.second())),
                           toml::time_offset(0, int16_t(time.offsetFromUtc() / 60)));
}

// The real path of `path`, whether or not it exists yet: the nearest existing parent made canonical, then the rest.
QString resolved(const QString &path)
{
    QString existing = QDir::cleanPath(path);
    QString rest;
    // QDir::cdUp() fails on a folder that isn't there, so the parent is taken from the text.
    while (!QFileInfo::exists(existing) && existing != QLatin1String("/") && !existing.isEmpty()) {
        const qsizetype slash = existing.lastIndexOf(u'/');
        rest = existing.mid(slash + 1) + (rest.isEmpty() ? QString() : u'/' + rest);
        existing = slash <= 0 ? QStringLiteral("/") : existing.left(slash);
    }
    const QString base = QFileInfo(existing).canonicalFilePath();
    return rest.isEmpty() ? base : QDir(base).filePath(rest);
}

bool inside(const QString &path, const QString &folder)
{
    if (folder.isEmpty())
        return false;
    return path == folder || path.startsWith(folder.endsWith(u'/') ? folder : folder + u'/');
}

bool present(const QString &path)
{
    const QFileInfo info(path);
    return info.isSymLink() || info.exists();
}
}

const QList<int> &presets()
{
    static const QList<int> list = {1, 3, 7, 14, 30};
    return list;
}

bool isPreset(int days)
{
    return presets().contains(days);
}

QString defaultFolder(const QString &home)
{
    return QDir(home).filePath(QStringLiteral(".local/share/lattis-backups"));
}

bool due(const QDateTime &last, int everyDays, const QDateTime &now)
{
    if (everyDays <= 0)
        return false;
    if (!last.isValid() || last > now)
        return true;
    return now >= last.addDays(everyDays);
}

QString folderProblem(const QString &folder, const QString &dataDir, const QString &autoFolder)
{
    if (!QDir::isAbsolutePath(folder))
        return text("Enter the full path of a folder.");
    const QFileInfo info(folder);
    if (info.exists() && !info.isDir())
        return text("This is a file, not a folder.");
    const QString path = resolved(folder);
    if (inside(path, resolved(dataDir)))
        return text("This folder is inside the data folder, so each library backup would hold the earlier ones.");
    if (!autoFolder.isEmpty() && inside(path, resolved(autoFolder)))
        return text("This folder is inside the folder of the automatic save backups.");
    return {};
}

QString listFile(const QString &stateDir, const QString &dataDirKey)
{
    return QDir(stateDir).filePath(QStringLiteral("scheduled-backups-%1.toml").arg(dataDirKey));
}

QList<Entry> readList(const QString &file)
{
    QList<Entry> out;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QByteArray bytes = f.readAll();
    toml::table root;
    try {
        root = toml::parse(std::string_view(bytes.constData(), size_t(bytes.size())));
    } catch (const toml::parse_error &) {
        qCWarning(lcBackup).noquote() << file << "doesn't parse; the scheduled backups it listed are no longer pruned";
        return out;
    }
    const toml::array *entries = root["backup"].as_array();
    if (!entries)
        return out;
    for (const toml::node &node : *entries) {
        const toml::table *table = node.as_table();
        const auto *path = table ? table->get_as<std::string>("path") : nullptr;
        const auto *kind = table ? table->get_as<std::string>("kind") : nullptr;
        if (!path || !kind)
            continue;
        Entry entry;
        entry.path = QString::fromStdString(path->get());
        entry.kind = QString::fromStdString(kind->get());
        if (const auto *t = table->get_as<toml::date_time>("time"))
            entry.time = fromToml(t->get());
        out.append(entry);
    }
    return out;
}

bool writeList(const QString &file, const QList<Entry> &entries, QString *error)
{
    toml::array array;
    for (const Entry &entry : entries) {
        array.push_back(toml::table{
            {"path", entry.path.toStdString()},
            {"kind", entry.kind.toStdString()},
            {"time", toToml(entry.time)},
        });
    }
    std::ostringstream out;
    out << "# The backups the schedule wrote: the only files it deletes when it prunes.\n\n";
    if (!array.empty())
        out << toml::table{{"backup", std::move(array)}} << '\n';

    QDir().mkpath(QFileInfo(file).absolutePath());
    if (const QString failure = Problems::saved(QStringLiteral("backup"), file,
                                                writeAtomically(file, QByteArray::fromStdString(out.str())));
        !failure.isEmpty()) {
        if (error)
            *error = failure;
        return false;
    }
    return true;
}

bool record(const QString &file, const Entry &entry, QString *error)
{
    QList<Entry> all = readList(file);
    all.removeIf([&](const Entry &e) { return e.path == entry.path; });
    all.append(entry);
    return writeList(file, all, error);
}

QString prune(const QString &file, const QString &kind, int keep, const MovedAside::Trash &trash)
{
    QList<Entry> all = readList(file);
    const qsizetype before = all.size();
    all.removeIf([](const Entry &e) { return !present(e.path); });
    bool changed = all.size() != before;

    QList<Entry> mine;
    for (const Entry &e : std::as_const(all)) {
        if (e.kind == kind)
            mine.append(e);
    }
    std::stable_sort(mine.begin(), mine.end(), [](const Entry &a, const Entry &b) { return a.time < b.time; });

    QStringList failures;
    for (qsizetype i = 0; i < mine.size() - std::max(keep, 1); ++i) {
        QString failure;
        if (trash(mine[i].path, &failure)) {
            all.removeIf([&](const Entry &e) { return e.path == mine[i].path; });
            changed = true;
        } else {
            failures.append(QStringLiteral("%1: %2").arg(mine[i].path, failure));
        }
    }
    QString error;
    if (changed && !writeList(file, all, &error))
        failures.append(error);
    return failures.join(u'\n');
}

QString attemptsFile(const QString &stateDir, const QString &dataDirKey)
{
    return QDir(stateDir).filePath(QStringLiteral("scheduled-attempts-%1.toml").arg(dataDirKey));
}

QHash<QString, Attempt> readAttempts(const QString &file)
{
    QHash<QString, Attempt> out;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly))
        return out;
    const QByteArray bytes = f.readAll();
    toml::table root;
    try {
        root = toml::parse(std::string_view(bytes.constData(), size_t(bytes.size())));
    } catch (const toml::parse_error &) {
        qCWarning(lcBackup).noquote() << file << "doesn't parse; the last scheduled attempts are forgotten";
        return out;
    }
    for (const auto &[key, node] : root) {
        const toml::table *table = node.as_table();
        if (!table)
            continue;
        Attempt attempt;
        if (const auto *t = table->get_as<toml::date_time>("time"))
            attempt.time = fromToml(t->get());
        if (const auto *e = table->get_as<std::string>("error"))
            attempt.error = QString::fromStdString(e->get());
        out.insert(QString::fromUtf8(key.data(), qsizetype(key.length())), attempt);
    }
    return out;
}

bool writeAttempt(const QString &file, const QString &kind, const Attempt &attempt, QString *error)
{
    QHash<QString, Attempt> all = readAttempts(file);
    all.insert(kind, attempt);
    toml::table root;
    for (const QString &k : {QStringLiteral("library"), QStringLiteral("saves")}) {
        if (!all.contains(k))
            continue;
        const Attempt &a = all.value(k);
        toml::table table{{"time", toToml(a.time)}};
        if (!a.error.isEmpty())
            table.insert("error", a.error.toStdString());
        root.insert(k.toStdString(), std::move(table));
    }
    std::ostringstream out;
    out << "# How the schedule's last try of each kind went, for Settings → Library.\n\n" << root << '\n';
    QDir().mkpath(QFileInfo(file).absolutePath());
    if (const QString failure = Problems::saved(QStringLiteral("backup"), file,
                                                writeAtomically(file, QByteArray::fromStdString(out.str())));
        !failure.isEmpty()) {
        if (error)
            *error = failure;
        return false;
    }
    return true;
}
}
