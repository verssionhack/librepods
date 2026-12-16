#include <QSettings>
#include <QLocalServer>
#include <QLocalSocket>
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QBluetoothLocalDevice>
#include <QBluetoothSocket>
#include <QQuickWindow>
#include <QLoggingCategory>
#include <QThread>
#include <QTimer>
#include <QProcess>
#include <QRegularExpression>
#include <QTranslator>
#include <QLibraryInfo>
#include <QDir>
#include <QStandardPaths>
#include <QQueue>
#include <QPair>
#include <QJsonDocument>
#include <QJsonObject>

#include "airpods_packets.h"
#include "logger.h"
#include "media/mediacontroller.h"
#include "media/soundlevelmonitor.h"
#include "trayiconmanager.h"
#include "enums.h"
#include "battery.hpp"
#include "BluetoothMonitor.h"
#include "autostartmanager.hpp"
#include "deviceinfo.hpp"
#include "ble/blemanager.h"
#include "ble/bleutils.h"
#include "QRCodeImageProvider.hpp"
#include "systemsleepmonitor.hpp"
#include "smartroutingcontroller.h"

using namespace AirpodsTrayApp::Enums;

Q_LOGGING_CATEGORY(librepods, "librepods")

class AirPodsTrayApp : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool airpodsConnected READ areAirpodsConnected NOTIFY airPodsStatusChanged)
    Q_PROPERTY(int earDetectionBehavior READ earDetectionBehavior WRITE setEarDetectionBehavior NOTIFY earDetectionBehaviorChanged)
    Q_PROPERTY(bool crossDeviceEnabled READ crossDeviceEnabled WRITE setCrossDeviceEnabled NOTIFY crossDeviceEnabledChanged)
    Q_PROPERTY(AutoStartManager *autoStartManager READ autoStartManager CONSTANT)
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationsEnabledChanged)
    Q_PROPERTY(int retryAttempts READ retryAttempts WRITE setRetryAttempts NOTIFY retryAttemptsChanged)
    Q_PROPERTY(bool hideOnStart READ hideOnStart CONSTANT)
    Q_PROPERTY(DeviceInfo *deviceInfo READ deviceInfo CONSTANT)
    Q_PROPERTY(QString phoneMacStatus READ phoneMacStatus NOTIFY phoneMacStatusChanged)
    Q_PROPERTY(bool hearingAidEnabled READ hearingAidEnabled WRITE setHearingAidEnabled NOTIFY hearingAidEnabledChanged)
    Q_PROPERTY(bool autoSwitchEnabled READ autoSwitchEnabled WRITE setAutoSwitchEnabled NOTIFY autoSwitchEnabledChanged)
    Q_PROPERTY(bool ownsConnection READ ownsConnection NOTIFY smartRoutingStateChanged)
    Q_PROPERTY(bool hasOtherConnectedDevices READ hasOtherConnectedDevices NOTIFY smartRoutingStateChanged)
    Q_PROPERTY(QString otherConnectedDevicesSummary READ otherConnectedDevicesSummary NOTIFY smartRoutingStateChanged)
    Q_PROPERTY(bool vendorIdSpoofed READ vendorIdSpoofed CONSTANT)
    Q_PROPERTY(bool showCasePopup READ showCasePopup WRITE setShowCasePopup NOTIFY showCasePopupChanged)
    Q_PROPERTY(bool autoConnectOnCaseOpen READ autoConnectOnCaseOpen WRITE setAutoConnectOnCaseOpen NOTIFY autoConnectOnCaseOpenChanged)
    Q_PROPERTY(bool pauseOnCaseClose READ pauseOnCaseClose WRITE setPauseOnCaseClose NOTIFY pauseOnCaseCloseChanged)
    Q_PROPERTY(bool stemTrackControlEnabled READ stemTrackControlEnabled WRITE setStemTrackControlEnabled NOTIFY stemTrackControlEnabledChanged)
    Q_PROPERTY(SoundLevelMonitor *soundLevelMonitor READ soundLevelMonitor CONSTANT)
    Q_PROPERTY(bool hardwareSplEnabled READ hardwareSplEnabled WRITE setHardwareSplEnabled NOTIFY hardwareSplEnabledChanged)
    Q_PROPERTY(int statusBarMode READ statusBarMode WRITE setStatusBarMode NOTIFY statusBarModeChanged)
    Q_PROPERTY(bool unlimitedDevicesMode READ unlimitedDevicesMode WRITE setUnlimitedDevicesMode NOTIFY unlimitedDevicesModeChanged)
    Q_PROPERTY(bool autoReleaseIdleSlot READ autoReleaseIdleSlot WRITE setAutoReleaseIdleSlot NOTIFY autoReleaseIdleSlotChanged)
    Q_PROPERTY(bool bleNearbyInEar READ bleNearbyInEar NOTIFY blePresenceChanged)

public:
    AirPodsTrayApp(bool debugMode, bool hideOnStart, QQmlApplicationEngine *parent = nullptr)
        : QObject(parent), debugMode(debugMode), m_settings(new QSettings("AirPodsTrayApp", "AirPodsTrayApp"))
        , m_autoStartManager(new AutoStartManager(this)), m_hideOnStart(hideOnStart), parent(parent)
        , m_deviceInfo(new DeviceInfo(this)), m_bleManager(new BleManager(this))
        , m_systemSleepMonitor(new SystemSleepMonitor(this))
        , m_smartRouting(new SmartRoutingController(this))
        , m_soundLevelMonitor(new SoundLevelMonitor(this))
        , m_txTimer(new QTimer(this))
        , m_splSyncTimer(new QTimer(this))
        , m_idleSlotReleaseTimer(new QTimer(this))
        , m_pendingTakeOverTimer(new QTimer(this))
        , m_vendorIdSpoofed(SmartRoutingController::isVendorIdSpoofed())
    {
        QLoggingCategory::setFilterRules(QString("librepods.debug=%1").arg(debugMode ? "true" : "false"));
        LOG_INFO("Initializing LibrePods");

        // Pace outgoing L2CAP writes so QBluetoothSocket does not coalesce multiple AACP packets
        // into a single L2CAP frame.
        m_txTimer->setSingleShot(true);
        m_txTimer->setInterval(45);
        connect(m_txTimer, &QTimer::timeout, this, &AirPodsTrayApp::flushNextPacket);

        // Initialize tray icon and connect signals
        trayManager = new TrayIconManager(this);
        trayManager->setNotificationsEnabled(loadNotificationsEnabled());
        trayManager->setStatusBarMode(m_settings->value("ui/statusBarMode", TrayIconManager::AutoMode).toInt());
        connect(trayManager, &TrayIconManager::trayClicked, this, &AirPodsTrayApp::onTrayIconActivated);
        connect(trayManager, &TrayIconManager::openApp, this, &AirPodsTrayApp::onOpenApp);
        connect(trayManager, &TrayIconManager::openSettings, this, &AirPodsTrayApp::onOpenSettings);
        connect(trayManager, &TrayIconManager::noiseControlChanged, this, &AirPodsTrayApp::setNoiseControlMode);
        connect(trayManager, &TrayIconManager::conversationalAwarenessToggled, this, &AirPodsTrayApp::setConversationalAwareness);
        connect(trayManager, &TrayIconManager::takeOverAudioRequested, this, [this]() { takeOverAudio(false); });
        connect(trayManager, &TrayIconManager::statusBarModeChanged, this, [this](int mode) {
            m_settings->setValue("ui/statusBarMode", mode);
            emit statusBarModeChanged(mode);
        });
        connect(m_deviceInfo, &DeviceInfo::batteryStatusChanged, trayManager, &TrayIconManager::updateBatteryStatus);
        connect(m_deviceInfo->getBattery(), &Battery::batteryStatusChanged, this, [this]() {
            Battery *b = m_deviceInfo->getBattery();
            trayManager->updateChargingState(b->isLeftPodCharging() || b->isRightPodCharging() || b->isHeadsetCharging());
        });
        connect(m_deviceInfo, &DeviceInfo::noiseControlModeChanged, trayManager, &TrayIconManager::updateNoiseControlState);
        connect(m_deviceInfo, &DeviceInfo::conversationalAwarenessChanged, trayManager, &TrayIconManager::updateConversationalAwareness);
        connect(m_deviceInfo, &DeviceInfo::deviceNameChanged, this, &AirPodsTrayApp::syncTrayConnectionStatus);
        connect(this, &AirPodsTrayApp::airPodsStatusChanged, this, &AirPodsTrayApp::syncTrayConnectionStatus);
        connect(this, &AirPodsTrayApp::smartRoutingStateChanged, this, &AirPodsTrayApp::syncTrayConnectionStatus);
        connect(trayManager, &TrayIconManager::notificationsEnabledChanged, this, &AirPodsTrayApp::saveNotificationsEnabled);
        connect(trayManager, &TrayIconManager::notificationsEnabledChanged, this, &AirPodsTrayApp::notificationsEnabledChanged);

        // Initialize MediaController and connect signals
        mediaController = new MediaController(this);
        connect(mediaController, &MediaController::mediaStateChanged, this, &AirPodsTrayApp::handleMediaStateChange);
        mediaController->followMediaChanges();

        monitor = new BluetoothMonitor(this);
        connect(monitor, &BluetoothMonitor::deviceConnected, this, &AirPodsTrayApp::bluezDeviceConnected);
        connect(monitor, &BluetoothMonitor::deviceDisconnected, this, &AirPodsTrayApp::bluezDeviceDisconnected);

        connect(m_bleManager, &BleManager::deviceFound, this, &AirPodsTrayApp::bleDeviceFound);
        connect(m_bleManager, &BleManager::lidStateChanged, this, &AirPodsTrayApp::onLidStateChanged);
        connect(m_deviceInfo->getBattery(), &Battery::primaryChanged, this, &AirPodsTrayApp::primaryChanged);
        connect(m_systemSleepMonitor, &SystemSleepMonitor::systemGoingToSleep, this, &AirPodsTrayApp::onSystemGoingToSleep);
        connect(m_systemSleepMonitor, &SystemSleepMonitor::systemWakingUp, this, &AirPodsTrayApp::onSystemWakingUp);

        // Load settings
        CrossDevice.isEnabled = loadCrossDeviceEnabled();
        m_smartRouting->setEnabled(loadAutoSwitchEnabled());
        m_unlimitedDevicesMode = m_settings->value("smartrouting/unlimitedDevices", true).toBool();
        m_autoReleaseIdleSlot = m_settings->value("smartrouting/autoReleaseIdleSlot", false).toBool();
        m_showCasePopup = loadShowCasePopup();
        m_autoConnectOnCaseOpen = loadAutoConnectOnCaseOpen();
        m_pauseOnCaseClose = loadPauseOnCaseClose();
        m_stemTrackControlEnabled = loadStemTrackControlEnabled();
        m_hardwareSplEnabled = m_settings->value("audio/hardwareSpl", false).toBool();
        m_soundLevelMonitor->setCapLevelDb(m_settings->value("audio/ppeCapLevel", 82).toInt());
        m_deviceInfo->setPpeCapLevel(m_soundLevelMonitor->capLevelDb());
        m_soundLevelMonitor->setAutoLimitEnabled(m_settings->value("audio/autoLimitAtCap", false).toBool());
        connect(m_soundLevelMonitor, &SoundLevelMonitor::autoLimitEnabledChanged, this, [this](bool enabled) {
            m_settings->setValue("audio/autoLimitAtCap", enabled);
        });
        connect(m_soundLevelMonitor, &SoundLevelMonitor::limitVolumeRequested, this, [this](int targetVol) {
            LOG_INFO("Loud sound cap exceeded; nudging AirPods sink volume to " << targetVol << "%");
            mediaController->setAirPodsSinkVolume(targetVol);
        });
        connect(m_soundLevelMonitor, &SoundLevelMonitor::levelChanged, this, [this]() {
            trayManager->updateSoundLevel(
                m_soundLevelMonitor->currentDb(),
                m_soundLevelMonitor->levelCategory(),
                m_soundLevelMonitor->capLevelDb());
        });

        m_splSyncTimer->setInterval(750);
        connect(m_splSyncTimer, &QTimer::timeout, this, &AirPodsTrayApp::syncSoundLevelMonitor);
        m_splSyncTimer->start();

        setEarDetectionBehavior(loadEarDetectionSettings());
        setRetryAttempts(loadRetryAttempts());

        // Wire Apple / Multi-device Smart Routing (TiPi)
        connect(m_smartRouting, &SmartRoutingController::sendPacketRequested,
                this, &AirPodsTrayApp::writePacketToSocket);
        connect(m_smartRouting, &SmartRoutingController::yieldAudioRequested,
                this, [this](const QString &peerName) {
                    LOG_INFO("Yielding AirPods audio to " << peerName);
                    mediaController->pauseAllMedia();
                    mediaController->removeAudioOutputDevice();
                    if (m_autoReleaseIdleSlot && areAirpodsConnected()) {
                        LOG_INFO("Auto-release idle slot enabled: scheduling Classic BT disconnect in 60s");
                        m_idleSlotReleaseTimer->start();
                    }
                });
        connect(m_smartRouting, &SmartRoutingController::activateAudioRequested,
                this, [this]() {
                    m_idleSlotReleaseTimer->stop();
                    mediaController->activateA2dpProfile(/*forceReset=*/true);
                });
        connect(m_smartRouting, &SmartRoutingController::showNotificationRequested,
                trayManager, &TrayIconManager::showNotification);
        connect(m_smartRouting, &SmartRoutingController::stateChanged,
                this, &AirPodsTrayApp::smartRoutingStateChanged);

        // Optional idle Classic BT slot release timer (opt-in; 60s grace period to avoid reconnect loops)
        m_idleSlotReleaseTimer->setSingleShot(true);
        m_idleSlotReleaseTimer->setInterval(60000);
        connect(m_idleSlotReleaseTimer, &QTimer::timeout, this, &AirPodsTrayApp::releaseIdleBluetoothSlot);

        // Pending takeover expiration timer (for BLE-assisted reconnect from 3rd+ device)
        m_pendingTakeOverTimer->setSingleShot(true);
        m_pendingTakeOverTimer->setInterval(12000);
        connect(m_pendingTakeOverTimer, &QTimer::timeout, this, [this]() {
            m_pendingTakeOverAfterConnect = false;
            m_pendingTakeOverReverse = false;
        });

        QBluetoothLocalDevice localDevice;
        QString localAdapterMac = localDevice.isValid() ? localDevice.address().toString().toUpper() : QString();
        if (localAdapterMac.isEmpty() || localAdapterMac == QStringLiteral("00:00:00:00:00:00")) {
            localAdapterMac = monitor->getDefaultAdapterAddress();
        }
        if (!localAdapterMac.isEmpty()) {
            m_smartRouting->setLocalMac(localAdapterMac);
        } else {
            LOG_WARN("Could not determine local Bluetooth adapter MAC; SmartRouting peer registration may be limited");
        }

        monitor->checkAlreadyConnectedDevices();
        LOG_INFO("AirPodsTrayApp initialized");

        const QList<QBluetoothAddress> connectedDevices = localDevice.connectedDevices();
        for (const QBluetoothAddress &address : connectedDevices) {
            QBluetoothDeviceInfo device(address, "", 0);
            if (isAirPodsDevice(device)) {
                connectToDevice(device);

                // On startup after reboot, activate A2DP profile for already connected AirPods
                QTimer::singleShot(2000, this, [this, address]()
                {
                    QString formattedAddress = address.toString().replace(":", "_");
                    mediaController->setConnectedDeviceMacAddress(formattedAddress);
                    if (m_smartRouting->shouldActivateAudioOnEarDetection()) {
                        mediaController->activateA2dpProfile();
                        LOG_INFO("A2DP profile activation attempted for AirPods found on startup");
                    }
                });
                return;
            }
        }

        initializeDBus();
        initializeBluetooth();
    }

    ~AirPodsTrayApp() {
        saveCrossDeviceEnabled();
        saveEarDetectionSettings();

        delete socket;
        delete phoneSocket;
    }

    bool areAirpodsConnected() const { return socket && socket->isOpen() && socket->state() == QBluetoothSocket::SocketState::ConnectedState; }
    int earDetectionBehavior() const { return mediaController->getEarDetectionBehavior(); }
    bool crossDeviceEnabled() const { return CrossDevice.isEnabled; }
    AutoStartManager *autoStartManager() const { return m_autoStartManager; }
    bool notificationsEnabled() const { return trayManager->notificationsEnabled(); }
    void setNotificationsEnabled(bool enabled) { trayManager->setNotificationsEnabled(enabled); }
    int retryAttempts() const { return m_retryAttempts; }
    bool hideOnStart() const { return m_hideOnStart; }
    DeviceInfo *deviceInfo() const { return m_deviceInfo; }
    QString phoneMacStatus() const { return m_phoneMacStatus; }
    bool hearingAidEnabled() const { return m_deviceInfo->hearingAidEnabled(); }
    bool autoSwitchEnabled() const { return m_smartRouting->isEnabled(); }
    bool ownsConnection() const { return !m_smartRouting->hasOwnershipState() || m_smartRouting->ownsConnection(); }
    bool hasOtherConnectedDevices() const { return m_smartRouting->hasOtherConnectedDevices(); }
    QString otherConnectedDevicesSummary() const { return m_smartRouting->otherConnectedDevicesSummary(); }
    bool vendorIdSpoofed() const { return m_vendorIdSpoofed; }
    bool showCasePopup() const { return m_showCasePopup; }
    bool autoConnectOnCaseOpen() const { return m_autoConnectOnCaseOpen; }
    bool pauseOnCaseClose() const { return m_pauseOnCaseClose; }
    bool stemTrackControlEnabled() const { return m_stemTrackControlEnabled; }
    SoundLevelMonitor *soundLevelMonitor() const { return m_soundLevelMonitor; }
    bool hardwareSplEnabled() const { return m_hardwareSplEnabled; }
    int statusBarMode() const { return trayManager->statusBarMode(); }
    void setStatusBarMode(int mode) { trayManager->setStatusBarMode(mode); }
    bool unlimitedDevicesMode() const { return m_unlimitedDevicesMode; }
    bool autoReleaseIdleSlot() const { return m_autoReleaseIdleSlot; }
    bool bleNearbyInEar() const
    {
        if (!m_blePodsInEar || m_lastBleSeenMs <= 0)
            return false;
        return (QDateTime::currentMSecsSinceEpoch() - m_lastBleSeenMs) <= 15000;
    }

    QString formatStatusLine() const
    {
        if (!areAirpodsConnected())
        {
            return m_deviceInfo->batteryStatus().isEmpty()
                       ? QStringLiteral("AirPods: Disconnected")
                       : QStringLiteral("AirPods: Disconnected (%1)").arg(m_deviceInfo->batteryStatus());
        }

        const QString name = m_deviceInfo->deviceName().isEmpty() ? QStringLiteral("AirPods") : m_deviceInfo->deviceName();
        QString modeStr = QStringLiteral("Off");
        switch (m_deviceInfo->noiseControlMode())
        {
        case NoiseControlMode::NoiseCancellation: modeStr = QStringLiteral("ANC"); break;
        case NoiseControlMode::Transparency: modeStr = QStringLiteral("Transparency"); break;
        case NoiseControlMode::Adaptive: modeStr = QStringLiteral("Adaptive"); break;
        default: break;
        }

        QStringList parts;
        parts << name;
        if (!m_deviceInfo->batteryStatus().isEmpty())
            parts << m_deviceInfo->batteryStatus();
        parts << modeStr;
        if (m_soundLevelMonitor->currentDb() > 0)
        {
            parts << QStringLiteral("%1 dB (%2)")
                         .arg(m_soundLevelMonitor->currentDb())
                         .arg(m_soundLevelMonitor->levelCategory());
        }
        if (!ownsConnection())
            parts << QStringLiteral("Other Device");
        return parts.join(QStringLiteral(" | "));
    }

    QByteArray formatStatusJson() const
    {
        QJsonObject obj;
        obj["connected"] = areAirpodsConnected();
        obj["name"] = m_deviceInfo->deviceName();
        obj["battery"] = m_deviceInfo->batteryStatus();
        obj["leftBattery"] = m_deviceInfo->getBattery()->getLeftPodLevel();
        obj["rightBattery"] = m_deviceInfo->getBattery()->getRightPodLevel();
        obj["caseBattery"] = m_deviceInfo->getBattery()->getCaseLevel();
        obj["noiseControlMode"] = m_deviceInfo->noiseControlModeInt();
        obj["conversationalAwareness"] = m_deviceInfo->conversationalAwareness();
        obj["ownsConnection"] = ownsConnection();
        obj["otherPeers"] = otherConnectedDevicesSummary();
        obj["soundLevelDb"] = m_soundLevelMonitor->currentDb();
        obj["soundLevelCategory"] = m_soundLevelMonitor->levelCategory();
        obj["peakDb"] = m_soundLevelMonitor->peakDb();
        obj["averageDb"] = m_soundLevelMonitor->averageDb();
        obj["capLevelDb"] = m_soundLevelMonitor->capLevelDb();
        obj["text"] = formatStatusLine();
        return QJsonDocument(obj).toJson(QJsonDocument::Compact);
    }

private:
    bool debugMode;
    bool isConnectedLocally = false;

    QQmlApplicationEngine *parent = nullptr;

    struct {
        bool isAvailable = true;
        bool isEnabled = true; // Ability to disable the feature
    } CrossDevice;

    void initializeDBus() { }

    bool isAirPodsDevice(const QBluetoothDeviceInfo &device)
    {
        return device.serviceUuids().contains(QBluetoothUuid("74ec2172-0bad-4d01-8f77-997b2be0722a"));
    }

    void notifyAndroidDevice()
    {
        if (!CrossDevice.isEnabled) {
            return;
        }

        if (phoneSocket && phoneSocket->isOpen())
        {
            phoneSocket->write(AirPodsPackets::Phone::NOTIFICATION);
            LOG_DEBUG("Sent notification packet to Android: " << AirPodsPackets::Phone::NOTIFICATION.toHex());
        }
        else
        {
            LOG_WARN("Phone socket is not open, cannot send notification packet");
        }
    }

    void disconnectDevice(const QString &devicePath) {
        LOG_INFO("Disconnecting device at " << devicePath);
    }

public slots:
    void connectToDevice(const QString &address) {
        LOG_INFO("Connecting to device with address: " << address);
        QBluetoothAddress btAddress(address);
        QBluetoothDeviceInfo device(btAddress, "", 0);
        connectToDevice(device);
    }

    void setNoiseControlMode(NoiseControlMode mode)
    {
        if (m_deviceInfo->noiseControlMode() == mode)
        {
            LOG_INFO("Noise control mode is already set to: " << static_cast<int>(mode));
            return;
        }
        LOG_INFO("Setting noise control mode to: " << mode);
        QByteArray packet = AirPodsPackets::NoiseControl::getPacketForMode(mode);
        writePacketToSocket(packet, "Noise control mode packet written: ");
    }
    void setNoiseControlModeInt(int mode)
    {
        if (mode < 0 || mode > static_cast<int>(NoiseControlMode::Adaptive))
        {
            LOG_ERROR("Invalid noise control mode: " << mode);
            return;
        }
        setNoiseControlMode(static_cast<NoiseControlMode>(mode));
    }

    void setConversationalAwareness(bool enabled)
    {
        LOG_INFO("Setting conversational awareness to: " << (enabled ? "enabled" : "disabled"));
        QByteArray packet = enabled ? AirPodsPackets::ConversationalAwareness::ENABLED
                                    : AirPodsPackets::ConversationalAwareness::DISABLED;

        writePacketToSocket(packet, "Conversational awareness packet written: ");
        m_deviceInfo->setConversationalAwareness(enabled);
    }

    void setOneBudANCMode(bool enabled)
    {
        if (m_deviceInfo->oneBudANCMode() == enabled)
        {
            LOG_INFO("One Bud ANC mode is already " << (enabled ? "enabled" : "disabled"));
            return;
        }

        LOG_INFO("Setting One Bud ANC mode to: " << (enabled ? "enabled" : "disabled"));
        QByteArray packet = enabled ? AirPodsPackets::OneBudANCMode::ENABLED
                                    : AirPodsPackets::OneBudANCMode::DISABLED;

        if (writePacketToSocket(packet, "One Bud ANC mode packet written: "))
        {
            m_deviceInfo->setOneBudANCMode(enabled);
        }
        else
        {
            LOG_ERROR("Failed to send One Bud ANC mode command: socket not open");
        }
    }

    void setRetryAttempts(int attempts)
    {
        if (m_retryAttempts != attempts)
        {
            LOG_DEBUG("Setting retry attempts to: " << attempts);
            m_retryAttempts = attempts;
            emit retryAttemptsChanged(attempts);
            saveRetryAttempts(attempts);
        }
    }

    void initiateMagicPairing()
    {
        if (!socket || !socket->isOpen())
        {
            LOG_ERROR("Socket nicht offen, Magic Pairing kann nicht gestartet werden");
            return;
        }

        writePacketToSocket(AirPodsPackets::MagicPairing::REQUEST_MAGIC_CLOUD_KEYS, "Magic Pairing packet written: ");
    }

    void setAdaptiveNoiseLevel(int level)
    {
        level = qBound(0, level, 100);
        if (m_deviceInfo->adaptiveNoiseLevel() != level && m_deviceInfo->adaptiveModeActive())
        {
            QByteArray packet = AirPodsPackets::AdaptiveNoise::getPacket(level);
            writePacketToSocket(packet, "Adaptive noise level packet written: ");
            m_deviceInfo->setAdaptiveNoiseLevel(level);
        }
    }

    void renameAirPods(const QString &newName)
    {
        if (newName.isEmpty())
        {
            LOG_WARN("Cannot set empty name");
            return;
        }
        if (newName.size() > 32)
        {
            LOG_WARN("Name is too long, must be 32 characters or less");
            return;
        }
        if (newName == m_deviceInfo->deviceName())
        {
            LOG_INFO("Name is already set to: " << newName);
            return;
        }

        QByteArray packet = AirPodsPackets::Rename::getPacket(newName);
        if (writePacketToSocket(packet, "Rename packet written: "))
        {
            LOG_INFO("Sent rename command for new name: " << newName);
            m_deviceInfo->setDeviceName(newName);
        }
        else
        {
            LOG_ERROR("Failed to send rename command: socket not open");
        }
    }

    void setEarDetectionBehavior(int behavior)
    {
        if (behavior == earDetectionBehavior())
        {
            LOG_INFO("Ear detection behavior is already set to: " << behavior);
            return;
        }

        mediaController->setEarDetectionBehavior(static_cast<MediaController::EarDetectionBehavior>(behavior));
        saveEarDetectionSettings();
        emit earDetectionBehaviorChanged(behavior);
    }

    void setCrossDeviceEnabled(bool enabled)
    {
        if (CrossDevice.isEnabled == enabled)
        {
            LOG_INFO("Cross-device feature is already " << (enabled ? "enabled" : "disabled"));
            return;
        }

        CrossDevice.isEnabled = enabled;
        saveCrossDeviceEnabled();
        connectToPhone();
        emit crossDeviceEnabledChanged(enabled);
    }

    void setPhoneMac(const QString &mac)
    {
        if (mac.isEmpty()) {
            LOG_WARN("Empty MAC provided, ignoring");
            m_phoneMacStatus = QStringLiteral("No MAC provided (ignoring)");
            emit phoneMacStatusChanged();
            return;
        }

        // Basic MAC address validation (accepts formats like AA:BB:CC:DD:EE:FF, AABBCCDDEEFF, AA-BB-CC-DD-EE-FF)
        QRegularExpression re("^([0-9A-Fa-f]{2}([-:]?)){5}[0-9A-Fa-f]{2}$");
        if (!re.match(mac).hasMatch()) {
            LOG_ERROR("Invalid MAC address format: " << mac);
            m_phoneMacStatus = QStringLiteral("Invalid MAC: ") + mac;
            emit phoneMacStatusChanged();
            return;
        }

        // Set environment variable for the running process
        qputenv("PHONE_MAC_ADDRESS", mac.toUtf8());
        LOG_INFO("PHONE_MAC_ADDRESS environment variable set to: " << mac);

        m_phoneMacStatus = QStringLiteral("Updated MAC: ") + mac;
        emit phoneMacStatusChanged();

        // Update QML context property so UI placeholders reflect the new value
        if (parent) {
            parent->rootContext()->setContextProperty("PHONE_MAC_ADDRESS", mac);
        }

        // If a phone socket exists, restart connection using the new MAC
        if (phoneSocket && phoneSocket->isOpen()) {
            phoneSocket->close();
            phoneSocket->deleteLater();
            phoneSocket = nullptr;
        }
        connectToPhone();
    }

    void updatePhoneMacStatus(const QString &status)
    {
        m_phoneMacStatus = status;
        emit phoneMacStatusChanged();
    }

    void setHearingAidEnabled(bool enabled)
    {
        LOG_INFO("Setting hearing aid to: " << (enabled ? "enabled" : "disabled"));
        QByteArray packet = enabled ? AirPodsPackets::HearingAid::ENABLED
                                    : AirPodsPackets::HearingAid::DISABLED;

        writePacketToSocket(packet, "Hearing aid packet written: ");
        m_deviceInfo->setHearingAidEnabled(enabled);
    }

    void setAutoSwitchEnabled(bool enabled)
    {
        if (m_smartRouting->isEnabled() == enabled)
            return;

        m_smartRouting->setEnabled(enabled);
        saveAutoSwitchEnabled(enabled);
        emit autoSwitchEnabledChanged(enabled);
    }

    void setUnlimitedDevicesMode(bool enabled)
    {
        if (m_unlimitedDevicesMode == enabled)
            return;
        m_unlimitedDevicesMode = enabled;
        m_settings->setValue("smartrouting/unlimitedDevices", enabled);
        emit unlimitedDevicesModeChanged(enabled);
    }

    void setAutoReleaseIdleSlot(bool enabled)
    {
        if (m_autoReleaseIdleSlot == enabled)
            return;
        m_autoReleaseIdleSlot = enabled;
        m_settings->setValue("smartrouting/autoReleaseIdleSlot", enabled);
        if (!enabled)
            m_idleSlotReleaseTimer->stop();
        emit autoReleaseIdleSlotChanged(enabled);
    }

    void setShowCasePopup(bool enabled)
    {
        if (m_showCasePopup == enabled) return;
        m_showCasePopup = enabled;
        m_settings->setValue("case/showPopup", enabled);
        emit showCasePopupChanged(enabled);
    }

    void setAutoConnectOnCaseOpen(bool enabled)
    {
        if (m_autoConnectOnCaseOpen == enabled) return;
        m_autoConnectOnCaseOpen = enabled;
        m_settings->setValue("case/autoConnectOnOpen", enabled);
        emit autoConnectOnCaseOpenChanged(enabled);
    }

    void setPauseOnCaseClose(bool enabled)
    {
        if (m_pauseOnCaseClose == enabled) return;
        m_pauseOnCaseClose = enabled;
        m_settings->setValue("case/pauseOnClose", enabled);
        emit pauseOnCaseCloseChanged(enabled);
    }

    void setStemTrackControlEnabled(bool enabled)
    {
        if (m_stemTrackControlEnabled == enabled) return;
        m_stemTrackControlEnabled = enabled;
        m_settings->setValue("controls/stemTrackControl", enabled);
        emit stemTrackControlEnabledChanged(enabled);
        if (areAirpodsConnected())
        {
            writePacketToSocket(
                AirPodsPackets::StemConfig::getPacket(enabled ? 0x06 : 0x00),
                "Stem config packet written: ");
        }
    }

    void setMicMode(int mode)
    {
        mode = qBound(0, mode, 2);
        if (m_deviceInfo->micMode() == mode) return;
        writePacketToSocket(AirPodsPackets::MicMode::getPacket(static_cast<quint8>(mode)), "Mic mode packet written: ");
        m_deviceInfo->setMicMode(mode);
    }

    void setPressSpeed(int speed)
    {
        speed = qBound(0, speed, 2);
        if (m_deviceInfo->pressSpeed() == speed) return;
        writePacketToSocket(AirPodsPackets::DoubleClickInterval::getPacket(static_cast<quint8>(speed)), "Press speed packet written: ");
        m_deviceInfo->setPressSpeed(speed);
    }

    void setPressHoldDuration(int duration)
    {
        duration = qBound(0, duration, 2);
        if (m_deviceInfo->pressHoldDuration() == duration) return;
        writePacketToSocket(AirPodsPackets::ClickHoldInterval::getPacket(static_cast<quint8>(duration)), "Press & hold duration packet written: ");
        m_deviceInfo->setPressHoldDuration(duration);
    }

    void toggleListeningModeCycleBit(int bit)
    {
        int current = m_deviceInfo->listeningModeCycleMask();
        int next = (current & bit) ? (current & ~bit) : (current | bit);
        int enabledCount = ((next & 0x01) ? 1 : 0) + ((next & 0x02) ? 1 : 0) +
                           ((next & 0x04) ? 1 : 0) + ((next & 0x08) ? 1 : 0);
        if (enabledCount < 2)
        {
            LOG_WARN("At least 2 listening modes must remain enabled for Press & Hold cycle");
            return;
        }
        writePacketToSocket(AirPodsPackets::ListeningModeConfigs::getPacket(static_cast<quint8>(next)), "Listening mode cycle config written: ");
        m_deviceInfo->setListeningModeCycleMask(next);
    }

    void setToneVolume(int volume)
    {
        volume = qBound(0, volume, 100);
        if (m_deviceInfo->toneVolume() == volume) return;
        writePacketToSocket(AirPodsPackets::ChimeVolume::getPacket(static_cast<quint8>(volume)), "Tone volume packet written: ");
        m_deviceInfo->setToneVolume(volume);
    }

    void setVolumeSwipeEnabled(bool enabled)
    {
        if (m_deviceInfo->volumeSwipeEnabled() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::VolumeSwipe::ENABLED : AirPodsPackets::VolumeSwipe::DISABLED,
            "Volume swipe mode packet written: ");
        m_deviceInfo->setVolumeSwipeEnabled(enabled);
    }

    void setVolumeSwipeSpeed(int speed)
    {
        speed = qBound(1, speed, 3);
        if (m_deviceInfo->volumeSwipeSpeed() == speed) return;
        writePacketToSocket(AirPodsPackets::VolumeSwipe::getIntervalPacket(static_cast<quint8>(speed)), "Volume swipe speed packet written: ");
        m_deviceInfo->setVolumeSwipeSpeed(speed);
    }

    void setAdaptiveVolume(bool enabled)
    {
        if (m_deviceInfo->adaptiveVolume() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::AdaptiveVolume::ENABLED : AirPodsPackets::AdaptiveVolume::DISABLED,
            "Adaptive volume packet written: ");
        m_deviceInfo->setAdaptiveVolume(enabled);
    }

    void setAllowOffOption(bool enabled)
    {
        if (m_deviceInfo->allowOffOption() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::AllowOffOption::ENABLED : AirPodsPackets::AllowOffOption::DISABLED,
            "Allow Off listening mode packet written: ");
        m_deviceInfo->setAllowOffOption(enabled);
    }

    void setSleepDetection(bool enabled)
    {
        if (m_deviceInfo->sleepDetection() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::SleepDetection::ENABLED : AirPodsPackets::SleepDetection::DISABLED,
            "Sleep detection packet written: ");
        m_deviceInfo->setSleepDetection(enabled);
    }

    void setInCaseTone(bool enabled)
    {
        if (m_deviceInfo->inCaseTone() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::InCaseTone::ENABLED : AirPodsPackets::InCaseTone::DISABLED,
            "In-case tone packet written: ");
        m_deviceInfo->setInCaseTone(enabled);
    }

    void setPpeEnabled(bool enabled)
    {
        if (m_deviceInfo->ppeEnabled() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::PpeToggle::ENABLED : AirPodsPackets::PpeToggle::DISABLED,
            "Loud sound reduction (PPE) packet written: ");
        m_deviceInfo->setPpeEnabled(enabled);
    }

    void setPpeCapLevel(int db)
    {
        db = qBound(75, db, 100);
        m_settings->setValue("audio/ppeCapLevel", db);
        m_soundLevelMonitor->setCapLevelDb(db);
        if (m_deviceInfo->ppeCapLevel() != db)
        {
            m_deviceInfo->setPpeCapLevel(db);
        }
        if (areAirpodsConnected())
        {
            writePacketToSocket(
                AirPodsPackets::PpeCapLevel::getPacket(static_cast<quint8>(db)),
                "Loud sound cap (PPE 0x38) packet written: ");
        }
    }

    void setHardwareSplEnabled(bool enabled)
    {
        if (m_hardwareSplEnabled == enabled) return;
        m_hardwareSplEnabled = enabled;
        m_settings->setValue("audio/hardwareSpl", enabled);
        emit hardwareSplEnabledChanged(enabled);
        if (areAirpodsConnected())
        {
            writePacketToSocket(
                AirPodsPackets::SoundPressure::createSplSubscriptionPacket(++m_rtBuddySeq, enabled ? 500000u : 0u),
                "RTBuddy SPL0 subscription packet written: ");
        }
    }

    void setDynamicEndOfCharge(bool enabled)
    {
        if (m_deviceInfo->dynamicEndOfCharge() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::DynamicEndOfCharge::ENABLED : AirPodsPackets::DynamicEndOfCharge::DISABLED,
            "Optimized charge limit packet written: ");
        m_deviceInfo->setDynamicEndOfCharge(enabled);
    }

    void setCallControlsFlipped(bool flipped)
    {
        if (m_deviceInfo->callControlsFlipped() == flipped) return;
        writePacketToSocket(
            AirPodsPackets::CallManagement::getPacket(flipped),
            "Call management config packet written: ");
        m_deviceInfo->setCallControlsFlipped(flipped);
    }

    void setHwEarDetection(bool enabled)
    {
        if (m_deviceInfo->hwEarDetection() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::EarDetectionConfig::ENABLED : AirPodsPackets::EarDetectionConfig::DISABLED,
            "Hardware ear detection packet written: ");
        m_deviceInfo->setHwEarDetection(enabled);
    }

    void setHwAutoConnect(bool enabled)
    {
        if (m_deviceInfo->hwAutoConnect() == enabled) return;
        writePacketToSocket(
            enabled ? AirPodsPackets::AutomaticConnectionConfig::ENABLED : AirPodsPackets::AutomaticConnectionConfig::DISABLED,
            "Automatic connection config packet written: ");
        m_deviceInfo->setHwAutoConnect(enabled);
    }

    void connectSavedAirPods()
    {
        const QString addr = m_deviceInfo->savedBluetoothAddress();
        if (addr.isEmpty())
        {
            LOG_WARN("No saved AirPods Bluetooth address available to connect");
            return;
        }
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastAutoConnectAttemptMs < 5000)
        {
            LOG_DEBUG("Skipping duplicate connect attempt within 5s cooldown");
            return;
        }
        m_lastAutoConnectAttemptMs = now;
        LOG_INFO("Connecting to saved AirPods asynchronously via bluetoothctl: " << addr);
        QProcess::startDetached(QStringLiteral("bluetoothctl"), QStringList{QStringLiteral("connect"), addr});
    }

    void triggerCasePopup()
    {
        emit showCasePopupRequested();
    }

    void takeOverAudio(bool reverse = false)
    {
        m_idleSlotReleaseTimer->stop();
        if (areAirpodsConnected())
        {
            m_smartRouting->requestTakeOver(/*manual=*/true, /*reverse=*/reverse, /*budsInEar=*/true);
        }
        else if (!m_deviceInfo->savedBluetoothAddress().isEmpty())
        {
            LOG_INFO("AirPods not currently connected on Classic BT; reconnecting for 3+-device takeover");
            m_pendingTakeOverAfterConnect = true;
            m_pendingTakeOverReverse = reverse;
            m_pendingTakeOverTimer->start();
            connectSavedAirPods();
        }
        else
        {
            LOG_WARN("Cannot switch audio: no saved AirPods Bluetooth address");
        }
    }

    bool writePacketToSocket(const QByteArray &packet, const QString &logMessage)
    {
        if (socket && socket->isOpen())
        {
            if (m_txQueue.isEmpty() && !m_txTimer->isActive())
            {
                socket->write(packet);
                LOG_DEBUG(logMessage << packet.toHex());
                m_txTimer->start();
            }
            else
            {
                m_txQueue.enqueue({packet, logMessage});
            }
            return true;
        }
        else
        {
            LOG_ERROR("Socket is not open, cannot write packet");
            return false;
        }
    }

    void flushNextPacket()
    {
        if (m_txQueue.isEmpty())
            return;

        if (!socket || !socket->isOpen())
        {
            m_txQueue.clear();
            return;
        }

        const auto next = m_txQueue.dequeue();
        socket->write(next.first);
        LOG_DEBUG(next.second << next.first.toHex());
        if (!m_txQueue.isEmpty())
        {
            m_txTimer->start();
        }
    }

    bool loadCrossDeviceEnabled() { return m_settings->value("crossdevice/enabled", false).toBool(); }
    void saveCrossDeviceEnabled() { m_settings->setValue("crossdevice/enabled", CrossDevice.isEnabled); }

    bool loadAutoSwitchEnabled() const { return m_settings->value("smartrouting/enabled", true).toBool(); }
    void saveAutoSwitchEnabled(bool enabled) { m_settings->setValue("smartrouting/enabled", enabled); }

    bool loadShowCasePopup() const { return m_settings->value("case/showPopup", true).toBool(); }
    bool loadAutoConnectOnCaseOpen() const { return m_settings->value("case/autoConnectOnOpen", true).toBool(); }
    bool loadPauseOnCaseClose() const { return m_settings->value("case/pauseOnClose", true).toBool(); }
    bool loadStemTrackControlEnabled() const { return m_settings->value("controls/stemTrackControl", false).toBool(); }

    int loadEarDetectionSettings() { return m_settings->value("earDetection/setting", MediaController::EarDetectionBehavior::PauseWhenOneRemoved).toInt(); }
    void saveEarDetectionSettings() { m_settings->setValue("earDetection/setting", mediaController->getEarDetectionBehavior()); }

    bool loadNotificationsEnabled() const { return m_settings->value("notifications/enabled", true).toBool(); }
    void saveNotificationsEnabled(bool enabled) { m_settings->setValue("notifications/enabled", enabled); }

    int loadRetryAttempts() const { return m_settings->value("bluetooth/retryAttempts", 3).toInt(); }
    void saveRetryAttempts(int attempts) { m_settings->setValue("bluetooth/retryAttempts", attempts); }

    void onSystemGoingToSleep()
    {
        if (m_bleManager->isScanning())
        {
            LOG_INFO("Stopping BLE scan before going to sleep");
            m_bleManager->stopScan();
        }
    }
    void onSystemWakingUp()
    {
        LOG_INFO("System is waking up, starting ble scan");
        m_bleManager->startScan();

        // Check if AirPods are already connected and activate A2DP profile
        if (areAirpodsConnected() && m_deviceInfo && !m_deviceInfo->bluetoothAddress().isEmpty())
        {
            LOG_INFO("AirPods already connected after wake-up, re-activating A2DP profile");
            mediaController->setConnectedDeviceMacAddress(m_deviceInfo->bluetoothAddress().replace(":", "_"));

            // Always activate A2DP profile after system wake since the profile might have been lost
            QTimer::singleShot(1000, this, [this]()
            {
                if (m_smartRouting->shouldActivateAudioOnEarDetection()) {
                    mediaController->activateA2dpProfile();
                    LOG_INFO("A2DP profile activation attempted after system wake-up");
                }
            });
        }

        // Also check for already connected devices via BlueZ
        monitor->checkAlreadyConnectedDevices();
    }

private slots:
    void onTrayIconActivated()
    {
        QQuickWindow *window = qobject_cast<QQuickWindow *>(
            QGuiApplication::topLevelWindows().constFirst());
        if (window)
        {
            window->show();
            window->raise();
            window->requestActivate();
        }
    }

    void onOpenApp()
    {
        QObject *rootObject = parent->rootObjects().first();
        if (rootObject) {
            QMetaObject::invokeMethod(rootObject, "reopen", Q_ARG(QVariant, "app"));
        }
        else
        {
            loadMainModule();
        }
    }

    void onOpenSettings()
    {
        QObject *rootObject = parent->rootObjects().first();
        if (rootObject) {
            QMetaObject::invokeMethod(rootObject, "reopen", Q_ARG(QVariant, "settings"));
        }
        else
        {
            loadMainModule();
        }
    }

    void sendHandshake() {
        LOG_INFO("Connected to device, sending initial packets");
        writePacketToSocket(AirPodsPackets::Connection::HANDSHAKE, "Handshake packet written: ");
    }

    void bluezDeviceConnected(const QString &address, const QString &name)
    {
        if (!address.isEmpty())
        {
            QString formattedAddress = address;
            formattedAddress = formattedAddress.replace(":", "_");
            mediaController->setConnectedDeviceMacAddress(formattedAddress);
        }

        QBluetoothDeviceInfo device(QBluetoothAddress(address), name, 0);
        connectToDevice(device);

        // After system reboot, AirPods might be connected but A2DP profile not active
        // Attempt to activate A2DP profile after a delay to ensure connection is established
        QTimer::singleShot(2000, this, [this, address]()
        {
            if (!address.isEmpty())
            {
                QString formattedAddress = address;
                formattedAddress = formattedAddress.replace(":", "_");
                mediaController->setConnectedDeviceMacAddress(formattedAddress);
                if (m_smartRouting->shouldActivateAudioOnEarDetection()) {
                    mediaController->activateA2dpProfile();
                    LOG_INFO("A2DP profile activation attempted for newly connected device");
                }
            }
        });
    }

    void onDeviceDisconnected(const QBluetoothAddress &address)
    {
        LOG_INFO("Device disconnected: " << address.toString());
        m_txTimer->stop();
        m_txQueue.clear();
        m_notificationsRequested = false;
        m_connectRetryCount = 0;
        if (socket)
        {
            LOG_WARN("Socket is still open, closing it");
            socket->close();
            socket = nullptr;
        }
        if (phoneSocket && phoneSocket->isOpen())
        {
            phoneSocket->write(AirPodsPackets::Connection::AIRPODS_DISCONNECTED);
            LOG_DEBUG("AIRPODS_DISCONNECTED packet written: " << AirPodsPackets::Connection::AIRPODS_DISCONNECTED.toHex());
        }

        // Clear the device name and model (preserve learned multi-device peer names across 3+ device slot hops)
        m_idleSlotReleaseTimer->stop();
        m_soundLevelMonitor->stopMonitoring();
        m_smartRouting->resetConnectionState();
        m_deviceInfo->reset();
        m_bleManager->startScan();
        emit airPodsStatusChanged();

        // Show system notification
        trayManager->showNotification(
            tr("AirPods Disconnected"),
            tr("Your AirPods have been disconnected"));
        trayManager->resetTrayIcon();
    }

    void bluezDeviceDisconnected(const QString &address, const QString &name)
    {
        if (address == m_deviceInfo->bluetoothAddress())
        {
            onDeviceDisconnected(QBluetoothAddress(address));
        } else {
            LOG_WARN("Disconnected device does not match connected device: " << address << " != " << m_deviceInfo->bluetoothAddress());
        }
    }

    void parseMetadata(const QByteArray &data)
    {
        // Verify the data starts with the METADATA header
        if (!data.startsWith(AirPodsPackets::Parse::METADATA))
        {
            LOG_ERROR("Invalid metadata packet: Incorrect header");
            return;
        }

        int pos = AirPodsPackets::Parse::METADATA.size(); // Start after the header

        // Check if there is enough data to skip the initial bytes (based on example structure)
        if (data.size() < pos + 6)
        {
            LOG_ERROR("Metadata packet too short to parse initial bytes");
            return;
        }
        pos += 6; // Skip 6 bytes after the header as per example structure

        auto extractString = [&data, &pos]() -> QString
        {
            if (pos >= data.size())
            {
                return QString();
            }
            int start = pos;
            while (pos < data.size() && data.at(pos) != '\0')
            {
                ++pos;
            }
            QString str = QString::fromUtf8(data.mid(start, pos - start));
            if (pos < data.size())
            {
                ++pos; // Move past the null terminator
            }
            return str;
        };

        m_deviceInfo->setDeviceName(extractString());
        m_deviceInfo->setModelNumber(extractString());
        m_deviceInfo->setManufacturer(extractString());

        m_deviceInfo->setModel(parseModelNumber(m_deviceInfo->modelNumber()));
        emit modelChanged();

        // Log extracted metadata
        LOG_INFO("Parsed AirPods metadata:");
        LOG_INFO("Device Name: " << m_deviceInfo->deviceName());
        LOG_INFO("Model Number: " << m_deviceInfo->modelNumber());
        LOG_INFO("Manufacturer: " << m_deviceInfo->manufacturer());
    }

    QString getEarStatus(char value)
    {
        return (value == 0x00) ? "In Ear" : (value == 0x01) ? "Out of Ear"
                                                            : "In case";
    }

    void connectToDevice(const QBluetoothDeviceInfo &device)
    {
        if (socket && socket->isOpen() && socket->peerAddress() == device.address())
        {
            LOG_INFO("Already connected to the device: " << device.name());
            return;
        }

        LOG_INFO("Connecting to device: " << device.name());

        // Clean up any existing socket
        if (socket)
        {
            socket->close();
            socket->deleteLater();
            socket = nullptr;
        }

        QBluetoothSocket *localSocket = new QBluetoothSocket(QBluetoothServiceInfo::L2capProtocol);
        socket = localSocket;

        // Connection handler
        auto handleConnection = [this, localSocket]()
        {
            m_notificationsRequested = false;
            m_connectRetryCount = 0;
            connect(localSocket, &QBluetoothSocket::readyRead, this, [this, localSocket]()
                    {
            QByteArray data = localSocket->readAll();
            const QList<QByteArray> packets = AirPodsPackets::Parse::splitAacpPackets(data);
            for (const QByteArray &pkt : packets)
            {
                QMetaObject::invokeMethod(this, "parseData", Qt::QueuedConnection, Q_ARG(QByteArray, pkt));
                QMetaObject::invokeMethod(this, "relayPacketToPhone", Qt::QueuedConnection, Q_ARG(QByteArray, pkt));
            } });
            sendHandshake();
        };

        // Error handler with retry (only while BlueZ device is still connected)
        auto handleError = [this, device, localSocket](QBluetoothSocket::SocketError error)
        {
            LOG_ERROR("Socket error: " << error << ", " << localSocket->errorString());

            if (localSocket != socket)
                return;

            QBluetoothLocalDevice localDev;
            if (!localDev.connectedDevices().contains(device.address()))
            {
                LOG_INFO("AirPods no longer connected at BlueZ level; stopping L2CAP retries");
                m_connectRetryCount = 0;
                return;
            }

            if (m_connectRetryCount < m_retryAttempts)
            {
                m_connectRetryCount++;
                LOG_INFO("Retrying connection (attempt " << m_connectRetryCount << ")");
                QTimer::singleShot(1500, this, [this, device]()
                                   { connectToDevice(device); });
            }
            else
            {
                LOG_ERROR("Failed to connect after " << m_retryAttempts << " attempts");
                m_connectRetryCount = 0;
            }
        };

        connect(localSocket, &QBluetoothSocket::connected, this, handleConnection);
        connect(localSocket, QOverload<QBluetoothSocket::SocketError>::of(&QBluetoothSocket::errorOccurred),
                this, handleError);

        localSocket->connectToService(device.address(), QBluetoothUuid("74ec2172-0bad-4d01-8f77-997b2be0722a"));
        m_deviceInfo->setBluetoothAddress(device.address().toString());
        mediaController->setConnectedDeviceMacAddress(device.address().toString().replace(":", "_"));
        notifyAndroidDevice();
    }

    void parseData(const QByteArray &data)
    {
        LOG_DEBUG("Received: " << data.toHex());

        if (data.startsWith(AirPodsPackets::Parse::HANDSHAKE_ACK))
        {
            writePacketToSocket(AirPodsPackets::Connection::SET_SPECIFIC_FEATURES, "Set specific features packet written: ");
            // Fallback in case this AirPods model/firmware does not emit FEATURES_ACK (0x2B)
            QTimer::singleShot(600, this, [this]() {
                if (areAirpodsConnected() && !m_notificationsRequested) {
                    requestNotificationsAndCapabilities();
                }
            });
        }
        else if (data.startsWith(AirPodsPackets::Parse::FEATURES_ACK))
        {
            if (!m_notificationsRequested) {
                requestNotificationsAndCapabilities();
            }
        }
        // Apple Multi-Device / Smart Routing packets (OwnsConnection, ConnectedDevices, AudioSource, SmartRoutingResp)
        else if (m_smartRouting->handlePacket(data))
        {
            if (m_pendingTakeOverAfterConnect && data.startsWith(AirPodsPackets::SmartRouting::CONNECTED_DEVICES_HEADER))
            {
                completePendingTakeOver();
            }
            return;
        }
        // Magic Cloud Keys Response
        else if (data.startsWith(AirPodsPackets::MagicPairing::MAGIC_CLOUD_KEYS_HEADER))
        {
            auto keys = AirPodsPackets::MagicPairing::parseMagicCloudKeysPacket(data);
            LOG_INFO("Received Magic Cloud Keys:");
            LOG_INFO("MagicAccIRK: " << keys.magicAccIRK.toHex());
            LOG_INFO("MagicAccEncKey: " << keys.magicAccEncKey.toHex());

            // Store the keys
            m_deviceInfo->setMagicAccIRK(keys.magicAccIRK);
            m_deviceInfo->setMagicAccEncKey(keys.magicAccEncKey);
            m_bleManager->setIrk(keys.magicAccIRK);
            m_deviceInfo->saveToSettings(*m_settings);
        }
        // Get CA state
        else if (data.startsWith(AirPodsPackets::ConversationalAwareness::HEADER)) {
            if (auto result = AirPodsPackets::ConversationalAwareness::parseState(data))
            {
                m_deviceInfo->setConversationalAwareness(result.value());
                LOG_INFO("Conversational awareness state received: " << m_deviceInfo->conversationalAwareness());
            }
        }
        // Hearing Aid state
        else if (data.startsWith(AirPodsPackets::HearingAid::HEADER)) {
            if (auto result = AirPodsPackets::HearingAid::parseState(data))
            {
                m_deviceInfo->setHearingAidEnabled(result.value());
                LOG_INFO("Hearing aid state received: " << m_deviceInfo->hearingAidEnabled());
            }
        }
        // Noise Control Mode
        else if (data.size() == 11 && data.startsWith(AirPodsPackets::NoiseControl::HEADER))
        {
            if (auto value = AirPodsPackets::NoiseControl::parseMode(data))
            {
                m_deviceInfo->setNoiseControlMode(value.value());
                LOG_INFO("Noise control mode received: " << m_deviceInfo->noiseControlMode());
            }
        }
        // Ear Detection
        else if (data.size() == 8 && data.startsWith(AirPodsPackets::Parse::EAR_DETECTION))
        {
            m_deviceInfo->getEarDetection()->parseData(data);
            mediaController->handleEarDetection(
                m_deviceInfo->getEarDetection(),
                m_smartRouting->shouldActivateAudioOnEarDetection());
        }
        // Battery Status
        else if ((data.size() == 22 || data.size() == 12) && data.startsWith(AirPodsPackets::Parse::BATTERY_STATUS))
        {
            m_deviceInfo->getBattery()->parsePacket(data);
            m_deviceInfo->updateBatteryStatus();
            LOG_INFO("Battery status: " << m_deviceInfo->batteryStatus());
        }
        // Conversational Awareness Data
        else if (data.size() == 10 && data.startsWith(AirPodsPackets::ConversationalAwareness::DATA_HEADER))
        {
            LOG_INFO("Received conversational awareness data");
            mediaController->handleConversationalAwareness(data);
        }
        else if (data.startsWith(AirPodsPackets::Parse::METADATA))
        {
            parseMetadata(data);
            initiateMagicPairing();
            m_deviceInfo->saveToSettings(*m_settings);
            mediaController->setConnectedDeviceMacAddress(m_deviceInfo->bluetoothAddress().replace(":", "_"));
            if (m_pendingTakeOverAfterConnect)
            {
                completePendingTakeOver();
            }
            else if (m_deviceInfo->getEarDetection()->oneOrMorePodsInEar() &&
                     m_smartRouting->shouldActivateAudioOnEarDetection()) // AirPods get added as output device only after this
            {
                mediaController->activateA2dpProfile();
            }
            emit airPodsStatusChanged();
        }
        else if (data.startsWith(AirPodsPackets::OneBudANCMode::HEADER)) {
            if (auto value = AirPodsPackets::OneBudANCMode::parseState(data))
            {
                m_deviceInfo->setOneBudANCMode(value.value());
                LOG_INFO("One Bud ANC mode received: " << m_deviceInfo->oneBudANCMode());
            }
        }
        else if (data.startsWith(AirPodsPackets::AdaptiveNoise::HEADER)) {
            if (auto level = AirPodsPackets::AdaptiveNoise::parseLevel(data))
            {
                m_deviceInfo->setAdaptiveNoiseLevel(level.value());
            }
        }
        else if (data.startsWith(AirPodsPackets::MicMode::HEADER)) {
            if (auto mode = AirPodsPackets::MicMode::parseMode(data))
                m_deviceInfo->setMicMode(mode.value());
        }
        else if (data.startsWith(AirPodsPackets::DoubleClickInterval::HEADER)) {
            if (auto val = AirPodsPackets::DoubleClickInterval::parseValue(data))
                m_deviceInfo->setPressSpeed(val.value());
        }
        else if (data.startsWith(AirPodsPackets::ClickHoldInterval::HEADER)) {
            if (auto val = AirPodsPackets::ClickHoldInterval::parseValue(data))
                m_deviceInfo->setPressHoldDuration(val.value());
        }
        else if (data.startsWith(AirPodsPackets::ListeningModeConfigs::HEADER)) {
            if (auto mask = AirPodsPackets::ListeningModeConfigs::parseBitmask(data))
                m_deviceInfo->setListeningModeCycleMask(mask.value());
        }
        else if (data.startsWith(AirPodsPackets::ChimeVolume::HEADER)) {
            if (auto vol = AirPodsPackets::ChimeVolume::parseVolume(data))
                m_deviceInfo->setToneVolume(vol.value());
        }
        else if (data.startsWith(AirPodsPackets::VolumeSwipe::HEADER)) {
            if (auto enabled = AirPodsPackets::VolumeSwipe::parseState(data))
                m_deviceInfo->setVolumeSwipeEnabled(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::VolumeSwipe::INTERVAL_HEADER)) {
            if (auto speed = AirPodsPackets::VolumeSwipe::parseInterval(data))
                m_deviceInfo->setVolumeSwipeSpeed(speed.value());
        }
        else if (data.startsWith(AirPodsPackets::AdaptiveVolume::HEADER)) {
            if (auto enabled = AirPodsPackets::AdaptiveVolume::parseState(data))
                m_deviceInfo->setAdaptiveVolume(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::AllowOffOption::HEADER)) {
            if (auto enabled = AirPodsPackets::AllowOffOption::parseState(data))
                m_deviceInfo->setAllowOffOption(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::SleepDetection::HEADER)) {
            if (auto enabled = AirPodsPackets::SleepDetection::parseState(data))
                m_deviceInfo->setSleepDetection(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::InCaseTone::HEADER)) {
            if (auto enabled = AirPodsPackets::InCaseTone::parseState(data))
                m_deviceInfo->setInCaseTone(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::PpeToggle::HEADER)) {
            if (auto enabled = AirPodsPackets::PpeToggle::parseState(data))
                m_deviceInfo->setPpeEnabled(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::PpeCapLevel::HEADER)) {
            if (auto db = AirPodsPackets::PpeCapLevel::parseLevel(data))
            {
                m_deviceInfo->setPpeCapLevel(db.value());
                m_soundLevelMonitor->setCapLevelDb(db.value());
                LOG_INFO("PPE Cap Level received: " << db.value() << " dB");
            }
        }
        else if (data.startsWith(AirPodsPackets::SoundPressure::RTBUDDY_HEADER)) {
            if (auto spl = AirPodsPackets::SoundPressure::parseSplTelemetry(data))
            {
                LOG_DEBUG("Received RTBuddy SPL0 seq=" << spl->seq
                          << " raw=" << spl->rawPayload.toHex());
                if (spl->dbSpl.has_value())
                {
                    m_soundLevelMonitor->reportHardwareSpl(spl->dbSpl.value());
                }
            }
        }
        else if (data.startsWith(AirPodsPackets::DynamicEndOfCharge::HEADER)) {
            if (auto enabled = AirPodsPackets::DynamicEndOfCharge::parseState(data))
                m_deviceInfo->setDynamicEndOfCharge(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::CallManagement::HEADER)) {
            if (auto flipped = AirPodsPackets::CallManagement::parseFlipped(data))
                m_deviceInfo->setCallControlsFlipped(flipped.value());
        }
        else if (data.startsWith(AirPodsPackets::EarDetectionConfig::HEADER)) {
            if (auto enabled = AirPodsPackets::EarDetectionConfig::parseState(data))
                m_deviceInfo->setHwEarDetection(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::AutomaticConnectionConfig::HEADER)) {
            if (auto enabled = AirPodsPackets::AutomaticConnectionConfig::parseState(data))
                m_deviceInfo->setHwAutoConnect(enabled.value());
        }
        else if (data.startsWith(AirPodsPackets::StemPress::HEADER)) {
            if (auto ev = AirPodsPackets::StemPress::parsePacket(data))
            {
                LOG_INFO("Received Stem Press: type=" << static_cast<int>(ev->pressType)
                         << " bud=" << static_cast<int>(ev->bud));
                if (m_stemTrackControlEnabled)
                {
                    if (ev->pressType == AirPodsPackets::StemPress::PressType::DoublePress)
                        mediaController->nextTrack();
                    else if (ev->pressType == AirPodsPackets::StemPress::PressType::TriplePress)
                        mediaController->previousTrack();
                }
            }
        }
        else
        {
            LOG_DEBUG("Unrecognized packet format: " << data.toHex());
        }
    }

    void requestNotificationsAndCapabilities()
    {
        m_notificationsRequested = true;
        writePacketToSocket(AirPodsPackets::Connection::REQUEST_NOTIFICATIONS, "Request notifications packet written: ");
        writePacketToSocket(AirPodsPackets::Connection::HOST_CAPABILITIES, "Host capabilities packet written: ");

        if (m_stemTrackControlEnabled)
        {
            writePacketToSocket(AirPodsPackets::StemConfig::getPacket(0x06), "Stem config packet written: ");
        }
        if (m_hardwareSplEnabled)
        {
            writePacketToSocket(
                AirPodsPackets::SoundPressure::createSplSubscriptionPacket(++m_rtBuddySeq, 500000u),
                "RTBuddy SPL0 subscription packet written: ");
        }

        QTimer::singleShot(2000, this, [this]() {
            if (areAirpodsConnected() && m_deviceInfo->batteryStatus().isEmpty()) {
                writePacketToSocket(AirPodsPackets::Connection::REQUEST_NOTIFICATIONS, "Request notifications packet written: ");
            }
        });
    }

    void syncTrayConnectionStatus()
    {
        trayManager->updateConnectionStatus(
            areAirpodsConnected(),
            m_deviceInfo->deviceName(),
            ownsConnection(),
            otherConnectedDevicesSummary());
    }

    void completePendingTakeOver()
    {
        if (!m_pendingTakeOverAfterConnect)
            return;

        const bool reverse = m_pendingTakeOverReverse;
        m_pendingTakeOverAfterConnect = false;
        m_pendingTakeOverReverse = false;
        m_pendingTakeOverTimer->stop();

        LOG_INFO("Completing pending 3+-device takeover after Classic BT reconnect (reverse=" << reverse << ")");
        QTimer::singleShot(350, this, [this, reverse]() {
            if (areAirpodsConnected())
            {
                m_smartRouting->requestTakeOver(/*manual=*/true, /*reverse=*/reverse, /*budsInEar=*/true);
            }
        });
    }

    void releaseIdleBluetoothSlot()
    {
        if (!m_autoReleaseIdleSlot || !areAirpodsConnected())
            return;

        if (ownsConnection())
        {
            LOG_DEBUG("We own connection; cancelling idle BT slot release");
            return;
        }

        if (mediaController->getCurrentMediaState() == MediaController::Playing)
        {
            LOG_DEBUG("Local media is playing; cancelling idle BT slot release");
            return;
        }

        const QString addr = m_deviceInfo->savedBluetoothAddress();
        if (addr.isEmpty())
            return;

        // Suppress BLE case-open auto-reconnect for 60s after intentional slot release to prevent ping-ponging
        m_suppressAutoConnectUntilMs = QDateTime::currentMSecsSinceEpoch() + 60000;
        LOG_INFO("Freeing Classic Bluetooth ACL slot (" << addr << ") for 3+ device switching; BLE presence remains active");
        if (socket && socket->isOpen())
        {
            socket->close();
        }
        QProcess::startDetached(QStringLiteral("bluetoothctl"), QStringList{QStringLiteral("disconnect"), addr});
    }

    void syncSoundLevelMonitor()
    {
        const bool currentBleInEar = bleNearbyInEar();
        if (currentBleInEar != m_lastReportedBleInEar)
        {
            m_lastReportedBleInEar = currentBleInEar;
            emit blePresenceChanged();
        }

        if (!areAirpodsConnected())
        {
            if (m_soundLevelMonitor->isActive())
                m_soundLevelMonitor->stopMonitoring();
            return;
        }

        const QString sinkName = mediaController->getAirPodsSinkName();
        if (sinkName.isEmpty())
        {
            if (m_soundLevelMonitor->isActive())
                m_soundLevelMonitor->stopMonitoring();
            return;
        }

        if (!m_soundLevelMonitor->isActive())
        {
            m_soundLevelMonitor->startMonitoring(sinkName);
        }

        const int vol = mediaController->getAirPodsSinkVolume();
        if (vol >= 0)
        {
            m_soundLevelMonitor->setSinkVolumePercent(vol);
        }
    }

    void connectToPhone() {
        if (!CrossDevice.isEnabled) {
            return;
        }

        if (phoneSocket && phoneSocket->isOpen()) {
            LOG_INFO("Already connected to the phone");
            return;
        }
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        const QString phoneMacEnv = env.value("PHONE_MAC_ADDRESS").trimmed();
        if (phoneMacEnv.isEmpty() || phoneMacEnv == QStringLiteral("00:00:00:00:00:00"))
        {
            LOG_DEBUG("No PHONE_MAC_ADDRESS configured, skipping Android phone socket connection");
            return;
        }
        QBluetoothAddress phoneAddress(phoneMacEnv);
        phoneSocket = new QBluetoothSocket(QBluetoothServiceInfo::L2capProtocol);
        connect(phoneSocket, &QBluetoothSocket::connected, this, [this]() {
            LOG_INFO("Connected to phone");
            if (!lastBatteryStatus.isEmpty()) {
                phoneSocket->write(lastBatteryStatus);
                LOG_DEBUG("Sent last battery status to phone: " << lastBatteryStatus.toHex());
            }
            if (!lastEarDetectionStatus.isEmpty()) {
                phoneSocket->write(lastEarDetectionStatus);
                LOG_DEBUG("Sent last ear detection status to phone: " << lastEarDetectionStatus.toHex());
            }
        });

        connect(phoneSocket, QOverload<QBluetoothSocket::SocketError>::of(&QBluetoothSocket::errorOccurred), this, [this](QBluetoothSocket::SocketError error) {
            LOG_ERROR("Phone socket error: " << error << ", " << phoneSocket->errorString());
        });

        phoneSocket->connectToService(phoneAddress, QBluetoothUuid("1abbb9a4-10e4-4000-a75c-8953c5471342"));
    }

    void relayPacketToPhone(const QByteArray &packet)
    {
        if (!CrossDevice.isEnabled) {
            return;
        }
        if (phoneSocket && phoneSocket->isOpen())
        {
            phoneSocket->write(AirPodsPackets::Phone::NOTIFICATION + packet);
        }
        else
        {
            connectToPhone();
            LOG_WARN("Phone socket is not open, cannot relay packet");
        }
    }

    void handlePhonePacket(const QByteArray &packet) {
        if (packet.startsWith(AirPodsPackets::Phone::NOTIFICATION))
        {
            QByteArray airpodsPacket = packet.mid(4);
            if (socket && socket->isOpen()) {
                socket->write(airpodsPacket);
                LOG_DEBUG("Relayed packet to AirPods: " << airpodsPacket.toHex());
            } else {
                LOG_ERROR("Socket is not open, cannot relay packet to AirPods");
            }
        }
        else if (packet.startsWith(AirPodsPackets::Phone::CONNECTED))
        {
            LOG_INFO("AirPods connected");
            isConnectedLocally = true;
            CrossDevice.isAvailable = false;
        }
        else if (packet.startsWith(AirPodsPackets::Phone::DISCONNECTED))
        {
            LOG_INFO("AirPods disconnected");
            isConnectedLocally = false;
            CrossDevice.isAvailable = true;
        }
        else if (packet.startsWith(AirPodsPackets::Phone::STATUS_REQUEST))
        {
            LOG_INFO("Connection status request received");
            QByteArray response = (socket && socket->isOpen()) ? AirPodsPackets::Phone::CONNECTED
                                                               : AirPodsPackets::Phone::DISCONNECTED;
            phoneSocket->write(response);
            LOG_DEBUG("Sent connection status response: " << response.toHex());
        }
        else if (packet.startsWith(AirPodsPackets::Phone::DISCONNECT_REQUEST))
        {
            LOG_INFO("Disconnect request received");
            if (socket && socket->isOpen()) {
                socket->close();
                LOG_INFO("Disconnected from AirPods");
                QProcess process;
                process.start("bluetoothctl", QStringList() << "disconnect" << m_deviceInfo->bluetoothAddress());
                process.waitForFinished();
                QString output = process.readAllStandardOutput().trimmed();
                LOG_INFO("Bluetoothctl output: " << output);
                isConnectedLocally = false;
                CrossDevice.isAvailable = true;
            }
        }
        else
        {
            if (socket && socket->isOpen()) {
                socket->write(packet);
                LOG_DEBUG("Relayed packet to AirPods: " << packet.toHex());
            } else {
                LOG_ERROR("Socket is not open, cannot relay packet to AirPods");
            }
        }
    }

    void onPhoneDataReceived() {
        QByteArray data = phoneSocket->readAll();
        LOG_DEBUG("Data received from phone: " << data.toHex());
        QMetaObject::invokeMethod(this, "handlePhonePacket", Qt::QueuedConnection, Q_ARG(QByteArray, data));
    }

    void applyBleDeviceUpdate(const BleInfo &device)
    {
        const bool prevBleInEar = bleNearbyInEar();
        m_lastBleSeenMs = QDateTime::currentMSecsSinceEpoch();
        m_blePodsInEar = (device.isPrimaryInEar || device.isSecondaryInEar);
        m_bleConnectionState = device.connectionState;
        const bool nowBleInEar = bleNearbyInEar();
        if (nowBleInEar != prevBleInEar)
        {
            m_lastReportedBleInEar = nowBleInEar;
            emit blePresenceChanged();
        }

        if (device.modelName != AirPodsModel::Unknown)
            m_deviceInfo->setModel(device.modelName);

        bool updatedBattery = false;
        if (!device.encryptedPayload.isEmpty() && m_deviceInfo->magicAccEncKey().size() == 16)
        {
            auto decrypted = BLEUtils::decryptLastBytes(device.encryptedPayload, m_deviceInfo->magicAccEncKey());
            updatedBattery = m_deviceInfo->getBattery()->parseEncryptedPacket(
                decrypted, device.primaryLeft, device.isThisPodInTheCase, isModelHeadset(m_deviceInfo->model()));
        }
        if (!updatedBattery && !areAirpodsConnected())
        {
            m_deviceInfo->getBattery()->updateFromBleFallback(
                device.leftPodBattery, device.leftCharging,
                device.rightPodBattery, device.rightCharging,
                device.caseBattery, device.caseCharging,
                device.primaryLeft);
        }

        if (!areAirpodsConnected())
        {
            m_deviceInfo->getEarDetection()->overrideEarDetectionStatus(device.isPrimaryInEar, device.isSecondaryInEar);
            m_deviceInfo->updateBatteryStatus();
        }
    }

    void bleDeviceFound(const BleInfo &device)
    {
        if (BLEUtils::isValidIrkRpa(m_deviceInfo->magicAccIRK(), device.address))
        {
            applyBleDeviceUpdate(device);
        }
    }

    void onLidStateChanged(bool lidOpen, const BleInfo &device)
    {
        LOG_INFO("Handling case lid transition: " << (lidOpen ? "OPEN" : "CLOSED")
                 << " (bothInCase=" << device.areBothPodsInCase
                 << ", connState=" << static_cast<int>(device.connectionState) << ")");
        m_deviceInfo->setLidOpen(lidOpen);
        applyBleDeviceUpdate(device);

        if (lidOpen)
        {
            if (m_showCasePopup)
            {
                emit showCasePopupRequested();
            }
            const bool podInCase = device.isThisPodInTheCase || device.isOnePodInCase || device.areBothPodsInCase;
            const bool suppressed = QDateTime::currentMSecsSinceEpoch() < m_suppressAutoConnectUntilMs;
            if (m_autoConnectOnCaseOpen && !areAirpodsConnected() && podInCase &&
                device.connectionState == BleInfo::ConnectionState::DISCONNECTED && !suppressed)
            {
                connectSavedAirPods();
            }
        }
        else
        {
            emit hideCasePopupRequested();
            if (m_pauseOnCaseClose && device.areBothPodsInCase && areAirpodsConnected())
            {
                LOG_INFO("Case closed with both AirPods inside; pausing media and releasing A2DP immediately");
                mediaController->pause();
                mediaController->removeAudioOutputDevice();
            }
        }
    }

public:
    void handleMediaStateChange(MediaController::MediaState state) {
        if (state == MediaController::MediaState::Playing) {
            if (areAirpodsConnected()) {
                m_idleSlotReleaseTimer->stop();
                LOG_INFO("Media started playing while AirPods connected; checking Apple/Multi-device takeover");
                m_smartRouting->requestTakeOver(
                    /*manual=*/false,
                    /*reverse=*/false,
                    /*budsInEar=*/m_deviceInfo->getEarDetection()->oneOrMorePodsInEar());
            } else if (m_smartRouting->isEnabled() && m_unlimitedDevicesMode &&
                       !m_deviceInfo->savedBluetoothAddress().isEmpty() &&
                       bleNearbyInEar() &&
                       m_bleConnectionState != BleInfo::ConnectionState::CALL &&
                       m_bleConnectionState != BleInfo::ConnectionState::RINGING) {
                LOG_INFO("Media started playing while AirPods nearby in-ear via BLE (3+-device handoff); reconnecting and taking over");
                m_pendingTakeOverAfterConnect = true;
                m_pendingTakeOverReverse = false;
                m_pendingTakeOverTimer->start();
                connectSavedAirPods();
            } else if (CrossDevice.isEnabled) {
                LOG_INFO("Media started playing, sending disconnect request to Android and taking over audio");
                sendDisconnectRequestToAndroid();
                connectToAirPods(true);
            }
        }
    }

    void sendDisconnectRequestToAndroid()
    {
        if (!CrossDevice.isEnabled) return;

        if (phoneSocket && phoneSocket->isOpen())
        {
            phoneSocket->write(AirPodsPackets::Phone::DISCONNECT_REQUEST);
            LOG_DEBUG("Sent disconnect request to Android: " << AirPodsPackets::Phone::DISCONNECT_REQUEST.toHex());
        }
        else
        {
            LOG_WARN("Phone socket is not open, cannot send disconnect request");
        }
    }

    bool isPhoneConnected() {
        return phoneSocket && phoneSocket->isOpen();
    }

    void connectToAirPods(bool force) {
        if (socket && socket->isOpen()) {
            LOG_INFO("Already connected to AirPods");
            return;
        }

        if (force) {
            LOG_INFO("Forcing connection to AirPods");
            QProcess process;
            process.start("bluetoothctl", QStringList() << "connect" << m_deviceInfo->bluetoothAddress());
            process.waitForFinished();
            QString output = process.readAllStandardOutput().trimmed();
            LOG_INFO("Bluetoothctl output: " << output);
        }
        QBluetoothLocalDevice localDevice;
        const QList<QBluetoothAddress> connectedDevices = localDevice.connectedDevices();
        for (const QBluetoothAddress &address : connectedDevices) {
            QBluetoothDeviceInfo device(address, "", 0);
            LOG_DEBUG("Connected device: " << device.name() << " (" << device.address().toString() << ")");
            if (isAirPodsDevice(device)) {
                connectToDevice(device);
                return;
            }
        }
        LOG_WARN("AirPods not found among connected devices");
    }

    void initializeBluetooth() {
        connectToPhone();

        m_deviceInfo->loadFromSettings(*m_settings);
        m_bleManager->setIrk(m_deviceInfo->magicAccIRK());
        m_bleManager->startScan();
    }

    void loadMainModule() {
        parent->load(QUrl(QStringLiteral("qrc:/linux/Main.qml")));
    }

signals:
    void noiseControlModeChanged(NoiseControlMode mode);
    void earDetectionStatusChanged(const QString &status);
    void batteryStatusChanged(const QString &status);
    void conversationalAwarenessChanged(bool enabled);
    void adaptiveNoiseLevelChanged(int level);
    void deviceNameChanged(const QString &name);
    void modelChanged();
    void primaryChanged();
    void airPodsStatusChanged();
    void earDetectionBehaviorChanged(int behavior);
    void crossDeviceEnabledChanged(bool enabled);
    void notificationsEnabledChanged(bool enabled);
    void retryAttemptsChanged(int attempts);
    void oneBudANCModeChanged(bool enabled);
    void phoneMacStatusChanged();
    void hearingAidEnabledChanged(bool enabled);
    void autoSwitchEnabledChanged(bool enabled);
    void smartRoutingStateChanged();
    void showCasePopupChanged(bool enabled);
    void autoConnectOnCaseOpenChanged(bool enabled);
    void pauseOnCaseCloseChanged(bool enabled);
    void stemTrackControlEnabledChanged(bool enabled);
    void hardwareSplEnabledChanged(bool enabled);
    void statusBarModeChanged(int mode);
    void unlimitedDevicesModeChanged(bool enabled);
    void autoReleaseIdleSlotChanged(bool enabled);
    void blePresenceChanged();
    void showCasePopupRequested();
    void hideCasePopupRequested();

private:
    QBluetoothSocket *socket = nullptr;
    QBluetoothSocket *phoneSocket = nullptr;
    QByteArray lastBatteryStatus;
    QByteArray lastEarDetectionStatus;
    MediaController* mediaController;
    TrayIconManager *trayManager;
    BluetoothMonitor *monitor;
    QSettings *m_settings;
    AutoStartManager *m_autoStartManager;
    int m_retryAttempts = 3;
    bool m_hideOnStart = false;
    DeviceInfo *m_deviceInfo;
    BleManager *m_bleManager;
    SystemSleepMonitor *m_systemSleepMonitor = nullptr;
    SmartRoutingController *m_smartRouting = nullptr;
    SoundLevelMonitor *m_soundLevelMonitor = nullptr;
    QTimer *m_txTimer = nullptr;
    QTimer *m_splSyncTimer = nullptr;
    QTimer *m_idleSlotReleaseTimer = nullptr;
    QTimer *m_pendingTakeOverTimer = nullptr;
    QQueue<QPair<QByteArray, QString>> m_txQueue;
    bool m_notificationsRequested = false;
    bool m_vendorIdSpoofed = false;
    bool m_unlimitedDevicesMode = true;
    bool m_autoReleaseIdleSlot = false;
    bool m_pendingTakeOverAfterConnect = false;
    bool m_pendingTakeOverReverse = false;
    qint64 m_lastBleSeenMs = 0;
    qint64 m_suppressAutoConnectUntilMs = 0;
    int m_connectRetryCount = 0;
    bool m_blePodsInEar = false;
    bool m_lastReportedBleInEar = false;
    BleInfo::ConnectionState m_bleConnectionState = BleInfo::ConnectionState::UNKNOWN;
    bool m_showCasePopup = true;
    bool m_autoConnectOnCaseOpen = true;
    bool m_pauseOnCaseClose = true;
    bool m_stemTrackControlEnabled = false;
    bool m_hardwareSplEnabled = false;
    quint32 m_rtBuddySeq = 0;
    qint64 m_lastAutoConnectAttemptMs = 0;
    QString m_phoneMacStatus;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // Load translations
    QTranslator *translator = new QTranslator(&app);
    QString locale = QLocale::system().name();

    // Try to load translation from various locations
    QStringList translationPaths = {
        QCoreApplication::applicationDirPath() + "/translations",
        QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/librepods/translations",
        "/usr/share/librepods/translations",
        "/usr/local/share/librepods/translations"
    };

    for (const QString &path : translationPaths) {
        if (translator->load("librepods_" + locale, path)) {
            app.installTranslator(translator);
            break;
        }
    }

    QLocalServer::removeServer("app_server");

    QFile stale("/tmp/app_server");
    if (stale.exists())
        stale.remove();

    QLocalSocket socket_check;
    socket_check.connectToServer("app_server");

    if (socket_check.waitForConnected(300)) {
        LOG_INFO("Another instance already running! Reopening window...");

        socket_check.write("reopen");
        socket_check.flush();
        socket_check.waitForBytesWritten(200);
        socket_check.disconnectFromServer();

        return 0;
    }
    app.setDesktopFileName("me.kavishdevar.librepods");
    app.setQuitOnLastWindowClosed(false);

    bool debugMode = false;
    bool hideOnStart = false;
    for (int i = 1; i < argc; ++i) {
        if (QString(argv[i]) == "--debug")
            debugMode = true;

        if (QString(argv[i]) == "--hide")
            hideOnStart = true;
    }

    QQmlApplicationEngine engine;
    qmlRegisterType<Battery>("me.kavishdevar.Battery", 1, 0, "Battery");
    qmlRegisterType<DeviceInfo>("me.kavishdevar.DeviceInfo", 1, 0, "DeviceInfo");
    AirPodsTrayApp *trayApp = new AirPodsTrayApp(debugMode, hideOnStart, &engine);
    engine.rootContext()->setContextProperty("airPodsTrayApp", trayApp);

    // Expose PHONE_MAC_ADDRESS environment variable to QML for placeholder in settings
    {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        QString phoneMacEnv = env.value("PHONE_MAC_ADDRESS", "");
        engine.rootContext()->setContextProperty("PHONE_MAC_ADDRESS", phoneMacEnv);
        // Initialize the visible status in the GUI
        trayApp->updatePhoneMacStatus(phoneMacEnv.isEmpty() ? QStringLiteral("No phone MAC set") : phoneMacEnv);
    }

    engine.addImageProvider("qrcode", new QRCodeImageProvider());
    trayApp->loadMainModule();

    QLocalServer server;
    QLocalServer::removeServer("app_server");

    if (!server.listen("app_server"))
    {
        LOG_ERROR("Unable to start the listening server");
        LOG_DEBUG("Server error: " << server.errorString());
    }
    else
    {
        LOG_DEBUG("Server started, waiting for connections...");
    }
    QObject::connect(&server, &QLocalServer::newConnection, [&]() {
        QLocalSocket* socket = server.nextPendingConnection();
        // Handles Proper Connection
        QObject::connect(socket, &QLocalSocket::readyRead, [socket, &engine, &trayApp]() {
            QString msg = socket->readAll();
            // Check if the message is "reopen", if so, trigger onOpenApp function
            if (msg == "reopen") {
                LOG_INFO("Reopening app window");
                QObject *rootObject = engine.rootObjects().first();
                if (rootObject) {
                    QMetaObject::invokeMethod(rootObject, "reopen", Q_ARG(QVariant, "app"));
                }
                else
                {
                    trayApp->loadMainModule();
                }
            }
            else if (msg == "noise:off") {
                trayApp->setNoiseControlModeInt(0);
            }
            else if (msg == "noise:anc") {
                trayApp->setNoiseControlModeInt(1);
            }
            else if (msg == "noise:transparency") {
                trayApp->setNoiseControlModeInt(2);
            }
            else if (msg == "noise:adaptive") {
                trayApp->setNoiseControlModeInt(3);
            }
            else if (msg == "ca:on") {
                trayApp->setConversationalAwareness(true);
            }
            else if (msg == "ca:off") {
                trayApp->setConversationalAwareness(false);
            }
            else if (msg == "takeover") {
                trayApp->takeOverAudio(false);
            }
            else if (msg == "reverse") {
                trayApp->takeOverAudio(true);
            }
            else if (msg == "popup") {
                trayApp->triggerCasePopup();
            }
            else if (msg.startsWith("cap:")) {
                bool ok = false;
                int db = msg.mid(4).toInt(&ok);
                if (ok) trayApp->setPpeCapLevel(db);
            }
            else if (msg == "status") {
                QByteArray out = trayApp->formatStatusLine().toUtf8() + '\n';
                socket->write(out);
                socket->flush();
                socket->waitForBytesWritten(200);
            }
            else if (msg == "status:json") {
                QByteArray out = trayApp->formatStatusJson() + '\n';
                socket->write(out);
                socket->flush();
                socket->waitForBytesWritten(200);
            }
            else
            {
                LOG_ERROR("Unknown message received: " << msg);
            }
            socket->disconnectFromServer();
        });
        // Handles connection errors
        QObject::connect(socket, &QLocalSocket::errorOccurred, [socket]() {
            LOG_ERROR("Failed to connect to the duplicate app instance");
            LOG_DEBUG("Connection error: " << socket->errorString());
        });

        // Handle server-level errors
        QObject::connect(&server, &QLocalServer::serverError, [&]() {
            LOG_ERROR("Server failed to accept a new connection");
            LOG_DEBUG("Server error: " << server.errorString());
        });
    });

    QObject::connect(&app, &QCoreApplication::aboutToQuit, [&]() {
        LOG_DEBUG("Application quitting. Cleaning up local server...");

        if (server.isListening()) {
            server.close();
        }

        QLocalServer::removeServer("app_server");
        QFile stale("/tmp/app_server");
        if (stale.exists())
            stale.remove();
    });
    return app.exec();
}

#include "main.moc"
