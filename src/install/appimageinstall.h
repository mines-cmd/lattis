#pragma once

#include "http.h"
#include "releasesource.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFutureWatcher>
#include <QObject>
#include <QPointer>
#include <QTimer>

#include <atomic>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

// See docs/code/install.md.

namespace AppImageInstall {
// What the card and the dialog say when a release lists no checksum.
QString noChecksumText();
QString targetFolder(const QStringList &applicationsDirs, const QString &home);
bool isArchive(const QString &fileName);
bool takeProgress(qint64 done, qint64 total, double *shown);

// Where an update moves the file it replaces: `.<name>.replaced/<name>`, or the first of `<name>.2`, `<name>.3`…
// in that folder that is free. Never a path that exists.
QString asidePath(const QString &folder, const QString &name);

// Trashes the file an update replaced (`replaced` is Result::replaced, `old` the file otherwise) and removes its aside
// folder. Returns what to tell the user when the trash refuses, naming the folder the old file stays in; empty when done.
QString trashOld(const QString &old, bool aside, const std::function<bool(const QString &, QString *)> &trash);

struct Extracted
{
    QString name;
    QString error;
};
Extracted extractOne(const QString &archivePath, const QString &inside, const QString &folder,
                     const std::atomic_bool *cancel);
}

class AppImageDownload : public QObject
{
    Q_OBJECT

public:
    enum class Stage { Downloading, Extracting, Installing };

    struct Result
    {
        bool ok = false;
        bool cancelled = false;
        QString path;
        QString error;
        QString sha256;
        // The file that had the target's name, moved aside to be trashed; empty when nothing was replaced.
        QString replaced;
    };

    AppImageDownload(QNetworkAccessManager *network, const ReleaseAsset &asset, const QString &inside,
                     const QString &folder, QObject *parent = nullptr);
    ~AppImageDownload() override;

    // http: and file: URLs are allowed too (tests and the install fixtures).
    void setRelaxed(bool relaxed) { m_relaxed = relaxed; }
    // On by default: an asset that lists no sha256 is refused. Only the user's explicit "Install anyway" turns it off.
    void setRequireChecksum(bool require) { m_requireChecksum = require; }
    // An update: a file with the target's name is moved aside instead of refusing the install.
    void setReplace(bool replace) { m_replace = replace; }
    // Installs under this name instead of the asset's (an update keeps the running file's path).
    void setTargetName(const QString &name) { m_targetName = name; }
    // Ends after the checks with the downloaded file itself (Result::path, still the partial file), for the caller to unpack.
    void setDownloadOnly(bool only) { m_downloadOnly = only; }
    // Reads this many bytes every tick instead of all that has arrived (so a screenshot can catch the progress).
    void setPace(qint64 bytes, int tickMs);
    // How long the download may stall (tests shorten it).
    void setTransferTimeout(int ms) { m_transferTimeoutMs = ms; }
    // The most a download may be (tests lower it).
    void setMaxBytes(qint64 bytes) { m_maxBytes = bytes; }

    void start();
    void cancel();
    Stage stage() const { return m_stage; }

signals:
    void progress(qint64 done, qint64 total);
    void stageChanged();
    void finished(const AppImageDownload::Result &result);

private:
    void drain();
    void replyFinished();
    void downloaded();
    void extracted();
    void install(const QString &partial, const QString &name);
    void end(const Result &result);
    void fail(const QString &error);
    Http::Policy policy() const;
    QString partialPath(const QString &name) const;

    QNetworkAccessManager *m_network;
    ReleaseAsset m_asset;
    QString m_inside;
    QString m_folder;
    QString m_targetName;
    bool m_relaxed = false;
    bool m_requireChecksum = true;
    bool m_replace = false;
    bool m_downloadOnly = false;
    int m_transferTimeoutMs = 30000;
    qint64 m_maxBytes = qint64(2) * 1024 * 1024 * 1024;
    qint64 m_paceBytes = 0;
    QTimer m_paceTimer;

    QPointer<QNetworkReply> m_reply;
    QFile m_file;
    QCryptographicHash m_hash{QCryptographicHash::Sha256};
    qint64 m_done = 0;
    bool m_replyDone = false;
    bool m_cancelled = false;
    bool m_ended = false;
    Stage m_stage = Stage::Downloading;

    std::atomic_bool m_cancelExtract = false;
    QFutureWatcher<AppImageInstall::Extracted> m_extract;
};

Q_DECLARE_METATYPE(AppImageDownload::Result)
