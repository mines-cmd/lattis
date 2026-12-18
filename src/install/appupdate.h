#pragma once

#include "appimageinstall.h"
#include "releasefetcher.h"

#include <QColor>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QtQmlIntegration>

#include <functional>

class QJSEngine;
class QNetworkReply;
class QQmlEngine;

// See docs/code/install.md.

namespace AppUpdates {
// Why the running AppImage can't be replaced from inside the app (empty: it can). `applicationsDir` is the folder of
// the menu entries (~/.local/share/applications).
QString replaceBlocker(const QString &appImage, const QString &applicationsDir);

// The name of the manager (Gear Lever, AppImageLauncher) that keeps a menu entry for `appImage`, or "".
QString managedBy(const QString &appImage, const QString &applicationsDir);
}

class AppUpdate : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // The feature exists in this run: a release AppImage (or the fixture hooks).
    Q_PROPERTY(bool available READ available CONSTANT)
    // "idle", "checking", "downloading", "ready" or "failed".
    Q_PROPERTY(QString state READ state NOTIFY changed)
    // The newest release's version ("1.2") once known and newer than this one, else "".
    Q_PROPERTY(QString latestVersion READ latestVersion NOTIFY changed)
    Q_PROPERTY(bool hasUpdate READ hasUpdate NOTIFY changed)
    // The newer version is the one the user skipped.
    Q_PROPERTY(bool skipped READ skipped NOTIFY changed)
    // Worth showing in the menu and on the logo: a newer version the user hasn't skipped.
    Q_PROPERTY(bool notify READ notify NOTIFY changed)
    // The newer release lists no checksum for its AppImage, so Update would refuse it; the dialog says so up front.
    Q_PROPERTY(bool noChecksum READ noChecksum NOTIFY changed)
    Q_PROPERTY(qint64 size READ size NOTIFY changed)
    Q_PROPERTY(QString notes READ notes NOTIFY changed)
    Q_PROPERTY(double progress READ progress NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    // Said with the ready card: the old build the trash refused, and where it is.
    Q_PROPERTY(QString notice READ notice NOTIFY changed)
    // The running file can be replaced; false: open releasePage instead.
    Q_PROPERTY(bool canReplace READ canReplace NOTIFY changed)
    Q_PROPERTY(QString replaceBlocker READ replaceBlocker NOTIFY changed)
    Q_PROPERTY(QUrl releasePage READ releasePage NOTIFY changed)
    // Only a release build's version has a tag; other builds get the list of releases.
    Q_PROPERTY(QUrl installedReleasePage READ installedReleasePage CONSTANT)
    // The title of the game that keeps Restart from running, or "".
    Q_PROPERTY(QString runningGame READ runningGame NOTIFY changed)
    // The version this start follows an update made from the app to, and its notes; "" otherwise or once dismissed.
    Q_PROPERTY(QString whatsNewVersion READ whatsNewVersion NOTIFY changed)
    Q_PROPERTY(QString whatsNewNotes READ whatsNewNotes NOTIFY changed)

public:
    struct Setup
    {
        QString stateDir;
        QString cacheDir;
        // A release build (-DLATTIS_UPDATES=ON).
        bool enabled = false;
        // The running AppImage ($APPIMAGE); empty: not an AppImage.
        QString appImage;
        // The folder of the menu entries, where Gear Lever and AppImageLauncher leave theirs.
        QString applicationsDir;
        std::function<bool()> autoCheck;
        std::function<QString()> skippedVersion;
        std::function<void(const QString &version)> setSkippedVersion;
        std::function<bool(const QString &path, QString *error)> trash;
        // The title of a game that is running, or empty.
        std::function<QString()> runningGame;
        std::function<bool(QString *error)> restart;
    };
    static void setup(const Setup &setup) { s_setup = setup; }
    static AppUpdate *instance();
    static AppUpdate *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit AppUpdate(const Setup &setup, QObject *parent = nullptr);
    ~AppUpdate() override;

    bool available() const { return m_available; }
    QString state() const;
    QString latestVersion() const { return m_hasUpdate ? m_version : QString(); }
    bool hasUpdate() const { return m_hasUpdate; }
    bool skipped() const;
    bool notify() const { return m_hasUpdate && !skipped(); }
    bool noChecksum() const { return m_hasUpdate && m_asset.sha256.isEmpty(); }
    qint64 size() const { return m_asset.size; }
    QString notes() const { return m_release.notes; }
    double progress() const { return m_progress; }
    QString error() const { return m_error; }
    QString notice() const { return m_notice; }
    bool canReplace() const { return m_available && m_blocker.isEmpty(); }
    QString replaceBlocker() const { return m_blocker; }
    QUrl releasePage() const;
    QUrl installedReleasePage() const;
    QString runningGame() const;
    QString whatsNewVersion() const { return m_whatsNewVersion; }
    QString whatsNewNotes() const { return m_whatsNewNotes; }

    // quiet: a failure is only logged (the daily check). A quiet check reuses an answer from the last hour (a manual one always asks), or from the last
    // cacheMaxAgeSeconds when that is given.
    Q_INVOKABLE void check(bool quiet = false, qint64 cacheMaxAgeSeconds = -1);
    Q_INVOKABLE void update();
    // Stops a download and deletes what it wrote; also clears a failure.
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void skip();
    // Takes the skip back, so the version it hid shows again.
    Q_INVOKABLE void unskip();
    Q_INVOKABLE void restart();
    Q_INVOKABLE void dismissWhatsNew();
    // Release notes split into parts a column of items can show: {type: "html", html, chips: [[start, end]]} for text (Qt's own
    // markdown rendering leaves no space after headings and list items, so the spacing is set here, and
    // Text.RichText ignores linkColor, so the HTML carries it), {type: "table", rows: [[{html, chips}]]} (the
    // first row is the header) and {type: "code", text}. style keys: link, codeBackground,
    // quoteText (colors), lineHeight (percent), repo (the release page: bare commit hashes link to its commits).
    Q_INVOKABLE static QVariantList notesBlocks(const QString &markdown, const QVariantMap &style);

    // The daily check: waits `delayMs`, checks when the last check is over a day old, and again a day after each.
    void startDailyCheck(int delayMs = 10000);

    // The running file was moved.
    void setAppImage(const QString &appImage);

    void setCurrentVersion(const QString &version);
    // http: and file: URLs, and a release answered from another address (tests, screenshots).
    void setReleaseUrl(const QUrl &url) { m_releaseUrl = url; }
    void setRelaxed(bool relaxed) { m_relaxed = relaxed; }
    void setPace(qint64 bytes, int tickMs);
    // How long the release request may stall (tests shorten it).
    void setTransferTimeout(int ms) { m_transferTimeoutMs = ms; }

signals:
    void changed();

private:
    enum class State { Idle, Checking, Downloading, Ready, Failed };

    void gotRelease(quint64 serial, const ReleaseFetcher::Request &request, const ReleaseFetcher::Answer &answer,
                    bool quiet);
    void downloadFinished(quint64 serial, const AppImageDownload::Result &result);
    void fail(const QString &error, bool quiet = false);
    void setState(State state);
    void saveLastCheck();
    QString cachedReleasePath() const;
    QString currentVersion() const;
    QString lastCheckPath() const;
    void dailyCheck();
    void saveUpdated();
    void loadWhatsNew();
    QString updatedPath() const;
    QString notesPath() const;

    static Setup s_setup;
    Setup m_setup;
    bool m_available = false;
    QString m_blocker;
    QUrl m_releaseUrl;
    QString m_currentVersion;
    bool m_relaxed = false;
    qint64 m_paceBytes = 0;
    int m_paceTickMs = 0;
    int m_transferTimeoutMs = 15000;

    State m_state = State::Idle;
    double m_progress = -1;
    QString m_error;
    QString m_notice;
    quint64 m_serial = 0;
    Release m_release;
    ReleaseAsset m_asset;
    QString m_version;
    bool m_hasUpdate = false;
    QPointer<QNetworkReply> m_reply;
    QPointer<AppImageDownload> m_download;
    QTimer m_daily;
    QString m_whatsNewVersion;
    QString m_whatsNewNotes;
};
