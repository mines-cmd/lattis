#pragma once

#include <QByteArray>
#include <QSaveFile>
#include <QString>

// Replaces `path` with `bytes` in one step, so a reader finds the old file or the new one, never a part of it.
// Returns why it failed, for the caller to put in its own message, or an empty string. The folder has to
// exist. `permissions`, when given, are set before the first byte is written.
inline QString writeAtomically(const QString &path, const QByteArray &bytes, QFileDevice::Permissions permissions = {})
{
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly) && (!permissions || file.setPermissions(permissions))
        && file.write(bytes) == bytes.size() && file.commit())
        return {};
    return file.errorString();
}
