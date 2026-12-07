#include "pathinput.h"

#include "paths.h"

#include <QDir>
#include <QFileInfo>

namespace {

QString normalized(const QString &typed, const QString &home)
{
    QString path = typed.trimmed();
    if (path.size() > 1 && (path.front() == u'"' || path.front() == u'\'') && path.back() == path.front())
        path = path.mid(1, path.size() - 2);
    const QLatin1String scheme("file://");
    if (path.startsWith(scheme)) {
        // Not QUrl: an unescaped "#" or "?" in a hand-written URL would cut the path short.
        path = QString::fromUtf8(QByteArray::fromPercentEncoding(path.mid(scheme.size()).toUtf8()));
    }
    return Paths::expandHome(path, home);
}

}

PathInput::Result PathInput::resolve(const QString &typed, Kind kind, bool mayBeMissing, const QString &home)
{
    const QString path = normalized(typed, home);
    if (path.isEmpty())
        return {};
    if (!QDir::isAbsolutePath(path))
        return {{}, tr("Type the full path, starting with / or ~")};

    const QString clean = QDir::cleanPath(path);
    const QFileInfo info(clean);
    if (!info.exists()) {
        if (kind != Kind::File && mayBeMissing)
            return {clean, {}};
        return {{}, tr("Nothing is at this path")};
    }
    if (kind == Kind::Folder && !info.isDir())
        return {{}, tr("This is not a folder")};
    if (kind == Kind::File && !info.isFile())
        return {{}, tr("This is not a file")};
    return {clean, {}};
}

QVariantMap PathInput::check(const QString &typed, const QString &kind, bool mayBeMissing) const
{
    const Kind wanted = kind == QLatin1String("file") ? Kind::File
                      : kind == QLatin1String("any")  ? Kind::Any
                                                      : Kind::Folder;
    const Result result = resolve(typed, wanted, mayBeMissing, QDir::homePath());
    return {{QStringLiteral("path"), result.path}, {QStringLiteral("error"), result.error}};
}
