#include "releasesource.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>

#include <algorithm>

namespace {
const QRegularExpression &namePart()
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]*$"));
    return re;
}

const QRegularExpression &hostName()
{
    static const QRegularExpression re(QStringLiteral("^[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?(\\.[A-Za-z0-9]([A-Za-z0-9-]*[A-Za-z0-9])?)+$"));
    return re;
}

bool allParts(const QStringList &parts)
{
    return std::all_of(parts.cbegin(), parts.cend(), [](const QString &p) { return namePart().match(p).hasMatch(); });
}

QString idText(const QJsonValue &value)
{
    if (value.isDouble())
        return QString::number(qint64(value.toDouble()));
    return value.toString();
}

QString digestOf(const QJsonValue &value)
{
    const QString text = value.toString();
    return text.startsWith(QLatin1String("sha256:")) ? text.mid(7).toLower() : QString();
}

// Forgejo's releases API answers in GitHub's shape.
std::optional<Release> fromGitHub(const QJsonObject &root, QString *error, const QString &label)
{
    if (!root.contains(QLatin1String("tag_name"))) {
        *error = root.value(QLatin1String("message")).toString(QStringLiteral("%1 sent an answer that isn't a release").arg(label));
        return std::nullopt;
    }
    Release release;
    release.tag = root.value(QLatin1String("tag_name")).toString();
    release.date = root.value(QLatin1String("published_at")).toString();
    release.notes = root.value(QLatin1String("body")).toString();
    release.url = root.value(QLatin1String("html_url")).toString();
    release.prerelease = root.value(QLatin1String("prerelease")).toBool();
    for (const QJsonValue &item : root.value(QLatin1String("assets")).toArray()) {
        const QJsonObject a = item.toObject();
        ReleaseAsset asset;
        asset.id = idText(a.value(QLatin1String("id")));
        asset.name = a.value(QLatin1String("name")).toString();
        asset.url = QUrl(a.value(QLatin1String("browser_download_url")).toString());
        asset.size = qint64(a.value(QLatin1String("size")).toDouble());
        asset.sha256 = digestOf(a.value(QLatin1String("digest")));
        asset.date = a.value(QLatin1String("updated_at")).toString(a.value(QLatin1String("created_at")).toString());
        if (ReleaseSources::safeFileName(asset.name) && asset.url.isValid())
            release.assets.append(asset);
    }
    return release;
}

std::optional<Release> fromGitLab(const QJsonObject &root, QString *error)
{
    if (!root.contains(QLatin1String("tag_name"))) {
        *error = root.value(QLatin1String("message")).toString(QStringLiteral("The server sent an answer that isn't a release"));
        return std::nullopt;
    }
    Release release;
    release.tag = root.value(QLatin1String("tag_name")).toString();
    release.date = root.value(QLatin1String("released_at")).toString();
    release.notes = root.value(QLatin1String("description")).toString();
    release.url = root.value(QLatin1String("_links")).toObject().value(QLatin1String("self")).toString();
    for (const QJsonValue &item : root.value(QLatin1String("assets")).toObject().value(QLatin1String("links")).toArray()) {
        const QJsonObject a = item.toObject();
        ReleaseAsset asset;
        asset.id = idText(a.value(QLatin1String("id")));
        asset.name = a.value(QLatin1String("name")).toString();
        const QString direct = a.value(QLatin1String("direct_asset_url")).toString();
        asset.url = QUrl(direct.isEmpty() ? a.value(QLatin1String("url")).toString() : direct);
        asset.date = release.date;
        if (ReleaseSources::safeFileName(asset.name) && asset.url.isValid())
            release.assets.append(asset);
    }
    return release;
}
}

QUrl ReleaseSource::apiUrl() const
{
    if (host == Host::GitHub) {
        return QUrl(QStringLiteral("https://api.github.com/repos/%1/releases%2")
                        .arg(project, prereleases ? QStringLiteral("?per_page=20") : QStringLiteral("/latest")));
    }
    if (host == Host::Forgejo)
        return QUrl(QStringLiteral("https://%1/api/v1/repos/%2/releases/latest").arg(server, project));
    return QUrl(QStringLiteral("https://%1/api/v4/projects/%2/releases?per_page=1")
                    .arg(server, QString::fromLatin1(QUrl::toPercentEncoding(project))),
                QUrl::TolerantMode);
}

QString ReleaseSource::label() const
{
    return host == Host::GitHub ? QStringLiteral("GitHub") : server;
}

namespace ReleaseSources {
std::optional<ReleaseSource> parse(const QString &text, QString *error)
{
    const auto fail = [&](const QString &message) {
        if (error)
            *error = message;
        return std::optional<ReleaseSource>();
    };
    ReleaseSource source;
    if (text.startsWith(QLatin1String("github:"))) {
        const QStringList parts = text.mid(7).split(u'/');
        if (parts.size() != 2 || !allParts(parts))
            return fail(QStringLiteral("release is \"github:<owner>/<repo>\""));
        source.host = ReleaseSource::Host::GitHub;
        source.server = QStringLiteral("github.com");
        source.project = text.mid(7);
        return source;
    }
    if (text.startsWith(QLatin1String("gitlab:"))) {
        const QStringList parts = text.mid(7).split(u'/');
        if (parts.size() < 3 || !hostName().match(parts.first()).hasMatch() || !allParts(parts.mid(1)))
            return fail(QStringLiteral("release is \"gitlab:<host>/<group>/<project>\""));
        source.host = ReleaseSource::Host::GitLab;
        source.server = parts.first();
        source.project = parts.mid(1).join(u'/');
        return source;
    }
    if (text.startsWith(QLatin1String("forgejo:"))) {
        const QStringList parts = text.mid(8).split(u'/');
        if (parts.size() != 3 || !hostName().match(parts.first()).hasMatch() || !allParts(parts.mid(1)))
            return fail(QStringLiteral("release is \"forgejo:<host>/<owner>/<repo>\""));
        source.host = ReleaseSource::Host::Forgejo;
        source.server = parts.first();
        source.project = parts.mid(1).join(u'/');
        return source;
    }
    return fail(QStringLiteral("release starts with github:, gitlab: or forgejo:, like \"github:owner/repo\""));
}

bool isRolling(const QString &tag)
{
    if (tag.isEmpty())
        return false;
    return std::none_of(tag.cbegin(), tag.cend(), [](QChar c) { return c.isDigit(); });
}

QString versionText(const QString &tag, bool prerelease, const QString &assetDate)
{
    QString text = tag;
    if (isRolling(tag) && assetDate.size() >= 10)
        text += u' ' + assetDate.left(10);
    return prerelease ? text + QStringLiteral(" (pre-release)") : text;
}

std::optional<Release> parseRelease(const ReleaseSource &source, const QByteArray &json, QString *error,
                                    const QString &assetPatterns)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(json, &parseError);
    if (source.host == ReleaseSource::Host::GitHub && source.prereleases && doc.isArray()) {
        // GitHub lists the newest first; a cached /latest answer (an object) falls through to the single parse.
        if (doc.array().isEmpty()) {
            *error = QStringLiteral("There is no release yet");
            return std::nullopt;
        }
        for (const QJsonValue &item : doc.array()) {
            const QJsonObject candidate = item.toObject();
            if (candidate.value(QLatin1String("draft")).toBool())
                continue;
            QString ignored;
            const auto release = fromGitHub(candidate, &ignored, source.label());
            if (!release || !(assetPatterns.isEmpty() || pickAsset(*release, assetPatterns)))
                continue;
            // A rolling release heads the list forever; only the nightlies switch lets it be the answer.
            if (!source.nightlies && isRolling(release->tag))
                continue;
            return release;
        }
        *error = assetPatterns.isEmpty() ? QStringLiteral("There is no release yet")
                                         : QStringLiteral("None of the latest releases has a download named %1")
                                               .arg(assetPatterns);
        return std::nullopt;
    }
    QJsonObject root;
    if (doc.isArray() && !doc.array().isEmpty())
        root = doc.array().first().toObject();
    else if (doc.isObject())
        root = doc.object();
    else {
        *error = doc.isArray() ? QStringLiteral("There is no release yet")
                               : QStringLiteral("%1 sent an answer that isn't JSON").arg(source.label());
        return std::nullopt;
    }
    if (source.host == ReleaseSource::Host::GitLab)
        return fromGitLab(root, error);
    return fromGitHub(root, error, source.label());
}

bool safeFileName(const QString &name)
{
    return !name.isEmpty() && !name.startsWith(u'.') && !name.contains(u'/') && !name.contains(u'\\');
}

QString fromUrl(const QString &text)
{
    QString rest = text.trimmed();
    static const QRegularExpression scheme(QStringLiteral("^https?://"), QRegularExpression::CaseInsensitiveOption);
    const auto start = scheme.match(rest);
    if (start.hasMatch())
        rest = rest.mid(start.capturedLength());
    else if (!rest.startsWith(QLatin1String("github.com/"), Qt::CaseInsensitive)
             && !rest.startsWith(QLatin1String("www.github.com/"), Qt::CaseInsensitive)
             && !rest.contains(QLatin1String("gitlab")))
        return {};
    rest = rest.section(QRegularExpression(QStringLiteral("[?#]")), 0, 0);
    QStringList parts = rest.split(u'/', Qt::SkipEmptyParts);
    if (parts.size() < 3)
        return {};
    const QString host = parts.takeFirst().toLower();
    if (host == QLatin1String("github.com") || host == QLatin1String("www.github.com")) {
        QString repo = parts.at(1);
        if (repo.endsWith(QLatin1String(".git")))
            repo.chop(4);
        const QString source = QStringLiteral("github:") + parts.at(0) + u'/' + repo;
        return parse(source) ? source : QString();
    }
    if (!host.contains(QLatin1String("gitlab")))
        return {};
    const int dash = parts.indexOf(QStringLiteral("-"));
    if (dash >= 0)
        parts = parts.mid(0, dash);
    if (parts.size() < 2)
        return {};
    if (parts.last().endsWith(QLatin1String(".git")))
        parts.last().chop(4);
    const QString source = QStringLiteral("gitlab:") + host + u'/' + parts.join(u'/');
    return parse(source) ? source : QString();
}

QString withoutZsync(const QString &patterns)
{
    QStringList out;
    for (QString pattern : patterns.split(u';', Qt::SkipEmptyParts)) {
        pattern = pattern.trimmed();
        if (pattern.endsWith(QLatin1String(".zsync"), Qt::CaseInsensitive))
            pattern.chop(6);
        if (!pattern.isEmpty())
            out.append(pattern);
    }
    return out.join(u';');
}

bool matches(const QString &name, const QString &patterns)
{
    for (const QString &pattern : patterns.split(u';', Qt::SkipEmptyParts)) {
        const QRegularExpression re(QRegularExpression::wildcardToRegularExpression(pattern.trimmed()),
                                    QRegularExpression::CaseInsensitiveOption);
        if (re.match(name).hasMatch())
            return true;
    }
    return false;
}

const ReleaseAsset *pickAsset(const Release &release, const QString &patterns)
{
    // The patterns are in order of preference.
    for (const QString &pattern : patterns.split(u';', Qt::SkipEmptyParts)) {
        for (const ReleaseAsset &asset : release.assets) {
            if (matches(asset.name, pattern))
                return &asset;
        }
    }
    return nullptr;
}
}
