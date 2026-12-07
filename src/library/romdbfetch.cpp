#include "romdbfetch.h"
#include "atomicwrite.h"
#include "http.h"

#include <QDir>
#include <QFile>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QUrl>

Q_LOGGING_CATEGORY(lcRomDbFetch, "lattis.romdb.fetch")

namespace RomDbFetch {
namespace {
bool s_enabled = false;
// The largest real database is 2 MB.
constexpr qint64 kMaxBytes = qint64(16) * 1024 * 1024;
}

void setEnabled(bool enabled)
{
    s_enabled = enabled;
}

QString baseUrl()
{
    QString url = qEnvironmentVariable("LATTIS_ROMDB_URL");
    if (url.isEmpty())
        url = QString::fromLatin1(kDefaultUrl);
    return url.endsWith(u'/') ? url : url + u'/';
}

bool download(const QString &base, const QString &platform, const QString &path, int timeoutMs,
              const std::function<bool()> &cancelled)
{
    if (cancelled && cancelled())
        return false;
    const QString file = RomDb::fileOf(platform);
    if (file.isEmpty())
        return false;
    Http::Policy policy;
    policy.timeout = Http::Timeout::Total;
    policy.timeoutMs = timeoutMs;
    policy.maxBytes = kMaxBytes;
    // The scan's thread sets the flag; nothing can signal the blocked thread from outside.
    policy.cancelled = cancelled;
    // The canned-answers mode of the metadata lookup never reaches the network.
    policy.fixture = [](const QUrl &) {
        return qEnvironmentVariableIsSet("LATTIS_METADATA_FIXTURES") && !qEnvironmentVariableIsSet("LATTIS_ROMDB_URL");
    };

    const QNetworkRequest request{QUrl(base + file + QStringLiteral(".tsv"))};
    QByteArray body;
    Http::fetch(request, policy, [&](QNetworkReply *reply) {
        if (reply->error() == QNetworkReply::NoError && !Http::tooLarge(reply))
            body = reply->readAll();
        else if (!Http::tooLarge(reply))
            qCDebug(lcRomDbFetch).noquote() << "could not download"
                                           << request.url().toString(QUrl::RemoveQuery | QUrl::RemoveUserInfo)
                                           << Http::errorText(reply);
    });
    // A page that isn't a database (an error page with a 200) parses to nothing.
    if (RomDb::parse(body).isEmpty())
        return false;

    if (const QString error = writeAtomically(path, body); !error.isEmpty()) {
        qCDebug(lcRomDbFetch).noquote() << "could not write" << path << error;
        return false;
    }
    // Earlier versions downloaded into this file first, and could leave it behind.
    QFile::remove(path + QStringLiteral(".partial"));
    return true;
}

RomDbOptions options(const QString &cacheDir, bool allowDownload, std::function<bool()> cancelled)
{
    RomDbOptions out;
    out.cancelled = cancelled;
    if (cacheDir.isEmpty())
        return out;
    out.dir = QDir(cacheDir).filePath(QStringLiteral("romdb"));
    if (allowDownload && s_enabled) {
        out.download = [base = baseUrl(), cancelled](const QString &platform, const QString &path) {
            return download(base, platform, path, 20000, cancelled);
        };
    }
    return out;
}
}
