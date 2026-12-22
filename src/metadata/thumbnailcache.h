#pragma once

#include "metadatahttp.h"

#include <QAbstractNetworkCache>
#include <QMutex>
#include <QMutexLocker>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QQmlNetworkAccessManagerFactory>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>

// The images of installed games, which ThumbnailCache keeps in a cache of its own so the rest can't evict them.
// Set from the GUI thread, read from the image loader's.
class ThumbnailKeep
{
public:
    static void set(QSet<QString> urls, QSet<qint64> steamApps)
    {
        QMutexLocker lock(&mutex());
        urlSet() = std::move(urls);
        appSet() = std::move(steamApps);
    }

    static bool contains(const QUrl &url)
    {
        QMutexLocker lock(&mutex());
        if (urlSet().contains(url.toString()))
            return true;
        // Steam's own art and achievement icons sit under /apps/<appid>/ on its CDN hosts.
        if (!url.host().endsWith(QLatin1String("steamstatic.com")))
            return false;
        // Achievement icons are a few kilobytes each: kept for every game, since the big art in the
        // other cache evicts them once it is full and refetching a game's icons at once draws 503s.
        if (url.path().contains(QLatin1String("/community_assets/images/apps/"))
            || url.path().contains(QLatin1String("/steamcommunity/public/images/apps/")))
            return true;
        static const QRegularExpression app(QStringLiteral("/apps/(\\d+)/"));
        const QRegularExpressionMatch m = app.match(url.path());
        return m.hasMatch() && appSet().contains(m.captured(1).toLongLong());
    }

private:
    static QMutex &mutex() { static QMutex m; return m; }
    static QSet<QString> &urlSet() { static QSet<QString> s; return s; }
    static QSet<qint64> &appSet() { static QSet<qint64> s; return s; }
};

// Two disk caches behind one: installed games' images go to `kept`, everything else to `other`. A lookup
// checks both, so an image cached before its game was installed is still found.
class PriorityDiskCache : public QAbstractNetworkCache
{
public:
    PriorityDiskCache(const QString &dir, QObject *parent) : QAbstractNetworkCache(parent)
    {
        // A sibling folder: a cache expires everything under its own.
        m_kept.setCacheDirectory(dir + QStringLiteral("-installed"));
        m_kept.setMaximumCacheSize(300 * 1024 * 1024);
        m_other.setCacheDirectory(dir);
        m_other.setMaximumCacheSize(200 * 1024 * 1024);
    }

    qint64 cacheSize() const override { return m_kept.cacheSize() + m_other.cacheSize(); }

    QIODevice *prepare(const QNetworkCacheMetaData &metaData) override
    {
        if (!ThumbnailKeep::contains(metaData.url()))
            return m_other.prepare(metaData);
        QIODevice *device = m_kept.prepare(metaData);
        if (device)
            m_keptDevices.insert(device);
        return device;
    }

    void insert(QIODevice *device) override
    {
        // Only the cache that made the device knows it.
        if (m_keptDevices.remove(device))
            m_kept.insert(device);
        else
            m_other.insert(device);
    }

    QNetworkCacheMetaData metaData(const QUrl &url) override
    {
        const QNetworkCacheMetaData kept = m_kept.metaData(url);
        return kept.isValid() ? kept : m_other.metaData(url);
    }

    void updateMetaData(const QNetworkCacheMetaData &metaData) override
    {
        (m_kept.metaData(metaData.url()).isValid() ? m_kept : m_other).updateMetaData(metaData);
    }

    QIODevice *data(const QUrl &url) override
    {
        if (QIODevice *kept = m_kept.data(url))
            return kept;
        return m_other.data(url);
    }

    bool remove(const QUrl &url) override
    {
        const bool kept = m_kept.remove(url);
        return m_other.remove(url) || kept;
    }

    void clear() override
    {
        m_kept.clear();
        m_other.clear();
    }

private:
    QNetworkDiskCache m_kept;
    QNetworkDiskCache m_other;
    QSet<QIODevice *> m_keptDevices;
};

// See docs/code/metadata.md.
class ThumbnailCache : public QQmlNetworkAccessManagerFactory
{
public:
    explicit ThumbnailCache(const QString &cacheDir) : m_dir(cacheDir + QStringLiteral("/thumbnails")) {}

    QNetworkAccessManager *create(QObject *parent) override
    {
        qCDebug(lcMetadata) << "thumbnail network manager created";
        auto *network = new QNetworkAccessManager(parent);
        network->setCache(new PriorityDiskCache(m_dir, network));
        return network;
    }

private:
    const QString m_dir;
};
