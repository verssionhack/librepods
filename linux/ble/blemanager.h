#ifndef BLEMANAGER_H
#define BLEMANAGER_H

#include <QObject>
#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QMap>
#include <QSet>
#include <QString>
#include <QDateTime>
#include <optional>
#include "enums.h"

class QTimer;

class BleInfo
{
public:
    QString name;
    QString address;
    int leftPodBattery = -1; // -1 indicates not available
    int rightPodBattery = -1;
    int caseBattery = -1;
    bool leftCharging = false;
    bool rightCharging = false;
    bool caseCharging = false;
    AirpodsTrayApp::Enums::AirPodsModel modelName = AirpodsTrayApp::Enums::AirPodsModel::Unknown;
    quint8 lidOpenCounter = 0;
    QString color = "Unknown"; // Default color
    quint8 status = 0;
    QByteArray rawData;
    QByteArray encryptedPayload; // 16 bytes of encrypted payload

    // Additional status flags from Kotlin version
    bool isLeftPodInEar = false;
    bool isRightPodInEar = false;
    bool isPrimaryInEar = false;
    bool isSecondaryInEar = false;
    bool isLeftPodMicrophone = false;
    bool isRightPodMicrophone = false;
    bool isThisPodInTheCase = false;
    bool isOnePodInCase = false;
    bool areBothPodsInCase = false;
    bool primaryLeft = true; // True if left pod is primary, false if right pod is primary

    // Lid state enumeration
    enum class LidState
    {
        OPEN = 0x0,
        CLOSED = 0x1,
        UNKNOWN,
    } lidState = LidState::UNKNOWN;

    // Connection state enumeration
    enum class ConnectionState : uint8_t
    {
        DISCONNECTED = 0x00,
        IDLE = 0x04,
        MUSIC = 0x05,
        CALL = 0x06,
        RINGING = 0x07,
        HANGING_UP = 0x09,
        UNKNOWN = 0xFF // Using 0xFF for representing null in the original
    } connectionState = ConnectionState::UNKNOWN;

    QDateTime lastSeen; // Timestamp of last detection
};

class BleManager : public QObject
{
    Q_OBJECT
public:
    explicit BleManager(QObject *parent = nullptr);
    ~BleManager();

    void startScan();
    void stopScan();
    bool isScanning() const;

    void setIrk(const QByteArray &irk);
    bool isLidOpen() const { return m_currentLidOpen.value_or(false); }

    static std::optional<BleInfo> parseProximityData(
        const QString &address,
        const QString &name,
        const QByteArray &manufacturerData);

private slots:
    void onDeviceDiscovered(const QBluetoothDeviceInfo &info);
    void onDeviceUpdated(const QBluetoothDeviceInfo &info, QBluetoothDeviceInfo::Fields updatedFields);
    void onScanFinished();
    void onErrorOccurred(QBluetoothDeviceDiscoveryAgent::Error error);
    void checkLidTimeout();

signals:
    void deviceFound(const BleInfo &device);
    void lidStateChanged(bool lidOpen, const BleInfo &latestDevice);

private:
    void processDeviceInfo(const QBluetoothDeviceInfo &info);

    QBluetoothDeviceDiscoveryAgent *discoveryAgent;
    QTimer *m_lidTimeoutTimer = nullptr;
    QByteArray m_irk;
    QSet<QString> m_verifiedAddresses;
    std::optional<bool> m_currentLidOpen;
    std::optional<quint8> m_lastLidOpenCounter;
    BleInfo m_lastVerifiedDevice;
    qint64 m_lastVerifiedBroadcastMs = 0;

    static constexpr qint64 LID_CLOSE_TIMEOUT_MS = 4500;
};

#endif // BLEMANAGER_H