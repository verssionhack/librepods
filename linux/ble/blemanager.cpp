#include "blemanager.h"
#include "bleutils.h"
#include "enums.h"
#include <QDebug>
#include <QTimer>
#include "logger.h"
#include <QMap>

AirpodsTrayApp::Enums::AirPodsModel getModelName(quint16 modelId)
{
    using namespace AirpodsTrayApp::Enums;
    static const QMap<quint16, AirPodsModel> modelMap = {
        {0x0220, AirPodsModel::AirPods1},
        {0x0F20, AirPodsModel::AirPods2},
        {0x1320, AirPodsModel::AirPods3},
        {0x1920, AirPodsModel::AirPods4},
        {0x1B20, AirPodsModel::AirPods4ANC},
        {0x0A20, AirPodsModel::AirPodsMaxLightning},
        {0x1F20, AirPodsModel::AirPodsMaxUSBC},
        {0x0E20, AirPodsModel::AirPodsPro},
        {0x1420, AirPodsModel::AirPodsPro2Lightning},
        {0x2420, AirPodsModel::AirPodsPro2USBC}
    };

    return modelMap.value(modelId, AirPodsModel::Unknown);
}

QString getColorName(quint8 colorId)
{
    switch (colorId)
    {
    case 0x00:
        return "White";
    case 0x01:
        return "Black";
    case 0x02:
        return "Red";
    case 0x03:
        return "Blue";
    case 0x04:
        return "Pink";
    case 0x05:
        return "Gray";
    case 0x06:
        return "Silver";
    case 0x07:
        return "Gold";
    case 0x08:
        return "Rose Gold";
    case 0x09:
        return "Space Gray";
    case 0x0A:
        return "Dark Blue";
    case 0x0B:
        return "Light Blue";
    case 0x0C:
        return "Yellow";
    default:
        return "Unknown";
    }
}

QString getConnectionStateName(BleInfo::ConnectionState state)
{
    using ConnectionState = BleInfo::ConnectionState;
    switch (state)
    {
    case ConnectionState::DISCONNECTED:
        return QString("Disconnected");
    case ConnectionState::IDLE:
        return QString("Idle");
    case ConnectionState::MUSIC:
        return QString("Playing Music");
    case ConnectionState::CALL:
        return QString("On Call");
    case ConnectionState::RINGING:
        return QString("Ringing");
    case ConnectionState::HANGING_UP:
        return QString("Hanging Up");
    case ConnectionState::UNKNOWN:
    default:
        return QString("Unknown");
    }
}

BleManager::BleManager(QObject *parent)
    : QObject(parent), m_lidTimeoutTimer(new QTimer(this))
{
    discoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);
    discoveryAgent->setLowEnergyDiscoveryTimeout(0); // Continuous scanning

    connect(discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BleManager::onDeviceDiscovered);
    connect(discoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceUpdated,
            this, &BleManager::onDeviceUpdated);
    connect(discoveryAgent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BleManager::onScanFinished);
    connect(discoveryAgent, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, &BleManager::onErrorOccurred);

    m_lidTimeoutTimer->setInterval(1000);
    connect(m_lidTimeoutTimer, &QTimer::timeout, this, &BleManager::checkLidTimeout);
}

BleManager::~BleManager()
{
    delete discoveryAgent;
}

void BleManager::setIrk(const QByteArray &irk)
{
    if (m_irk != irk)
    {
        m_irk = irk;
        m_verifiedAddresses.clear();
    }
}

void BleManager::startScan()
{
    if (!discoveryAgent->isActive())
    {
        LOG_DEBUG("Starting BLE scan...");
        discoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    }
    if (!m_lidTimeoutTimer->isActive())
    {
        m_lidTimeoutTimer->start();
    }
}

void BleManager::stopScan()
{
    LOG_DEBUG("Stopping BLE scan...");
    discoveryAgent->stop();
    m_lidTimeoutTimer->stop();
}

bool BleManager::isScanning() const
{
    return discoveryAgent->isActive();
}

std::optional<BleInfo> BleManager::parseProximityData(
    const QString &address,
    const QString &name,
    const QByteArray &data)
{
    // Proximity Pairing Message starts with 0x07 and needs at least 11 header bytes (+ optional 16 encrypted bytes)
    if (data.size() < 11 || static_cast<quint8>(data[0]) != 0x07)
    {
        return std::nullopt;
    }

    // Check if pairing mode is paired (0x01) or pairing (0x00)
    if (static_cast<quint8>(data[2]) == 0x00)
    {
        return std::nullopt; // Skip pairing mode devices (differently structured)
    }

    BleInfo deviceInfo;
    deviceInfo.name = name.isEmpty() ? QStringLiteral("AirPods") : name;
    deviceInfo.address = address;
    if (data.size() >= 27)
    {
        deviceInfo.rawData = data.left(data.size() - 16);
        deviceInfo.encryptedPayload = data.mid(data.size() - 16);
    }
    else
    {
        deviceInfo.rawData = data;
    }

    // Parse device model (big-endian: high byte at data[3], low byte at data[4])
    quint16 modelId = (static_cast<quint8>(data[3]) << 8) | static_cast<quint8>(data[4]);
    deviceInfo.modelName = getModelName(modelId);

    // Status byte for primary pod and other flags
    quint8 status = static_cast<quint8>(data[5]);
    deviceInfo.status = status;

    // Pods battery byte (upper nibble: one pod, lower nibble: other pod)
    quint8 podsBatteryByte = static_cast<quint8>(data[6]);

    // Flags and case battery byte (upper nibble: flags, lower nibble: case battery)
    quint8 flagsAndCaseBattery = static_cast<quint8>(data[7]);

    // Lid open counter and device color
    quint8 lidIndicator = static_cast<quint8>(data[8]);
    deviceInfo.color = getColorName(static_cast<quint8>(data[9]));
    deviceInfo.connectionState = static_cast<BleInfo::ConnectionState>(static_cast<quint8>(data[10]));

    // Determine primary pod (bit 5 of status) and value flipping
    bool primaryLeft = (status & 0x20) != 0; // Bit 5: 1 = left primary, 0 = right primary
    bool areValuesFlipped = !primaryLeft;    // Flipped when right pod is primary
    deviceInfo.primaryLeft = primaryLeft;

    auto decodeNibbleBattery = [](int nibble) -> int {
        if (nibble == 0x0F) return -1;
        if (nibble >= 0x0A) return 100;
        return nibble * 10;
    };

    // Parse battery levels
    int leftNibble = areValuesFlipped ? ((podsBatteryByte >> 4) & 0x0F) : (podsBatteryByte & 0x0F);
    int rightNibble = areValuesFlipped ? (podsBatteryByte & 0x0F) : ((podsBatteryByte >> 4) & 0x0F);
    deviceInfo.leftPodBattery = decodeNibbleBattery(leftNibble);
    deviceInfo.rightPodBattery = decodeNibbleBattery(rightNibble);
    int caseNibble = flagsAndCaseBattery & 0x0F;
    deviceInfo.caseBattery = decodeNibbleBattery(caseNibble);

    // Parse charging statuses from flags (upper 4 bits of data[7])
    quint8 flags = (flagsAndCaseBattery >> 4) & 0x0F;
    deviceInfo.rightCharging = areValuesFlipped ? ((flags & 0x01) != 0) : ((flags & 0x02) != 0);
    deviceInfo.leftCharging = areValuesFlipped ? ((flags & 0x02) != 0) : ((flags & 0x01) != 0);
    deviceInfo.caseCharging = (flags & 0x04) != 0;

    // Additional status flags from status byte (data[5])
    deviceInfo.isThisPodInTheCase = (status & 0x40) != 0; // Bit 6
    deviceInfo.isOnePodInCase = (status & 0x10) != 0;     // Bit 4
    deviceInfo.areBothPodsInCase = (status & 0x04) != 0;  // Bit 2

    // In-ear detection with XOR logic
    bool xorFactor = areValuesFlipped ^ deviceInfo.isThisPodInTheCase;
    deviceInfo.isLeftPodInEar = xorFactor ? ((status & 0x08) != 0) : ((status & 0x02) != 0);
    deviceInfo.isRightPodInEar = xorFactor ? ((status & 0x02) != 0) : ((status & 0x08) != 0);

    deviceInfo.isPrimaryInEar = primaryLeft ? deviceInfo.isLeftPodInEar : deviceInfo.isRightPodInEar;
    deviceInfo.isSecondaryInEar = primaryLeft ? deviceInfo.isRightPodInEar : deviceInfo.isLeftPodInEar;

    // Microphone status
    deviceInfo.isLeftPodMicrophone = primaryLeft ^ deviceInfo.isThisPodInTheCase;
    deviceInfo.isRightPodMicrophone = !primaryLeft ^ deviceInfo.isThisPodInTheCase;

    // Lid indicator: bits 0-2 = counter, bit 3 = 0 (OPEN) / 1 (CLOSED)
    deviceInfo.lidOpenCounter = lidIndicator & 0x07;
    const bool lidOpen = ((lidIndicator >> 3) & 0x01) == 0;
    deviceInfo.lidState = lidOpen ? BleInfo::LidState::OPEN : BleInfo::LidState::CLOSED;

    deviceInfo.lastSeen = QDateTime::currentDateTime();
    return deviceInfo;
}

void BleManager::onDeviceDiscovered(const QBluetoothDeviceInfo &info)
{
    processDeviceInfo(info);
}

void BleManager::onDeviceUpdated(const QBluetoothDeviceInfo &info, QBluetoothDeviceInfo::Fields updatedFields)
{
    Q_UNUSED(updatedFields);
    processDeviceInfo(info);
}

void BleManager::processDeviceInfo(const QBluetoothDeviceInfo &info)
{
    // Check for Apple's manufacturer ID (0x004C)
    if (!info.manufacturerData().contains(0x004C))
        return;

    const QByteArray data = info.manufacturerData().value(0x004C);
    const auto parsed = parseProximityData(info.address().toString(), info.name(), data);
    if (!parsed.has_value())
        return;

    const BleInfo &deviceInfo = parsed.value();
    emit deviceFound(deviceInfo);

    // Track verified device lid open/close transitions if IRK is known
    if (m_irk.size() == 16)
    {
        bool verified = m_verifiedAddresses.contains(deviceInfo.address);
        if (!verified && BLEUtils::isValidIrkRpa(m_irk, deviceInfo.address))
        {
            m_verifiedAddresses.insert(deviceInfo.address);
            verified = true;
            LOG_DEBUG("BLE verified AirPods RPA: " << deviceInfo.address);
        }

        if (verified)
        {
            m_lastVerifiedDevice = deviceInfo;
            m_lastVerifiedBroadcastMs = QDateTime::currentMSecsSinceEpoch();

            // Only evaluate case lid open/close transitions when at least one pod is in the case.
            // When pods are worn in-ear, bit 3 of lidIndicator stays 0 and scan gaps would otherwise
            // cause repeated false OPEN/CLOSED triggers.
            const bool podInCase = deviceInfo.isThisPodInTheCase || deviceInfo.isOnePodInCase || deviceInfo.areBothPodsInCase;
            if (!podInCase)
            {
                if (m_currentLidOpen.value_or(false))
                {
                    m_currentLidOpen = false;
                    emit lidStateChanged(false, deviceInfo);
                }
                return;
            }

            const bool lidOpen = (deviceInfo.lidState == BleInfo::LidState::OPEN);
            const bool counterChanged = m_lastLidOpenCounter.has_value() &&
                                        m_lastLidOpenCounter.value() != deviceInfo.lidOpenCounter;
            m_lastLidOpenCounter = deviceInfo.lidOpenCounter;

            if (!m_currentLidOpen.has_value())
            {
                // On first observation, record baseline without falsely auto-triggering a fresh open
                // unless the lid is visibly open with pods in case and disconnected.
                m_currentLidOpen = lidOpen;
                if (lidOpen && deviceInfo.connectionState == BleInfo::ConnectionState::DISCONNECTED)
                {
                    LOG_INFO("AirPods case detected OPEN (disconnected)");
                    emit lidStateChanged(true, deviceInfo);
                }
            }
            else if (m_currentLidOpen.value() != lidOpen || (lidOpen && counterChanged))
            {
                m_currentLidOpen = lidOpen;
                LOG_INFO("AirPods case lid state changed: " << (lidOpen ? "OPEN" : "CLOSED")
                         << " (counter=" << deviceInfo.lidOpenCounter << ")");
                emit lidStateChanged(lidOpen, deviceInfo);
            }
        }
    }
}

void BleManager::checkLidTimeout()
{
    if (!m_currentLidOpen.has_value() || !m_currentLidOpen.value())
        return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (m_lastVerifiedBroadcastMs > 0 && (now - m_lastVerifiedBroadcastMs) > LID_CLOSE_TIMEOUT_MS)
    {
        LOG_INFO("No BLE broadcasts from AirPods for " << LID_CLOSE_TIMEOUT_MS << "ms; marking case lid CLOSED");
        m_currentLidOpen = false;
        m_lastVerifiedDevice.lidState = BleInfo::LidState::CLOSED;
        emit lidStateChanged(false, m_lastVerifiedDevice);
    }
}

void BleManager::onScanFinished()
{
    if (m_lidTimeoutTimer->isActive())
    {
        discoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
    }
}

void BleManager::onErrorOccurred(QBluetoothDeviceDiscoveryAgent::Error error)
{
    LOG_ERROR("BLE scan error occurred:" << error);
    stopScan();
}
