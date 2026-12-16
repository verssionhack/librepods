#include "BluetoothMonitor.h"
#include "logger.h"

#include <QDebug>
#include <QDBusObjectPath>
#include <QDBusMetaType>

BluetoothMonitor::BluetoothMonitor(QObject *parent)
    : QObject(parent), m_dbus(QDBusConnection::systemBus())
{
    // Register meta-types for D-Bus interaction
    qDBusRegisterMetaType<QDBusObjectPath>();
    qDBusRegisterMetaType<ManagedObjectList>();

    if (!m_dbus.isConnected())
    {
        LOG_WARN("Failed to connect to system D-Bus");
        return;
    }

    registerDBusService();
    checkAlreadyConnectedDevices(); // Check for already connected devices on startup
}

BluetoothMonitor::~BluetoothMonitor()
{
    m_dbus.disconnectFromBus(m_dbus.name());
}

void BluetoothMonitor::registerDBusService()
{
    // Match signals for PropertiesChanged on any BlueZ Device interface
    if (!m_dbus.connect("", "", "org.freedesktop.DBus.Properties", "PropertiesChanged",
                        this, SLOT(onPropertiesChanged(QString, QVariantMap, QStringList))))
    {
        LOG_WARN("Failed to connect to D-Bus PropertiesChanged signal");
    }
}

bool BluetoothMonitor::isAirPodsDevice(const QString &devicePath)
{
    QDBusInterface deviceInterface("org.bluez", devicePath, "org.freedesktop.DBus.Properties", m_dbus);

    // Get UUIDs to check if it's an AirPods device
    QDBusReply<QVariant> uuidsReply = deviceInterface.call("Get", "org.bluez.Device1", "UUIDs");
    if (!uuidsReply.isValid())
    {
        return false;
    }

    QStringList uuids = uuidsReply.value().toStringList();
    return uuids.contains("74ec2172-0bad-4d01-8f77-997b2be0722a");
}

QString BluetoothMonitor::getDeviceName(const QString &devicePath)
{
    QDBusInterface deviceInterface("org.bluez", devicePath, "org.freedesktop.DBus.Properties", m_dbus);
    QDBusReply<QVariant> nameReply = deviceInterface.call("Get", "org.bluez.Device1", "Name");
    if (nameReply.isValid())
    {
        return nameReply.value().toString();
    }
    return "Unknown";
}

std::optional<BluetoothMonitor::ConnectedAirPodsInfo> BluetoothMonitor::findConnectedAirPods()
{
    if (!m_dbus.isConnected())
        return std::nullopt;

    QDBusInterface objectManager("org.bluez", "/", "org.freedesktop.DBus.ObjectManager", m_dbus);
    QDBusMessage reply = objectManager.call("GetManagedObjects");

    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty())
    {
        return std::nullopt;
    }

    QVariant firstArg = reply.arguments().constFirst();
    QDBusArgument arg = firstArg.value<QDBusArgument>();
    ManagedObjectList managedObjects;
    arg >> managedObjects;

    for (auto it = managedObjects.constBegin(); it != managedObjects.constEnd(); ++it)
    {
        const QMap<QString, QVariantMap> &interfaces = it.value();
        if (!interfaces.contains("org.bluez.Device1"))
            continue;

        const QVariantMap &deviceProps = interfaces.value("org.bluez.Device1");
        if (!deviceProps.contains("UUIDs") || !deviceProps.contains("Connected") ||
            !deviceProps.contains("Address"))
        {
            continue;
        }

        const QStringList uuids = deviceProps["UUIDs"].toStringList();
        if (!uuids.contains("74ec2172-0bad-4d01-8f77-997b2be0722a"))
            continue;

        if (deviceProps["Connected"].toBool())
        {
            ConnectedAirPodsInfo info;
            info.macAddress = deviceProps["Address"].toString();
            info.name = deviceProps.value("Name", QStringLiteral("AirPods")).toString();
            info.servicesResolved = deviceProps.value("ServicesResolved", false).toBool();
            return info;
        }
    }

    return std::nullopt;
}

bool BluetoothMonitor::checkAlreadyConnectedDevices()
{
    if (auto info = findConnectedAirPods())
    {
        emit deviceConnected(info->macAddress, info->name);
        LOG_DEBUG("Found already connected AirPods: " << info->macAddress << " Name: " << info->name);
        return true;
    }
    return false;
}

QString BluetoothMonitor::findDevicePathByMac(const QString &macAddress)
{
    if (!m_dbus.isConnected() || macAddress.isEmpty())
        return QString();

    QDBusInterface objectManager("org.bluez", "/", "org.freedesktop.DBus.ObjectManager", m_dbus);
    QDBusMessage reply = objectManager.call("GetManagedObjects");
    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty())
        return QString();

    QVariant firstArg = reply.arguments().constFirst();
    QDBusArgument arg = firstArg.value<QDBusArgument>();
    ManagedObjectList managedObjects;
    arg >> managedObjects;

    for (auto it = managedObjects.constBegin(); it != managedObjects.constEnd(); ++it)
    {
        const QMap<QString, QVariantMap> &interfaces = it.value();
        if (!interfaces.contains("org.bluez.Device1"))
            continue;

        const QVariantMap &deviceProps = interfaces.value("org.bluez.Device1");
        if (deviceProps.value("Address").toString().compare(macAddress, Qt::CaseInsensitive) == 0)
        {
            return it.key().path();
        }
    }

    return QString();
}

bool BluetoothMonitor::isDeviceConnected(const QString &macAddress)
{
    const QString path = findDevicePathByMac(macAddress);
    if (path.isEmpty())
        return false;

    QDBusInterface props("org.bluez", path, "org.freedesktop.DBus.Properties", m_dbus);
    QDBusReply<QVariant> connectedReply = props.call("Get", "org.bluez.Device1", "Connected");
    return connectedReply.isValid() && connectedReply.value().toBool();
}

bool BluetoothMonitor::connectDeviceAsync(const QString &macAddress)
{
    const QString path = findDevicePathByMac(macAddress);
    if (path.isEmpty())
        return false;

    QDBusMessage msg = QDBusMessage::createMethodCall(
        QStringLiteral("org.bluez"),
        path,
        QStringLiteral("org.bluez.Device1"),
        QStringLiteral("Connect"));
    m_dbus.asyncCall(msg);
    LOG_INFO("Requested asynchronous BlueZ Device1.Connect for " << macAddress << " (" << path << ")");
    return true;
}

QString BluetoothMonitor::getDefaultAdapterAddress()
{
    if (!m_dbus.isConnected())
        return QString();

    QDBusInterface objectManager("org.bluez", "/", "org.freedesktop.DBus.ObjectManager", m_dbus);
    QDBusMessage reply = objectManager.call("GetManagedObjects");
    if (reply.type() == QDBusMessage::ErrorMessage || reply.arguments().isEmpty())
        return QString();

    QVariant firstArg = reply.arguments().constFirst();
    QDBusArgument arg = firstArg.value<QDBusArgument>();
    ManagedObjectList managedObjects;
    arg >> managedObjects;

    for (auto it = managedObjects.constBegin(); it != managedObjects.constEnd(); ++it)
    {
        const QMap<QString, QVariantMap> &interfaces = it.value();
        if (interfaces.contains("org.bluez.Adapter1"))
        {
            const QVariantMap &adapterProps = interfaces.value("org.bluez.Adapter1");
            if (adapterProps.contains("Address"))
            {
                QString addr = adapterProps["Address"].toString().toUpper();
                if (!addr.isEmpty() && addr != "00:00:00:00:00:00")
                    return addr;
            }
        }
    }
    return QString();
}

void BluetoothMonitor::onPropertiesChanged(const QString &interface, const QVariantMap &changedProps, const QStringList &invalidatedProps)
{
    Q_UNUSED(invalidatedProps);

    if (interface != "org.bluez.Device1")
    {
        return;
    }

    const bool hasConnected = changedProps.contains("Connected");
    const bool servicesJustResolved = changedProps.contains("ServicesResolved") &&
                                      changedProps["ServicesResolved"].toBool();
    if (!hasConnected && !servicesJustResolved)
    {
        return;
    }

    QString path = QDBusContext::message().path();
    if (!isAirPodsDevice(path))
    {
        return;
    }

    QDBusInterface deviceInterface("org.bluez", path, "org.freedesktop.DBus.Properties", m_dbus);
    QDBusReply<QVariant> addrReply = deviceInterface.call("Get", "org.bluez.Device1", "Address");
    if (!addrReply.isValid())
    {
        return;
    }
    const QString macAddress = addrReply.value().toString();
    const QString deviceName = getDeviceName(path);

    if (hasConnected)
    {
        const bool connected = changedProps["Connected"].toBool();
        if (connected)
        {
            emit deviceConnected(macAddress, deviceName);
            LOG_DEBUG("AirPods device connected:" << macAddress << " Name:" << deviceName);
        }
        else
        {
            emit deviceDisconnected(macAddress, deviceName);
            LOG_DEBUG("AirPods device disconnected:" << macAddress << " Name:" << deviceName);
        }
    }
    else if (servicesJustResolved)
    {
        QDBusReply<QVariant> connectedReply = deviceInterface.call("Get", "org.bluez.Device1", "Connected");
        if (connectedReply.isValid() && connectedReply.value().toBool())
        {
            LOG_DEBUG("AirPods ServicesResolved=true while connected:" << macAddress << " Name:" << deviceName);
            emit deviceConnected(macAddress, deviceName);
        }
    }
}
