#pragma once

#include <QObject>
#include <QString>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

// See docs/code/core.md.
class PathInput : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

public:
    enum class Kind { Folder, File, Any };

    struct Result
    {
        QString path;
        QString error;
    };

    static Result resolve(const QString &typed, Kind kind, bool mayBeMissing, const QString &home);

    Q_INVOKABLE QVariantMap check(const QString &typed, const QString &kind, bool mayBeMissing = false) const;
};
