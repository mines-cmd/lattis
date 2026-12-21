#include "problems.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QJSEngine>
#include <QRegularExpression>
#include <QSet>
#include <QThread>

#include <algorithm>

Problems *Problems::instance()
{
    // Never destroyed: destructors write files too (Theme's pending saves) and report how that went.
    static Problems *const problems = [] {
        auto *made = new Problems;
        if (QCoreApplication::instance())
            made->moveToThread(QCoreApplication::instance()->thread());
        return made;
    }();
    return problems;
}

Problems *Problems::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(instance(), QJSEngine::CppOwnership);
    return instance();
}

QString Problems::fileNamed(const QString &dataDir, const QString &message)
{
    static const QRegularExpression pattern(QStringLiteral("^(\\S+\\.toml):\\d+:"));
    const QRegularExpressionMatch match = pattern.match(message);
    if (!match.hasMatch())
        return {};
    const QString path = QDir(dataDir).absoluteFilePath(match.captured(1));
    return QFileInfo::exists(path) ? path : QString();
}

void Problems::setLoaded(const QString &source, const QStringList &messages, const QStringList &serious,
                         const QString &dataDir, const QString &file)
{
    Problems *self = instance();
    if (QThread::currentThread() != self->thread()) {
        QMetaObject::invokeMethod(
            self, [=] { setLoaded(source, messages, serious, dataDir, file); }, Qt::QueuedConnection);
        return;
    }

    const QSet<QString> lit(serious.cbegin(), serious.cend());
    QList<Problem> found;
    found.reserve(messages.size());
    for (const QString &message : messages) {
        const QString named = fileNamed(dataDir, message);
        found.append({source, message, named.isEmpty() ? file : named, lit.contains(message)});
    }

    auto entry = std::find_if(self->m_loaded.begin(), self->m_loaded.end(),
                              [&](const auto &loaded) { return loaded.first == source; });
    if (entry == self->m_loaded.end()) {
        if (found.isEmpty())
            return;
        self->m_loaded.append({source, found});
    } else {
        if (entry->second == found)
            return;
        entry->second = found;
    }
    emit self->changed();
}

void Problems::report(const QString &source, const QString &file, const QString &message)
{
    Problems *self = instance();
    if (QThread::currentThread() != self->thread()) {
        QMetaObject::invokeMethod(self, [=] { report(source, file, message); }, Qt::QueuedConnection);
        return;
    }

    if (!message.isEmpty())
        ++self->m_failedSaves;
    const QString path = QDir::cleanPath(file);
    const auto old = std::find_if(self->m_failed.begin(), self->m_failed.end(), [&](const Problem &p) {
        return p.source == source && p.file == path;
    });
    if (old != self->m_failed.end()) {
        if (old->message == message)
            return;
        self->m_failed.erase(old);
    } else if (message.isEmpty()) {
        return;
    }
    if (!message.isEmpty())
        self->m_failed.prepend({source, message, path, true});
    emit self->changed();
}

QString Problems::saved(const QString &source, const QString &file, const QString &error)
{
    savedMessage(source, file, error);
    return error;
}

QString Problems::savedMessage(const QString &source, const QString &file, const QString &error)
{
    const QString message =
        error.isEmpty() ? QString() : tr("Couldn't save %1: %2").arg(QFileInfo(file).fileName(), error);
    report(source, file, message);
    return message;
}

void Problems::refused()
{
    Problems *self = instance();
    if (QThread::currentThread() != self->thread()) {
        QMetaObject::invokeMethod(self, [] { refused(); }, Qt::QueuedConnection);
        return;
    }
    ++self->m_failedSaves;
}

QList<Problems::Problem> Problems::all() const
{
    QList<Problem> out = m_failed;
    for (const auto &[source, loaded] : m_loaded)
        out += loaded;
    return out;
}

QVariantList Problems::entries() const
{
    QList<Problem> merged;
    QList<QStringList> sources;
    QHash<QString, qsizetype> rows;
    for (const Problem &problem : all()) {
        const auto row = rows.constFind(problem.message);
        if (row != rows.constEnd() && problem.serious)
            merged[*row].serious = true;
        if (row == rows.constEnd()) {
            rows.insert(problem.message, merged.size());
            merged.append(problem);
            sources.append(QStringList{problem.source});
            continue;
        }
        if (!sources[*row].contains(problem.source))
            sources[*row].append(problem.source);
        if (merged[*row].file.isEmpty())
            merged[*row].file = problem.file;
    }

    // Unlike fileNamed()'s, the path may hold spaces: this only moves it to a line of its own.
    static const QRegularExpression located(QStringLiteral("^([^:]+\\.(?:toml|json)):(\\d+): (.+)$"),
                                            QRegularExpression::DotMatchesEverythingOption);
    QVariantList out;
    out.reserve(merged.size());
    for (qsizetype i = 0; i < merged.size(); ++i) {
        const QRegularExpressionMatch at = located.match(merged[i].message);
        const QString &file = merged[i].file;
        // Opening anything else (an AppImage, a .desktop file) could run it.
        const bool text = (file.endsWith(QLatin1String(".toml")) || file.endsWith(QLatin1String(".json")))
                          && QFileInfo(file).isFile();
        out.append(QVariantMap{{QStringLiteral("message"), merged[i].message},
                               {QStringLiteral("text"), at.hasMatch() ? at.captured(3) : merged[i].message},
                               {QStringLiteral("path"), at.captured(1)},
                               {QStringLiteral("line"), at.captured(2).toInt()},
                               {QStringLiteral("file"), text ? file : QString()},
                               {QStringLiteral("sources"), sources[i]},
                               {QStringLiteral("dismissable"), dismissable(merged[i].message)},
                               {QStringLiteral("serious"), merged[i].serious}});
    }
    return out;
}

int Problems::count() const
{
    QSet<QString> messages;
    for (const Problem &problem : all())
        messages.insert(problem.message);
    return int(messages.size());
}

bool Problems::serious() const
{
    const QList<Problem> problems = all();
    return std::any_of(problems.cbegin(), problems.cend(), [](const Problem &problem) { return problem.serious; });
}

int Problems::seriousCount() const
{
    QSet<QString> messages;
    for (const Problem &problem : all()) {
        if (problem.serious)
            messages.insert(problem.message);
    }
    return int(messages.size());
}

bool Problems::dismissable(const QString &message) const
{
    const auto says = [&](const Problem &problem) { return problem.message == message; };
    return std::any_of(m_failed.cbegin(), m_failed.cend(), says)
           && std::none_of(m_loaded.cbegin(), m_loaded.cend(), [&](const auto &loaded) {
                  return std::any_of(loaded.second.cbegin(), loaded.second.cend(), says);
              });
}

void Problems::dismiss(const QString &message)
{
    if (!dismissable(message))
        return;
    m_failed.removeIf([&](const Problem &problem) { return problem.message == message; });
    emit changed();
}

void Problems::clear()
{
    if (m_failed.isEmpty() && m_loaded.isEmpty())
        return;
    m_failed.clear();
    m_loaded.clear();
    emit changed();
}
