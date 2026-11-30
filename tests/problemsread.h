#pragma once

#include "problems.h"

#include <QDir>
#include <QFile>
#include <QString>
#include <QStringList>

// What Problems holds from `source`, about `file` when one is given: the messages.
inline QStringList problemsFrom(const QString &source, const QString &file = {})
{
    QStringList out;
    for (const Problems::Problem &problem : Problems::instance()->all()) {
        if (problem.source == source && (file.isEmpty() || problem.file == QDir::cleanPath(file)))
            out.append(problem.message);
    }
    return out;
}

// Those of `source` that light the app menu's dot.
inline QStringList seriousFrom(const QString &source)
{
    QStringList out;
    for (const Problems::Problem &problem : Problems::instance()->all()) {
        if (problem.source == source && problem.serious)
            out.append(problem.message);
    }
    return out;
}

// A folder nothing can be created, replaced or removed in while this lives.
class LockedFolder
{
public:
    explicit LockedFolder(const QString &path)
        : m_path(path)
        , m_before(QFile::permissions(path))
        , m_locked(QFile::setPermissions(path, QFile::ReadOwner | QFile::ExeOwner))
    {
    }
    ~LockedFolder() { unlock(); }
    Q_DISABLE_COPY_MOVE(LockedFolder)

    bool locked() const { return m_locked; }
    void unlock() { QFile::setPermissions(m_path, m_before); }

private:
    QString m_path;
    QFileDevice::Permissions m_before;
    bool m_locked;
};
