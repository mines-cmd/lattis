#pragma once

#include <QRegularExpression>
#include <QString>

// See docs/code/core.md.
namespace Flatpak {
// Flatpak's rules for an application name. A name that passes can go on a command line and into a path.
inline bool validAppId(const QString &appId)
{
    // Three elements at least; none starts with a digit, and only the last one may hold '-'.
    static const QRegularExpression pattern(
        QStringLiteral("\\A[A-Za-z_][A-Za-z0-9_]*(?:\\.[A-Za-z_][A-Za-z0-9_]*)+\\.[A-Za-z_-][A-Za-z0-9_-]*\\z"));
    return appId.size() <= 255 && pattern.match(appId).hasMatch();
}

// Where the sandbox keeps an app's files: what it saves stays here after an uninstall.
inline QString appDir(const QString &home, const QString &appId)
{
    return home + QStringLiteral("/.var/app/") + appId;
}
}
