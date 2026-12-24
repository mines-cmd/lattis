#pragma once

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>
#include <QtQmlIntegration>

class QQmlEngine;
class QJSEngine;

// See docs/code/library.md.
class DeviceSyncSettings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(bool enabled READ enabled NOTIFY changed)
    Q_PROPERTY(QString folder READ folder NOTIFY changed)
    Q_PROPERTY(QString deviceName READ deviceName NOTIFY changed)
    Q_PROPERTY(QString defaultName READ defaultName CONSTANT)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY changed)
    Q_PROPERTY(QStringList duplicates READ duplicates NOTIFY changed)

public:
    static DeviceSyncSettings *instance();
    static DeviceSyncSettings *create(QQmlEngine *, QJSEngine *) { return instance(); }

    explicit DeviceSyncSettings(QObject *parent = nullptr);

    bool enabled() const { return m_enabled; }
    QString folder() const { return m_folder; }
    // As written; empty means the host name is used.
    QString deviceName() const { return m_name; }
    QString defaultName() const;
    // The other devices' folders: name (as shown), updated (a date, or empty), duplicate.
    QVariantList devices() const { return m_devices; }
    // The names more than one device has, this one included.
    QStringList duplicates() const { return m_duplicates; }

    // Reads settings.toml and the shared folder again (Settings calls it when the page is shown).
    Q_INVOKABLE void refresh();
    // All return an error, or nothing.
    Q_INVOKABLE QString setEnabled(bool enabled);
    Q_INVOKABLE QString setFolder(const QString &folder);
    Q_INVOKABLE QString setDeviceName(const QString &name);

signals:
    void changed();

private:
    static QString settingsFile();

    // Publishes this device's name once sync is on, so the others list it before a game is played.
    void announce();

    bool m_enabled = false;
    QString m_folder;
    QString m_name;
    QVariantList m_devices;
    QStringList m_duplicates;
};
