#pragma once

#include <QObject>
#include <QList>
#include <QMap>
#include <QString>
#include <QTimer>
#include <optional>

#include "airpods_packets.h"

class SmartRoutingController : public QObject
{
    Q_OBJECT

public:
    explicit SmartRoutingController(QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    QString localMac() const { return m_localMac; }
    void setLocalMac(const QString &mac);

    QString deviceLabel() const { return m_deviceLabel; }
    void setDeviceLabel(const QString &label);

    bool ownsConnection() const { return m_ownsConnection; }
    bool hasOwnershipState() const { return m_hasOwnershipState; }
    bool recentlyLostOwnership() const { return m_recentlyLostOwnership; }
    bool disconnectedBecauseReversed() const { return m_disconnectedBecauseReversed; }

    const QList<AirPodsPackets::SmartRouting::ConnectedDevice> &connectedDevices() const { return m_connectedDevices; }
    const std::optional<AirPodsPackets::SmartRouting::AudioSource> &audioSource() const { return m_audioSource; }

    bool hasOtherConnectedDevices() const;
    QString otherConnectedDevicesSummary() const;
    bool shouldActivateAudioOnEarDetection() const;

    // Returns true if the packet was recognized and handled as a multi-device/smart-routing packet.
    bool handlePacket(const QByteArray &data);

    // Takes over audio from another connected device (e.g., iPhone/iPad/Mac).
    // Returns true if takeover commands were issued.
    bool requestTakeOver(bool manual = false, bool reverse = false, bool budsInEar = true);

    void reset();
    void resetConnectionState();

    static bool isVendorIdSpoofed(const QString &confPath = QStringLiteral("/etc/bluetooth/main.conf"));

signals:
    void sendPacketRequested(const QByteArray &packet, const QString &logMessage);
    void yieldAudioRequested(const QString &peerName);
    void activateAudioRequested();
    void showNotificationRequested(const QString &title, const QString &message);
    void stateChanged();

private:
    void handleOwnsConnection(bool owns);
    void handleConnectedDevices(const QList<AirPodsPackets::SmartRouting::ConnectedDevice> &devices);
    void handleAudioSource(const AirPodsPackets::SmartRouting::AudioSource &source);
    void handleSmartRoutingResponse(const AirPodsPackets::SmartRouting::SmartRoutingResponse &response);

    void startOwnershipLossCooldown();
    QString deviceLabelForMac(const QString &mac, const QString &fallback = QString()) const;
    bool isRemoteAudioSourceActive() const;

    bool m_enabled = true;
    QString m_localMac;
    QString m_deviceLabel = QStringLiteral("Mac");
    bool m_ownsConnection = false;
    bool m_hasOwnershipState = false;
    bool m_recentlyLostOwnership = false;
    bool m_disconnectedBecauseReversed = false;

    QList<AirPodsPackets::SmartRouting::ConnectedDevice> m_connectedDevices;
    QMap<QString, QString> m_knownPeerTypes; // Persists MAC -> friendly name across 3+ device reconnects
    std::optional<AirPodsPackets::SmartRouting::AudioSource> m_audioSource;
    QTimer *m_ownershipCooldownTimer = nullptr;
    QTimer *m_activateAudioTimer = nullptr;
};
