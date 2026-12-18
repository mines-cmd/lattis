#include "appupdate.h"

#include "atomicwrite.h"
#include "problems.h"
#include "releasesource.h"
#include "tomlsection.h"
#include "versions.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextTable>

Q_LOGGING_CATEGORY(lcAppUpdate, "lattis.appupdate")

AppUpdate::Setup AppUpdate::s_setup;

namespace {
constexpr qint64 DaySeconds = 24 * 3600;
const QString ReleaseProject = QStringLiteral("github:mines-cmd/lattis");
const QString AssetPattern = QStringLiteral("Lattis-*-x86_64.AppImage");

QString tr(const char *text)
{
    return QCoreApplication::translate("AppUpdate", text);
}

QString plainVersion(const QString &tag)
{
    QString t = tag.trimmed();
    if (t.startsWith(u'v') || t.startsWith(u'V'))
        t.remove(0, 1);
    return t;
}
}

namespace AppUpdates {
QString replaceBlocker(const QString &appImage, const QString &applicationsDir)
{
    const QFileInfo file(appImage);
    if (!file.isFile())
        return tr("The AppImage file isn't there");
    if (!QFileInfo(file.absolutePath()).isWritable())
        return tr("%1 can't be written to").arg(QDir::toNativeSeparators(file.absolutePath()));
    // The managers keep the file and its menu entry in step, and would put the old one back.
    const QString manager = managedBy(appImage, applicationsDir);
    if (!manager.isEmpty())
        return tr("It is managed by %1, which updates it").arg(manager);
    return {};
}

QString managedBy(const QString &appImage, const QString &applicationsDir)
{
    const struct
    {
        const char *pattern;
        const char *name;
    } managers[] = {{"gearlever_*.desktop", "Gear Lever"}, {"appimagekit_*.desktop", "AppImageLauncher"}};
    const QByteArray path = QFileInfo(appImage).absoluteFilePath().toUtf8();
    for (const auto &manager : managers) {
        const QDir dir(applicationsDir);
        for (const QString &entry : dir.entryList({QString::fromLatin1(manager.pattern)}, QDir::Files)) {
            QFile f(dir.filePath(entry));
            if (f.open(QIODevice::ReadOnly) && f.readAll().contains(path))
                return QString::fromLatin1(manager.name);
        }
    }
    return {};
}
}

void AppUpdate::setAppImage(const QString &appImage)
{
    m_setup.appImage = appImage;
    m_blocker = m_available ? AppUpdates::replaceBlocker(appImage, m_setup.applicationsDir) : QString();
    emit changed();
}

AppUpdate *AppUpdate::instance()
{
    static AppUpdate *update = [] {
        auto *u = new AppUpdate(s_setup, QCoreApplication::instance());
        QJSEngine::setObjectOwnership(u, QJSEngine::CppOwnership);
        return u;
    }();
    return update;
}

AppUpdate::AppUpdate(const Setup &setup, QObject *parent)
    : QObject(parent)
    , m_setup(setup)
{
    // The hooks stand in for the release and the running file, and only exist in fixture mode.
    if (!qEnvironmentVariableIsEmpty("LATTIS_INSTALL_FIXTURES")) {
        const QString release = qEnvironmentVariable("LATTIS_UPDATE_RELEASE");
        if (!release.isEmpty()) {
            m_releaseUrl = release.contains(QStringLiteral("://")) ? QUrl(release) : QUrl::fromLocalFile(release);
            m_relaxed = true;
        }
        const QString appImage = qEnvironmentVariable("LATTIS_UPDATE_APPIMAGE");
        if (!appImage.isEmpty()) {
            m_setup.appImage = appImage;
            m_setup.enabled = true;
        }
    }
    m_available = m_setup.enabled && !m_setup.appImage.isEmpty();
    if (m_available)
        m_blocker = AppUpdates::replaceBlocker(m_setup.appImage, m_setup.applicationsDir);
    loadWhatsNew();
    m_daily.setSingleShot(true);
    connect(&m_daily, &QTimer::timeout, this, &AppUpdate::dailyCheck);
    if (auto *app = QCoreApplication::instance())
        connect(app, &QCoreApplication::aboutToQuit, this, [this] {
            if (m_state == State::Checking || m_state == State::Downloading)
                cancel();
        });
}

AppUpdate::~AppUpdate()
{
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
    }
    delete m_download;
}

QString AppUpdate::state() const
{
    switch (m_state) {
    case State::Idle: return QStringLiteral("idle");
    case State::Checking: return QStringLiteral("checking");
    case State::Downloading: return QStringLiteral("downloading");
    case State::Ready: return QStringLiteral("ready");
    case State::Failed: return QStringLiteral("failed");
    }
    return QStringLiteral("idle");
}

bool AppUpdate::skipped() const
{
    return m_hasUpdate && m_setup.skippedVersion && m_setup.skippedVersion() == m_version;
}

QUrl AppUpdate::releasePage() const
{
    const QString base = QStringLiteral("https://github.com/") + ReleaseProject.mid(7) + QStringLiteral("/releases/");
    return QUrl(m_release.tag.isEmpty() ? base + QStringLiteral("latest") : base + QStringLiteral("tag/") + m_release.tag);
}

QUrl AppUpdate::installedReleasePage() const
{
    const QString base = QStringLiteral("https://github.com/") + ReleaseProject.mid(7) + QStringLiteral("/releases");
    return QUrl(m_setup.enabled ? base + QStringLiteral("/tag/v") + currentVersion() : base);
}

QString AppUpdate::runningGame() const
{
    return m_setup.runningGame ? m_setup.runningGame() : QString();
}

QString AppUpdate::currentVersion() const
{
    return m_currentVersion.isEmpty() ? QCoreApplication::applicationVersion() : m_currentVersion;
}

void AppUpdate::setCurrentVersion(const QString &version)
{
    m_currentVersion = version;
    loadWhatsNew();
}

void AppUpdate::setPace(qint64 bytes, int tickMs)
{
    m_paceBytes = bytes;
    m_paceTickMs = tickMs;
}

QString AppUpdate::cachedReleasePath() const
{
    return QDir(m_setup.cacheDir).filePath(QStringLiteral("releases/app-update.json"));
}

QString AppUpdate::lastCheckPath() const
{
    return QDir(m_setup.stateDir).filePath(QStringLiteral("app-update.toml"));
}

void AppUpdate::setState(State state)
{
    m_state = state;
    emit changed();
}

void AppUpdate::fail(const QString &error, bool quiet)
{
    if (m_download) {
        m_download->deleteLater();
        m_download = nullptr;
    }
    m_progress = -1;
    if (quiet) {
        qCInfo(lcAppUpdate).noquote() << error;
        m_error.clear();
        setState(State::Idle);
        return;
    }
    m_error = error;
    setState(State::Failed);
}

void AppUpdate::check(bool quiet, qint64 cacheMaxAgeSeconds)
{
    if (!m_available || m_state == State::Checking || m_state == State::Downloading || m_state == State::Ready)
        return;
    m_error.clear();
    m_notice.clear();
    const quint64 serial = ++m_serial;

    // Only the answer from the real API is cached.
    const ReleaseFetcher::Request request{.source = *ReleaseSources::parse(ReleaseProject),
                                          .url = m_releaseUrl,
                                          .cacheFile = m_releaseUrl.isEmpty() ? cachedReleasePath() : QString(),
                                          .useCache = true,
                                          .cacheMaxAgeSeconds = cacheMaxAgeSeconds >= 0 ? cacheMaxAgeSeconds : quiet ? 3600 : 0,
                                          .timeoutMs = m_transferTimeoutMs};
    setState(State::Checking);
    m_reply = ReleaseFetcher::fetch(request, this, [this, request, serial, quiet](const ReleaseFetcher::Answer &answer) {
        gotRelease(serial, request, answer, quiet);
    });
}

void AppUpdate::gotRelease(quint64 serial, const ReleaseFetcher::Request &request, const ReleaseFetcher::Answer &answer,
                           bool quiet)
{
    if (serial != m_serial || m_state != State::Checking)
        return;
    QString reason;
    const auto release = ReleaseFetcher::read(request, answer, &reason);
    if (!release) {
        fail(tr("Couldn't check for a newer Lattis: %1").arg(reason), quiet);
        return;
    }
    if (!answer.fromCache)
        saveLastCheck();

    m_release = *release;
    m_version = plainVersion(release->tag);
    const ReleaseAsset *asset = ReleaseSources::pickAsset(*release, AssetPattern);
    m_asset = asset ? *asset : ReleaseAsset();
    m_hasUpdate = Versions::newer(release->tag, currentVersion());
    if (m_hasUpdate && !asset) {
        m_hasUpdate = false;
        fail(tr("Lattis %1 has no AppImage in its release").arg(m_version), quiet);
        return;
    }
    setState(State::Idle);
}

void AppUpdate::update()
{
    if (!m_available || !m_hasUpdate || (m_state != State::Idle && m_state != State::Failed))
        return;
    m_error.clear();
    if (!m_blocker.isEmpty()) {
        fail(m_blocker);
        return;
    }
    // The file is run, so one without a checksum is refused.
    if (m_asset.sha256.isEmpty()) {
        fail(AppImageInstall::noChecksumText());
        return;
    }
    const quint64 serial = ++m_serial;
    const QFileInfo target(m_setup.appImage);
    auto *transfer = new AppImageDownload(Http::manager(), m_asset, {}, target.absolutePath(), this);
    m_download = transfer;
    // The same path keeps every menu entry, the autostart entry and the Steam shortcut that point at the file working.
    transfer->setTargetName(target.fileName());
    // Replacing the running file is safe: the mounted image holds the old one open.
    transfer->setReplace(true);
    transfer->setRelaxed(m_relaxed);
    if (m_paceBytes > 0)
        transfer->setPace(m_paceBytes, m_paceTickMs);
    connect(transfer, &AppImageDownload::progress, this, [this, serial](qint64 done, qint64 total) {
        if (serial == m_serial && AppImageInstall::takeProgress(done, total, &m_progress))
            emit changed();
    });
    connect(transfer, &AppImageDownload::finished, this,
            [this, serial](const AppImageDownload::Result &result) { downloadFinished(serial, result); });
    m_progress = -1;
    setState(State::Downloading);
    transfer->start();
}

void AppUpdate::downloadFinished(quint64 serial, const AppImageDownload::Result &result)
{
    if (m_download) {
        m_download->deleteLater();
        m_download = nullptr;
    }
    if (serial != m_serial || m_state != State::Downloading)
        return;
    m_progress = -1;
    if (result.cancelled) {
        setState(State::Idle);
        return;
    }
    if (!result.ok) {
        fail(result.error);
        return;
    }
    m_notice.clear();
    if (!result.replaced.isEmpty()) {
        m_notice = AppImageInstall::trashOld(result.replaced, true, m_setup.trash);
        if (!m_notice.isEmpty())
            qCWarning(lcAppUpdate).noquote() << m_notice;
    }
    saveUpdated();
    setState(State::Ready);
}

void AppUpdate::cancel()
{
    switch (m_state) {
    case State::Checking:
        ++m_serial;
        if (m_reply) {
            m_reply->disconnect(this);
            m_reply->abort();
        }
        setState(State::Idle);
        break;
    case State::Downloading:
        if (m_download)
            m_download->cancel();
        break;
    case State::Failed:
        m_error.clear();
        setState(State::Idle);
        break;
    default:
        break;
    }
}

void AppUpdate::skip()
{
    if (!m_hasUpdate || !m_setup.setSkippedVersion)
        return;
    m_setup.setSkippedVersion(m_version);
    emit changed();
}

void AppUpdate::unskip()
{
    if (!m_setup.setSkippedVersion || !m_setup.skippedVersion || m_setup.skippedVersion().isEmpty())
        return;
    m_setup.setSkippedVersion(QString());
    emit changed();
}

void AppUpdate::restart()
{
    if (m_state != State::Ready || !m_setup.restart || !runningGame().isEmpty())
        return;
    QString problem;
    if (!m_setup.restart(&problem)) {
        m_error = tr("Couldn't start Lattis again: %1").arg(problem);
        emit changed();
    }
}

QString AppUpdate::updatedPath() const
{
    return QDir(m_setup.stateDir).filePath(QStringLiteral("app-updated.toml"));
}

QString AppUpdate::notesPath() const
{
    return QDir(m_setup.cacheDir).filePath(QStringLiteral("update-notes.md"));
}

// The marker waits for the start that runs the new version; after "Later" the old one still runs and leaves it.
void AppUpdate::saveUpdated()
{
    QDir().mkpath(m_setup.stateDir);
    QDir().mkpath(m_setup.cacheDir);
    writeAtomically(notesPath(), m_release.notes.toUtf8());
    Problems::saved(QStringLiteral("install"), updatedPath(),
                    writeAtomically(updatedPath(), QStringLiteral("version = \"%1\"\n").arg(m_version).toUtf8()));
}

void AppUpdate::loadWhatsNew()
{
    m_whatsNewVersion.clear();
    m_whatsNewNotes.clear();
    QFile file(updatedPath());
    if (!file.open(QIODevice::ReadOnly))
        return;
    QString version;
    try {
        const toml::table table = toml::parse(std::string_view(file.readAll().constData()));
        if (const auto *text = table["version"].as_string())
            version = toQString(text->get());
    } catch (const toml::parse_error &) {
    }
    file.close();
    const QString current = currentVersion();
    if (!version.isEmpty() && Versions::newer(version, current))
        return;
    if (version.isEmpty() || Versions::newer(current, version)) {
        QFile::remove(updatedPath());
        return;
    }
    m_whatsNewVersion = version;
    QFile notes(notesPath());
    if (notes.open(QIODevice::ReadOnly))
        m_whatsNewNotes = QString::fromUtf8(notes.readAll());
}

// GitHub links a bare commit hash to the commit and shows seven characters of it, in code.
static QString withCommitLinks(const QString &markdown, const QString &releaseUrl)
{
    static const QRegularExpression repoPattern(QStringLiteral("^(https://github\\.com/[^/]+/[^/]+)/releases"));
    const QRegularExpressionMatch repo = repoPattern.match(releaseUrl);
    if (!repo.hasMatch())
        return markdown;
    static const QRegularExpression hash(
        QStringLiteral("(?<![\\w/`\\[(.-])(?=[0-9a-f]*\\d)(?=[0-9a-f]*[a-f])[0-9a-f]{7,40}(?![\\w`\\]\\)-])"));
    QString out;
    qsizetype last = 0;
    for (auto it = hash.globalMatch(markdown); it.hasNext();) {
        const QRegularExpressionMatch match = it.next();
        out += markdown.mid(last, match.capturedStart() - last);
        out += QStringLiteral("[`%1`](%2/commit/%3)").arg(match.captured().left(7), repo.captured(1), match.captured());
        last = match.capturedEnd();
    }
    return out + markdown.mid(last);
}

QVariantList AppUpdate::notesBlocks(const QString &markdown, const QVariantMap &style)
{
    const auto color = [&style](const char *key) { return style.value(QLatin1String(key)).value<QColor>(); };
    const QColor linkColor = color("link");
    const QColor quoteText = color("quoteText");
    const int lineHeight = style.value(QStringLiteral("lineHeight"), 150).toInt();

    QTextDocument doc;
    doc.setMarkdown(withCommitLinks(markdown, style.value(QStringLiteral("repo")).toString()));
    for (QTextFrame *frame : doc.rootFrame()->childFrames()) {
        auto *table = qobject_cast<QTextTable *>(frame);
        if (!table)
            continue;
        // A row with fewer cells than the header comes out of Qt's parser with its last cell stretched.
        for (int row = 0; row < table->rows(); ++row)
            for (int column = 0; column < table->columns(); ++column)
                if (table->cellAt(row, column).columnSpan() > 1)
                    table->splitCell(row, column, 1, 1);
    }

    QTextCharFormat linkFormat;
    linkFormat.setForeground(linkColor);
    QTextCharFormat quoteFormat;
    quoteFormat.setForeground(quoteText);
    for (QTextBlock block = doc.begin(); block.isValid(); block = block.next()) {
        const bool codeBlock = block.blockFormat().nonBreakableLines();
        // Collected first: reformatting merges the fragments being walked.
        QList<std::pair<int, int>> links;
        QList<std::pair<int, int>> images;
        QList<std::pair<int, int>> code;
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (fragment.charFormat().isAnchor())
                links.append({fragment.position(), fragment.length()});
            if (fragment.charFormat().isImageFormat())
                images.append({fragment.position(), fragment.length()});
            if (!codeBlock && fragment.charFormat().fontFixedPitch())
                code.append({fragment.position(), fragment.length()});
        }
        const auto merge = [&doc](const QList<std::pair<int, int>> &spans, const QTextCharFormat &format) {
            for (const auto &[position, length] : spans) {
                QTextCursor cursor(&doc);
                cursor.setPosition(position);
                cursor.setPosition(position + length, QTextCursor::KeepAnchor);
                cursor.mergeCharFormat(format);
            }
        };
        merge(links, linkFormat);
        for (const auto &[position, length] : images) {
            QTextCursor image(&doc);
            image.setPosition(position);
            image.setPosition(position + length, QTextCursor::KeepAnchor);
            QTextImageFormat format;
            format.setMaximumWidth(QTextLength(QTextLength::PercentageLength, 100));
            // The anchor is what makes a click reach QML. A picture that is already a link keeps it.
            const QTextImageFormat current = image.charFormat().toImageFormat();
            if (!current.isAnchor()) {
                format.setAnchor(true);
                format.setAnchorHref(QStringLiteral("lattis-image:") + current.name());
            }
            image.mergeCharFormat(format);
        }
        // Rich text has no padding, so a no-break space inside each end of the chip stands in for it. Backwards,
        // so the positions still to come stay valid.
        for (qsizetype i = code.size() - 1; i >= 0; --i) {
            const auto [position, length] = code.at(i);
            if (i > 0 && code.at(i - 1).first + code.at(i - 1).second == position)
                continue;
            qsizetype end = position + length;
            for (qsizetype j = i; j + 1 < code.size() && code.at(j + 1).first == end; ++j)
                end += code.at(j + 1).second;
            const QChar space(0x00a0);
            QTextCursor probe(&doc);
            probe.setPosition(position + 1);
            // The padding is no part of the text a link underlines.
            QTextCharFormat padding = probe.charFormat();
            padding.setFontUnderline(false);
            padding.setAnchor(false);
            padding.setAnchorHref(QString());
            QTextCursor chip(&doc);
            chip.setPosition(end);
            chip.insertText(space, padding);
            chip.setPosition(position);
            chip.insertText(space, padding);
        }

        QTextBlockFormat format = block.blockFormat();
        const int heading = format.headingLevel();
        QTextCursor cursor(block);
        const bool inTable = cursor.currentTable() != nullptr;
        if (heading > 0) {
            format.setTopMargin(heading <= 2 ? 0 : 8);
            format.setBottomMargin(heading <= 2 ? 8 : 12);
            format.setLineHeight(125, QTextBlockFormat::ProportionalHeight);
        } else if (block.textList()) {
            format.setTopMargin(0);
            format.setBottomMargin(4);
            format.setLineHeight(lineHeight, QTextBlockFormat::ProportionalHeight);
        } else {
            format.setTopMargin(0);
            format.setBottomMargin(inTable || codeBlock ? 0 : 16);
            format.setLineHeight(lineHeight, QTextBlockFormat::ProportionalHeight);
        }
        const int quote = format.intProperty(QTextFormat::BlockQuoteLevel);
        if (quote > 0) {
            format.setLeftMargin(16 * quote);
            QTextCursor whole(block);
            whole.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            whole.mergeCharFormat(quoteFormat);
        }
        cursor.setBlockFormat(format);
    }

    // Text.RichText can't pad or round a table or a code block, so those come out as their own parts for QML to draw.
    static const QRegularExpression bodyStyle(QStringLiteral("<body style=\"[^\"]*\">"));
    const auto htmlOf = [&doc](int from, int to) -> QVariantMap {
        QTextCursor range(&doc);
        range.setPosition(from);
        range.setPosition(to, QTextCursor::KeepAnchor);
        // A fragment's own toHtml leaves the paragraph spacing out; a document made from it keeps it.
        QTextDocument piece;
        QTextCursor(&piece).insertFragment(QTextDocumentFragment(range));
        // ...except the first paragraph, which takes the empty document's format.
        // A list's first item comes with an empty item before it, which is dropped.
        const QTextBlock original = doc.findBlock(from);
        if (original.textList() && piece.blockCount() > 1 && piece.begin().text().isEmpty()) {
            QTextCursor first(piece.begin());
            first.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
            first.removeSelectedText();
        } else if (!original.textList()) {
            QTextCursor(piece.begin()).setBlockFormat(original.blockFormat());
        }
        // Where the code chips are in the text, for QML to draw them rounded behind it.
        QVariantList chips;
        for (QTextBlock block = piece.begin(); block.isValid(); block = block.next()) {
            int start = -1;
            int end = -1;
            const auto close = [&] {
                if (start >= 0)
                    chips.append(QVariant(QVariantList{start, end}));
                start = -1;
            };
            for (auto it = block.begin(); !it.atEnd(); ++it) {
                const QTextFragment fragment = it.fragment();
                if (!fragment.charFormat().fontFixedPitch()) {
                    close();
                } else if (start >= 0 && fragment.position() == end) {
                    end = fragment.position() + fragment.length();
                } else {
                    close();
                    start = fragment.position();
                    end = start + fragment.length();
                }
            }
            close();
        }
        return {{QStringLiteral("html"), piece.toHtml().replace(bodyStyle, QStringLiteral("<body>"))},
                {QStringLiteral("chips"), chips}};
    };
    QVariantList parts;
    int textFrom = -1;
    int textTo = 0;
    QStringList codeLines;
    bool inCode = false;
    const auto flush = [&] {
        if (textFrom >= 0) {
            QVariantMap text = htmlOf(textFrom, textTo);
            text.insert(QStringLiteral("type"), QStringLiteral("html"));
            parts.append(text);
        }
        textFrom = -1;
        if (inCode)
            parts.append(QVariantMap{{QStringLiteral("type"), QStringLiteral("code")},
                                     {QStringLiteral("text"), codeLines.join(QLatin1Char('\n'))}});
        codeLines.clear();
        inCode = false;
    };
    for (auto it = doc.rootFrame()->begin(); !it.atEnd(); ++it) {
        if (auto *table = qobject_cast<QTextTable *>(it.currentFrame())) {
            flush();
            QVariantList rows;
            for (int row = 0; row < table->rows(); ++row) {
                QVariantList cells;
                for (int column = 0; column < table->columns(); ++column) {
                    const QTextTableCell cell = table->cellAt(row, column);
                    cells.append(htmlOf(cell.firstCursorPosition().position(), cell.lastCursorPosition().position()));
                }
                rows.append(QVariant(cells));
            }
            parts.append(QVariantMap{{QStringLiteral("type"), QStringLiteral("table")}, {QStringLiteral("rows"), rows}});
            continue;
        }
        const QTextBlock block = it.currentBlock();
        if (!block.isValid())
            continue;
        // Qt leaves an empty paragraph after a table.
        if (block.length() <= 1 && !block.blockFormat().nonBreakableLines())
            continue;
        // Rich text lays a picture out at the height it has before it is fitted to the width, which leaves a
        // gap under it, so a paragraph that is only a picture is drawn by QML.
        if (!block.textList() && !block.blockFormat().nonBreakableLines()) {
            auto fragment = block.begin();
            if (!fragment.atEnd() && fragment.fragment().charFormat().isImageFormat()) {
                const QTextImageFormat image = fragment.fragment().charFormat().toImageFormat();
                if ((++fragment).atEnd()) {
                    flush();
                    parts.append(QVariantMap{{QStringLiteral("type"), QStringLiteral("image")},
                                             {QStringLiteral("source"), image.name()},
                                             {QStringLiteral("link"), image.anchorHref()},
                                             {QStringLiteral("alt"), image.property(QTextFormat::ImageAltText).toString()}});
                    continue;
                }
            }
        }
        const int level = block.blockFormat().headingLevel();
        if (level >= 1 && level <= 2) {
            flush();
            QVariantMap heading = htmlOf(block.position(), block.position() + block.length() - 1);
            heading.insert(QStringLiteral("type"), QStringLiteral("html"));
            heading.insert(QStringLiteral("rule"), true);
            parts.append(heading);
            continue;
        }
        if (block.blockFormat().nonBreakableLines()) {
            if (textFrom >= 0)
                flush();
            inCode = true;
            codeLines.append(block.text());
            continue;
        }
        if (inCode)
            flush();
        if (textFrom < 0)
            textFrom = block.position();
        textTo = block.position() + block.length() - 1;
    }
    flush();
    return parts;
}

void AppUpdate::dismissWhatsNew()
{
    if (m_whatsNewVersion.isEmpty())
        return;
    QFile::remove(updatedPath());
    m_whatsNewVersion.clear();
    emit changed();
}

void AppUpdate::saveLastCheck()
{
    QDir().mkpath(m_setup.stateDir);
    const QString now = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    Problems::saved(QStringLiteral("install"), lastCheckPath(),
                    writeAtomically(lastCheckPath(), QStringLiteral("last_check = \"%1\"\n").arg(now).toUtf8()));
}

void AppUpdate::startDailyCheck(int delayMs)
{
    if (m_available)
        m_daily.start(delayMs);
}

void AppUpdate::dailyCheck()
{
    qint64 wait = DaySeconds;
    if (m_setup.autoCheck && m_setup.autoCheck()) {
        QDateTime last;
        QFile file(lastCheckPath());
        if (file.open(QIODevice::ReadOnly)) {
            try {
                const toml::table table = toml::parse(std::string_view(file.readAll().constData()));
                if (const auto *text = table["last_check"].as_string())
                    last = QDateTime::fromString(toQString(text->get()), Qt::ISODate);
            } catch (const toml::parse_error &) {
            }
        }
        const qint64 age = last.isValid() ? last.secsTo(QDateTime::currentDateTimeUtc()) : DaySeconds;
        // Only the time of the last check is kept, so a start inside the day still has to learn what that check found.
        if (age >= DaySeconds) {
            check(true);
        } else {
            check(true, DaySeconds);
            wait = DaySeconds - age;
        }
    }
    m_daily.start(int(qMin<qint64>(wait, DaySeconds) * 1000));
}
