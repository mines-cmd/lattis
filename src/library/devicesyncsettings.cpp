#include "devicesyncsettings.h"

#include "apppaths.h"
#include "dateformat.h"
#include "devicesync.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJSEngine>

#include <algorithm>

namespace {
DeviceSyncSettings *s_instance = nullptr;
}

DeviceSyncSettings *DeviceSyncSettings::instance()
{
    if (!s_instance) {
        s_instance = new DeviceSyncSettings(QCoreApplication::instance());
        QJSEngine::setObjectOwnership(s_instance, QJSEngine::CppOwnership);
    }
    return s_instance;
}

DeviceSyncSettings::DeviceSyncSettings(QObject *parent)
    : QObject(parent)
{
    refresh();
}

QString DeviceSyncSettings::settingsFile()
{
    return AppPaths::dataDir() + QStringLiteral("/settings.toml");
}

QString DeviceSyncSettings::defaultName() const
{
    return DeviceSync::defaultName();
}

void DeviceSyncSettings::refresh()
{
    QFile file(settingsFile());
    const QByteArray bytes = file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    const SyncSettings settings = parseSyncSettings(bytes, QStringLiteral("settings.toml"), QDir::homePath()).value;
    m_enabled = settings.enabled;
    m_folder = settings.folder;
    m_name = settings.deviceName;
    m_devices.clear();
    m_duplicates.clear();

    const DeviceSync::Context sync = DeviceSync::context(AppPaths::dataDir(), AppPaths::stateDir());
    if (sync.on()) {
        QList<DeviceSync::Device> others = DeviceSync::readDevices(sync.folder, sync.ownId, nullptr);
        QList<DeviceSync::Device> all = others;
        all.append({sync.ownId, sync.ownName, {}});
        const QMap<QString, QString> names = DeviceSync::displayNames(all);
        QMap<QString, int> count;
        for (const DeviceSync::Device &device : std::as_const(all))
            ++count[device.name];
        for (auto it = count.cbegin(); it != count.cend(); ++it) {
            if (it.value() > 1)
                m_duplicates.append(it.key());
        }
        std::sort(others.begin(), others.end(), [&](const DeviceSync::Device &a, const DeviceSync::Device &b) {
            return QString::compare(names.value(a.id), names.value(b.id), Qt::CaseInsensitive) < 0;
        });
        for (const DeviceSync::Device &device : std::as_const(others)) {
            m_devices.append(QVariantMap{
                {QStringLiteral("name"), names.value(device.id)},
                {QStringLiteral("updated"),
                 device.written.isValid() ? DateFormat::shortDate(device.written.toLocalTime().date()) : QString()},
                {QStringLiteral("duplicate"), count.value(device.name) > 1}});
        }
    }
    emit changed();
}

void DeviceSyncSettings::announce()
{
    const DeviceSync::Context sync = DeviceSync::context(AppPaths::dataDir(), AppPaths::stateDir());
    if (sync.on())
        DeviceSync::writeDevice(sync.folder, sync.ownId, sync.ownName);
}

QString DeviceSyncSettings::setEnabled(bool enabled)
{
    const QString error = DeviceSync::saveEnabled(settingsFile(), enabled);
    if (error.isEmpty())
        announce();
    refresh();
    return error;
}

QString DeviceSyncSettings::setFolder(const QString &folder)
{
    const QString error = DeviceSync::saveFolder(settingsFile(), folder, QDateTime::currentDateTime());
    if (error.isEmpty())
        announce();
    refresh();
    return error;
}

QString DeviceSyncSettings::setDeviceName(const QString &name)
{
    const QString error = DeviceSync::saveDeviceName(settingsFile(), name);
    if (error.isEmpty())
        announce();
    refresh();
    return error;
}
