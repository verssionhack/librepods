#pragma once

#include <QObject>
#include <QByteArray>
#include <QSettings>
#include "battery.hpp"
#include "enums.h"
#include "eardetection.hpp"

using namespace AirpodsTrayApp::Enums;

class DeviceInfo : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString batteryStatus READ batteryStatus WRITE setBatteryStatus NOTIFY batteryStatusChanged)
    Q_PROPERTY(int noiseControlMode READ noiseControlModeInt WRITE setNoiseControlModeInt NOTIFY noiseControlModeChangedInt)
    Q_PROPERTY(bool conversationalAwareness READ conversationalAwareness WRITE setConversationalAwareness NOTIFY conversationalAwarenessChanged)
    Q_PROPERTY(bool hearingAidEnabled READ hearingAidEnabled WRITE setHearingAidEnabled NOTIFY hearingAidEnabledChanged)
    Q_PROPERTY(int adaptiveNoiseLevel READ adaptiveNoiseLevel WRITE setAdaptiveNoiseLevel NOTIFY adaptiveNoiseLevelChanged)
    Q_PROPERTY(QString deviceName READ deviceName WRITE setDeviceName NOTIFY deviceNameChanged)
    Q_PROPERTY(Battery *battery READ getBattery CONSTANT)
    Q_PROPERTY(bool oneBudANCMode READ oneBudANCMode WRITE setOneBudANCMode NOTIFY oneBudANCModeChanged)
    Q_PROPERTY(AirPodsModel model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(bool adaptiveModeActive READ adaptiveModeActive NOTIFY noiseControlModeChangedInt)
    Q_PROPERTY(QString podIcon READ podIcon NOTIFY modelChanged)
    Q_PROPERTY(QString caseIcon READ caseIcon NOTIFY modelChanged)
    Q_PROPERTY(bool leftPodInEar READ isLeftPodInEar NOTIFY primaryChanged)
    Q_PROPERTY(bool rightPodInEar READ isRightPodInEar NOTIFY primaryChanged)
    Q_PROPERTY(QString bluetoothAddress READ bluetoothAddress WRITE setBluetoothAddress NOTIFY bluetoothAddressChanged)
    Q_PROPERTY(QString magicAccIRK READ magicAccIRKHex CONSTANT)
    Q_PROPERTY(QString magicAccEncKey READ magicAccEncKeyHex CONSTANT)
    Q_PROPERTY(bool lidOpen READ lidOpen WRITE setLidOpen NOTIFY lidOpenChanged)
    Q_PROPERTY(int micMode READ micMode WRITE setMicMode NOTIFY micModeChanged)
    Q_PROPERTY(int pressSpeed READ pressSpeed WRITE setPressSpeed NOTIFY pressSpeedChanged)
    Q_PROPERTY(int pressHoldDuration READ pressHoldDuration WRITE setPressHoldDuration NOTIFY pressHoldDurationChanged)
    Q_PROPERTY(int listeningModeCycleMask READ listeningModeCycleMask WRITE setListeningModeCycleMask NOTIFY listeningModeCycleMaskChanged)
    Q_PROPERTY(int toneVolume READ toneVolume WRITE setToneVolume NOTIFY toneVolumeChanged)
    Q_PROPERTY(bool volumeSwipeEnabled READ volumeSwipeEnabled WRITE setVolumeSwipeEnabled NOTIFY volumeSwipeEnabledChanged)
    Q_PROPERTY(int volumeSwipeSpeed READ volumeSwipeSpeed WRITE setVolumeSwipeSpeed NOTIFY volumeSwipeSpeedChanged)
    Q_PROPERTY(bool adaptiveVolume READ adaptiveVolume WRITE setAdaptiveVolume NOTIFY adaptiveVolumeChanged)
    Q_PROPERTY(bool allowOffOption READ allowOffOption WRITE setAllowOffOption NOTIFY allowOffOptionChanged)
    Q_PROPERTY(bool sleepDetection READ sleepDetection WRITE setSleepDetection NOTIFY sleepDetectionChanged)
    Q_PROPERTY(bool inCaseTone READ inCaseTone WRITE setInCaseTone NOTIFY inCaseToneChanged)
    Q_PROPERTY(bool ppeEnabled READ ppeEnabled WRITE setPpeEnabled NOTIFY ppeEnabledChanged)
    Q_PROPERTY(int ppeCapLevel READ ppeCapLevel WRITE setPpeCapLevel NOTIFY ppeCapLevelChanged)
    Q_PROPERTY(bool dynamicEndOfCharge READ dynamicEndOfCharge WRITE setDynamicEndOfCharge NOTIFY dynamicEndOfChargeChanged)
    Q_PROPERTY(bool callControlsFlipped READ callControlsFlipped WRITE setCallControlsFlipped NOTIFY callControlsFlippedChanged)
    Q_PROPERTY(bool hwEarDetection READ hwEarDetection WRITE setHwEarDetection NOTIFY hwEarDetectionChanged)
    Q_PROPERTY(bool hwAutoConnect READ hwAutoConnect WRITE setHwAutoConnect NOTIFY hwAutoConnectChanged)

public:
    explicit DeviceInfo(QObject *parent = nullptr) : QObject(parent), m_battery(new Battery(this)), m_earDetection(new EarDetection(this)) {
        connect(getEarDetection(), &EarDetection::statusChanged, this, &DeviceInfo::primaryChanged);
    }

    QString batteryStatus() const { return m_batteryStatus; }
    void setBatteryStatus(const QString &status)
    {
        if (m_batteryStatus != status)
        {
            m_batteryStatus = status;
            emit batteryStatusChanged(status);
        }
    }

    NoiseControlMode noiseControlMode() const { return m_noiseControlMode; }
    void setNoiseControlMode(NoiseControlMode mode)
    {
        if (m_noiseControlMode != mode)
        {
            m_noiseControlMode = mode;
            emit noiseControlModeChanged(mode);
            emit noiseControlModeChangedInt(static_cast<int>(mode));
        }
    }
    int noiseControlModeInt() const { return static_cast<int>(noiseControlMode()); }
    void setNoiseControlModeInt(int mode) { setNoiseControlMode(static_cast<NoiseControlMode>(mode)); }

    bool conversationalAwareness() const { return m_conversationalAwareness; }
    void setConversationalAwareness(bool enabled)
    {
        if (m_conversationalAwareness != enabled)
        {
            m_conversationalAwareness = enabled;
            emit conversationalAwarenessChanged(enabled);
        }
    }

    bool hearingAidEnabled() const { return m_hearingAidEnabled; }
    void setHearingAidEnabled(bool enabled)
    {
        if (m_hearingAidEnabled != enabled)
        {
            m_hearingAidEnabled = enabled;
            emit hearingAidEnabledChanged(enabled);
        }
    }

    int adaptiveNoiseLevel() const { return m_adaptiveNoiseLevel; }
    void setAdaptiveNoiseLevel(int level)
    {
        if (m_adaptiveNoiseLevel != level)
        {
            m_adaptiveNoiseLevel = level;
            emit adaptiveNoiseLevelChanged(level);
        }
    }

    QString deviceName() const { return m_deviceName; }
    void setDeviceName(const QString &name)
    {
        if (m_deviceName != name)
        {
            m_deviceName = name;
            emit deviceNameChanged(name);
        }
    }

    Battery *getBattery() const { return m_battery; }

    bool oneBudANCMode() const { return m_oneBudANCMode; }
    void setOneBudANCMode(bool enabled)
    {
        if (m_oneBudANCMode != enabled)
        {
            m_oneBudANCMode = enabled;
            emit oneBudANCModeChanged(enabled);
        }
    }

    AirPodsModel model() const { return m_model; }
    void setModel(AirPodsModel model)
    {
        if (m_model != model)
        {
            m_model = model;
            emit modelChanged();
        }
    }

    QByteArray magicAccIRK() const { return m_magicAccIRK; }
    void setMagicAccIRK(const QByteArray &irk) { m_magicAccIRK = irk; }
    QString magicAccIRKHex() const { return QString::fromUtf8(m_magicAccIRK.toHex()); }

    QByteArray magicAccEncKey() const { return m_magicAccEncKey; }
    void setMagicAccEncKey(const QByteArray &key) { m_magicAccEncKey = key; }
    QString magicAccEncKeyHex() const { return QString::fromUtf8(m_magicAccEncKey.toHex()); }

    QString modelNumber() const { return m_modelNumber; }
    void setModelNumber(const QString &modelNumber) { m_modelNumber = modelNumber; }

    QString manufacturer() const { return m_manufacturer; }
    void setManufacturer(const QString &manufacturer) { m_manufacturer = manufacturer; }

    QString bluetoothAddress() const { return m_bluetoothAddress; }
    void setBluetoothAddress(const QString &address)
    {
        if (m_bluetoothAddress != address)
        {
            m_bluetoothAddress = address;
            if (!address.isEmpty())
                m_savedBluetoothAddress = address;
            emit bluetoothAddressChanged(address);
        }
    }
    QString savedBluetoothAddress() const { return !m_bluetoothAddress.isEmpty() ? m_bluetoothAddress : m_savedBluetoothAddress; }

    bool lidOpen() const { return m_lidOpen; }
    void setLidOpen(bool open) { if (m_lidOpen != open) { m_lidOpen = open; emit lidOpenChanged(open); } }

    int micMode() const { return m_micMode; }
    void setMicMode(int mode) { if (m_micMode != mode) { m_micMode = mode; emit micModeChanged(mode); } }

    int pressSpeed() const { return m_pressSpeed; }
    void setPressSpeed(int speed) { if (m_pressSpeed != speed) { m_pressSpeed = speed; emit pressSpeedChanged(speed); } }

    int pressHoldDuration() const { return m_pressHoldDuration; }
    void setPressHoldDuration(int duration) { if (m_pressHoldDuration != duration) { m_pressHoldDuration = duration; emit pressHoldDurationChanged(duration); } }

    int listeningModeCycleMask() const { return m_listeningModeCycleMask; }
    void setListeningModeCycleMask(int mask) { if (m_listeningModeCycleMask != mask) { m_listeningModeCycleMask = mask; emit listeningModeCycleMaskChanged(mask); } }

    int toneVolume() const { return m_toneVolume; }
    void setToneVolume(int vol) { if (m_toneVolume != vol) { m_toneVolume = vol; emit toneVolumeChanged(vol); } }

    bool volumeSwipeEnabled() const { return m_volumeSwipeEnabled; }
    void setVolumeSwipeEnabled(bool enabled) { if (m_volumeSwipeEnabled != enabled) { m_volumeSwipeEnabled = enabled; emit volumeSwipeEnabledChanged(enabled); } }

    int volumeSwipeSpeed() const { return m_volumeSwipeSpeed; }
    void setVolumeSwipeSpeed(int speed) { if (m_volumeSwipeSpeed != speed) { m_volumeSwipeSpeed = speed; emit volumeSwipeSpeedChanged(speed); } }

    bool adaptiveVolume() const { return m_adaptiveVolume; }
    void setAdaptiveVolume(bool enabled) { if (m_adaptiveVolume != enabled) { m_adaptiveVolume = enabled; emit adaptiveVolumeChanged(enabled); } }

    bool allowOffOption() const { return m_allowOffOption; }
    void setAllowOffOption(bool enabled) { if (m_allowOffOption != enabled) { m_allowOffOption = enabled; emit allowOffOptionChanged(enabled); } }

    bool sleepDetection() const { return m_sleepDetection; }
    void setSleepDetection(bool enabled) { if (m_sleepDetection != enabled) { m_sleepDetection = enabled; emit sleepDetectionChanged(enabled); } }

    bool inCaseTone() const { return m_inCaseTone; }
    void setInCaseTone(bool enabled) { if (m_inCaseTone != enabled) { m_inCaseTone = enabled; emit inCaseToneChanged(enabled); } }

    bool ppeEnabled() const { return m_ppeEnabled; }
    void setPpeEnabled(bool enabled) { if (m_ppeEnabled != enabled) { m_ppeEnabled = enabled; emit ppeEnabledChanged(enabled); } }

    int ppeCapLevel() const { return m_ppeCapLevel; }
    void setPpeCapLevel(int db) { if (m_ppeCapLevel != db) { m_ppeCapLevel = db; emit ppeCapLevelChanged(db); } }

    bool dynamicEndOfCharge() const { return m_dynamicEndOfCharge; }
    void setDynamicEndOfCharge(bool enabled) { if (m_dynamicEndOfCharge != enabled) { m_dynamicEndOfCharge = enabled; emit dynamicEndOfChargeChanged(enabled); } }

    bool callControlsFlipped() const { return m_callControlsFlipped; }
    void setCallControlsFlipped(bool flipped) { if (m_callControlsFlipped != flipped) { m_callControlsFlipped = flipped; emit callControlsFlippedChanged(flipped); } }

    bool hwEarDetection() const { return m_hwEarDetection; }
    void setHwEarDetection(bool enabled) { if (m_hwEarDetection != enabled) { m_hwEarDetection = enabled; emit hwEarDetectionChanged(enabled); } }

    bool hwAutoConnect() const { return m_hwAutoConnect; }
    void setHwAutoConnect(bool enabled) { if (m_hwAutoConnect != enabled) { m_hwAutoConnect = enabled; emit hwAutoConnectChanged(enabled); } }

    QString podIcon() const { return getModelIcon(model()).first; }
    QString caseIcon() const { return getModelIcon(model()).second; }
    bool isLeftPodInEar() const
    {
        if (getBattery()->getPrimaryPod() == Battery::Component::Left) return getEarDetection()->isPrimaryInEar();
        else return getEarDetection()->isSecondaryInEar();
    }
    bool isRightPodInEar() const
    {
        if (getBattery()->getPrimaryPod() == Battery::Component::Right) return getEarDetection()->isPrimaryInEar();
        else return getEarDetection()->isSecondaryInEar();
    }

    bool adaptiveModeActive() const { return noiseControlMode() == NoiseControlMode::Adaptive; }

    EarDetection *getEarDetection() const { return m_earDetection; }

    void reset()
    {
        setDeviceName("");
        setModel(AirPodsModel::Unknown);
        m_battery->reset();
        setBatteryStatus("");
        setNoiseControlMode(NoiseControlMode::Off);
        setBluetoothAddress("");
        getEarDetection()->reset();
        setHearingAidEnabled(false);
    }

    void saveToSettings(QSettings &settings)
    {
        settings.beginGroup("DeviceInfo");
        settings.setValue("deviceName", deviceName());
        settings.setValue("model", static_cast<int>(model()));
        settings.setValue("magicAccIRK", magicAccIRK());
        settings.setValue("magicAccEncKey", magicAccEncKey());
        settings.setValue("hearingAidEnabled", hearingAidEnabled());
        if (!savedBluetoothAddress().isEmpty())
            settings.setValue("bluetoothAddress", savedBluetoothAddress());
        settings.endGroup();
    }
    void loadFromSettings(const QSettings &settings)
    {
        setDeviceName(settings.value("DeviceInfo/deviceName", "").toString());
        setModel(static_cast<AirPodsModel>(settings.value("DeviceInfo/model", (int)(AirPodsModel::Unknown)).toInt()));
        setMagicAccIRK(settings.value("DeviceInfo/magicAccIRK", QByteArray()).toByteArray());
        setMagicAccEncKey(settings.value("DeviceInfo/magicAccEncKey", QByteArray()).toByteArray());
        setHearingAidEnabled(settings.value("DeviceInfo/hearingAidEnabled", false).toBool());
        m_savedBluetoothAddress = settings.value("DeviceInfo/bluetoothAddress", "").toString();
    }

    void updateBatteryStatus()
    {
        int leftLevel = getBattery()->getState(Battery::Component::Left).level;
        int rightLevel = getBattery()->getState(Battery::Component::Right).level;
        int caseLevel = getBattery()->getState(Battery::Component::Case).level;
        if (getBattery()->getPrimaryPod() == Battery::Component::Headset) {
            int headsetLevel = getBattery()->getState(Battery::Component::Headset).level;
            setBatteryStatus(QString("Headset: %1%").arg(headsetLevel));
        } else {
            setBatteryStatus(QString("Left: %1%, Right: %2%, Case: %3%").arg(leftLevel).arg(rightLevel).arg(caseLevel));
        }
    }

signals:
    void batteryStatusChanged(const QString &status);
    void noiseControlModeChanged(NoiseControlMode mode);
    void noiseControlModeChangedInt(int mode);
    void conversationalAwarenessChanged(bool enabled);
    void hearingAidEnabledChanged(bool enabled);
    void adaptiveNoiseLevelChanged(int level);
    void deviceNameChanged(const QString &name);
    void primaryChanged();
    void oneBudANCModeChanged(bool enabled);
    void modelChanged();
    void bluetoothAddressChanged(const QString &address);
    void lidOpenChanged(bool open);
    void micModeChanged(int mode);
    void pressSpeedChanged(int speed);
    void pressHoldDurationChanged(int duration);
    void listeningModeCycleMaskChanged(int mask);
    void toneVolumeChanged(int vol);
    void volumeSwipeEnabledChanged(bool enabled);
    void volumeSwipeSpeedChanged(int speed);
    void adaptiveVolumeChanged(bool enabled);
    void allowOffOptionChanged(bool enabled);
    void sleepDetectionChanged(bool enabled);
    void inCaseToneChanged(bool enabled);
    void ppeEnabledChanged(bool enabled);
    void ppeCapLevelChanged(int db);
    void dynamicEndOfChargeChanged(bool enabled);
    void callControlsFlippedChanged(bool flipped);
    void hwEarDetectionChanged(bool enabled);
    void hwAutoConnectChanged(bool enabled);

private:
    QString m_batteryStatus;
    NoiseControlMode m_noiseControlMode = NoiseControlMode::Transparency;
    bool m_conversationalAwareness = false;
    bool m_hearingAidEnabled = false;
    int m_adaptiveNoiseLevel = 50;
    QString m_deviceName;
    Battery *m_battery;
    QByteArray m_magicAccIRK;
    QByteArray m_magicAccEncKey;
    bool m_oneBudANCMode = false;
    AirPodsModel m_model = AirPodsModel::Unknown;
    QString m_modelNumber;
    QString m_manufacturer;
    QString m_bluetoothAddress;
    QString m_savedBluetoothAddress;
    EarDetection *m_earDetection;
    bool m_lidOpen = false;
    int m_micMode = 0;
    int m_pressSpeed = 0;
    int m_pressHoldDuration = 0;
    int m_listeningModeCycleMask = 0x0E;
    int m_toneVolume = 75;
    bool m_volumeSwipeEnabled = true;
    int m_volumeSwipeSpeed = 1;
    bool m_adaptiveVolume = false;
    bool m_allowOffOption = true;
    bool m_sleepDetection = false;
    bool m_inCaseTone = true;
    bool m_ppeEnabled = false;
    int m_ppeCapLevel = 82;
    bool m_dynamicEndOfCharge = false;
    bool m_callControlsFlipped = false;
    bool m_hwEarDetection = true;
    bool m_hwAutoConnect = true;
};
