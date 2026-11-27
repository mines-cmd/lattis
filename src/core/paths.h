#pragma once

#include <QString>

// See docs/code/core.md.
namespace Paths {
inline QString expandHome(const QString &path, const QString &home)
{
    if (path == u'~')
        return home;
    if (path.startsWith(QLatin1String("~/")))
        return home + path.mid(1);
    return path;
}

inline QString tilde(const QString &path, const QString &home)
{
    if (home.isEmpty())
        return path;
    if (path == home)
        return QStringLiteral("~");
    return path.startsWith(home + u'/') ? u'~' + path.mid(home.size()) : path;
}
}
