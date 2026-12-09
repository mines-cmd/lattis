#include "apppaths.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

namespace AppPaths {
namespace {
QString s_temporaryDir;
QString s_missing;
}

QString missingTarget(const QString &dataDir)
{
    const QFileInfo info(dataDir);
    if (!info.isSymLink() || info.exists())
        return {};
    const QString target = info.symLinkTarget();
    return target.isEmpty() ? QDir::cleanPath(dataDir) : target;
}

QString temporaryLibrary(const QString &missing)
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation);
    if (base.isEmpty())
        base = QDir::tempPath();
    return base + QStringLiteral("/lattis-temporary-library-") + dataDirKey(missing);
}

void useTemporaryLibrary(const QString &dir, const QString &missing)
{
    s_temporaryDir = dir;
    s_missing = missing;
}

QString missingLibrary()
{
    return s_missing;
}

QString dataDir()
{
    if (!s_temporaryDir.isEmpty())
        return s_temporaryDir;
    const QString overridden = qEnvironmentVariable("LATTIS_DATA");
    if (!overridden.isEmpty())
        return QDir(overridden).absolutePath();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString cacheDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
}

QString stateDir()
{
    return QStandardPaths::writableLocation(QStandardPaths::StateLocation);
}

QString toolsDir()
{
    return stateDir() + QStringLiteral("/tools");
}

QString dataDirKey(const QString &dataDir)
{
    const QByteArray path = QDir(dataDir).absolutePath().toUtf8();
    return QString::fromLatin1(QCryptographicHash::hash(path, QCryptographicHash::Sha1).toHex().left(12));
}
}
