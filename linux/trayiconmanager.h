#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QString>

#include "enums.h"

class QMenu;
class QAction;
class QActionGroup;

class TrayIconManager : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool notificationsEnabled READ notificationsEnabled WRITE setNotificationsEnabled NOTIFY notificationsEnabledChanged)
    Q_PROPERTY(int statusBarMode READ statusBarMode WRITE setStatusBarMode NOTIFY statusBarModeChanged)

public:
    enum StatusBarMode
    {
        AutoMode = 0,     // Battery % normally, switches to live dB when Loud/High (>=80 dB)
        BatteryMode = 1,  // Always show battery %
        SoundLevelMode = 2, // Always show live dB SPL
        IconOnlyMode = 3  // AirPods icon with status dot
    };
    Q_ENUM(StatusBarMode)

    explicit TrayIconManager(QObject *parent = nullptr);

    void updateBatteryStatus(const QString &status);
    void updateNoiseControlState(AirpodsTrayApp::Enums::NoiseControlMode mode);
    void updateConversationalAwareness(bool enabled);
    void updateConnectionStatus(bool connected, const QString &deviceName, bool ownsAudio, const QString &otherPeers);
    void updateSoundLevel(int currentDb, const QString &category, int capDb);
    void updateChargingState(bool anyPodCharging);

    void showNotification(const QString &title, const QString &message);

    bool notificationsEnabled() const { return m_notificationsEnabled; }
    void setNotificationsEnabled(bool enabled)
    {
        if (m_notificationsEnabled != enabled)
        {
            m_notificationsEnabled = enabled;
            emit notificationsEnabledChanged(enabled);
        }
    }

    int statusBarMode() const { return m_statusBarMode; }
    void setStatusBarMode(int mode);

    void resetTrayIcon();

signals:
    void notificationsEnabledChanged(bool enabled);
    void statusBarModeChanged(int mode);
    void trayClicked();
    void noiseControlChanged(AirpodsTrayApp::Enums::NoiseControlMode);
    void conversationalAwarenessToggled(bool enabled);
    void takeOverAudioRequested();
    void openApp();
    void openSettings();

private slots:
    void onTrayIconActivated(QSystemTrayIcon::ActivationReason reason);

private:
    QSystemTrayIcon *trayIcon = nullptr;
    QMenu *trayMenu = nullptr;
    QAction *statusHeaderAction = nullptr;
    QAction *batterySummaryAction = nullptr;
    QAction *soundLevelSummaryAction = nullptr;
    QAction *caToggleAction = nullptr;
    QAction *switchAudioAction = nullptr;
    QActionGroup *noiseControlGroup = nullptr;
    QActionGroup *statusModeGroup = nullptr;

    bool m_notificationsEnabled = true;
    int m_statusBarMode = AutoMode;

    // Live cached state for icon, tooltip, and menu header
    bool m_connected = false;
    QString m_deviceName = QStringLiteral("AirPods");
    QString m_batteryStatus;
    int m_minBatteryLevel = -1;
    bool m_anyPodCharging = false;
    AirpodsTrayApp::Enums::NoiseControlMode m_noiseMode = AirpodsTrayApp::Enums::NoiseControlMode::Off;
    bool m_ownsAudio = true;
    QString m_otherPeers;
    int m_currentDb = 0;
    QString m_splCategory = QStringLiteral("Silent");
    int m_capDb = 82;

    void setupMenuActions();
    void refreshStatusBar();
    void renderStatusIcon();
    QString noiseModeLabel(AirpodsTrayApp::Enums::NoiseControlMode mode) const;
    int parseMinBattery(const QString &status) const;
};
