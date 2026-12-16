#ifndef BLUETOOTHMONITOR_H
#define BLUETOOTHMONITOR_H

#include <QObject>
#include <QtDBus/QtDBus>
#include <optional>

// Forward declarations for D-Bus types
typedef QMap<QDBusObjectPath, QMap<QString, QVariantMap>> ManagedObjectList;
Q_DECLARE_METATYPE(ManagedObjectList)

class BluetoothMonitor : public QObject, protected QDBusContext
{
    Q_OBJECT
public:
    struct ConnectedAirPodsInfo {
        QString macAddress;
        QString name;
        bool servicesResolved = false;
    };

    explicit BluetoothMonitor(QObject *parent = nullptr);
    ~BluetoothMonitor();

    bool checkAlreadyConnectedDevices();
    std::optional<ConnectedAirPodsInfo> findConnectedAirPods();
    bool isDeviceConnected(const QString &macAddress);
    bool connectDeviceAsync(const QString &macAddress);
    QString getDefaultAdapterAddress();

signals:
    void deviceConnected(const QString &macAddress, const QString &deviceName);
    void deviceDisconnected(const QString &macAddress, const QString &deviceName);

private slots:
    void onPropertiesChanged(const QString &interface, const QVariantMap &changedProps, const QStringList &invalidatedProps);

private:
    QDBusConnection m_dbus;
    void registerDBusService();
    bool isAirPodsDevice(const QString &devicePath);
    QString getDeviceName(const QString &devicePath);
    QString findDevicePathByMac(const QString &macAddress);
};

#endif // BLUETOOTHMONITOR_H
