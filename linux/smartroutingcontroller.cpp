#include "smartroutingcontroller.h"
#include "logger.h"

#include <QFile>
#include <QRegularExpression>
#include <QStringList>
#include <QTextStream>

using namespace AirPodsPackets::SmartRouting;

SmartRoutingController::SmartRoutingController(QObject *parent)
    : QObject(parent)
    , m_ownershipCooldownTimer(new QTimer(this))
    , m_activateAudioTimer(new QTimer(this))
{
    m_ownershipCooldownTimer->setSingleShot(true);
    m_ownershipCooldownTimer->setInterval(3000);
    connect(m_ownershipCooldownTimer, &QTimer::timeout, this, [this]() {
        m_recentlyLostOwnership = false;
    });

    // Wait briefly after sending AACP hijack packets so AirPods/iOS release A2DP
    // before WirePlumber attempts to Acquire the BlueZ audio transport.
    m_activateAudioTimer->setSingleShot(true);
    m_activateAudioTimer->setInterval(450);
    connect(m_activateAudioTimer, &QTimer::timeout, this, [this]() {
        if (m_ownsConnection)
        {
            emit activateAudioRequested();
        }
    });
}

void SmartRoutingController::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    LOG_INFO("Apple/Multi-device auto-switch " << (enabled ? "enabled" : "disabled"));
    emit stateChanged();
}

void SmartRoutingController::setLocalMac(const QString &mac)
{
    const QString normalized = normalizeMac(mac);
    if (m_localMac == normalized)
        return;

    m_localMac = normalized;
    LOG_INFO("SmartRouting local Bluetooth MAC set to: " << m_localMac);
    emit stateChanged();
}

void SmartRoutingController::setDeviceLabel(const QString &label)
{
    if (!label.isEmpty() && m_deviceLabel != label)
    {
        m_deviceLabel = label;
    }
}

bool SmartRoutingController::hasOtherConnectedDevices() const
{
    for (const auto &dev : m_connectedDevices)
    {
        if (m_localMac.isEmpty() || dev.mac != m_localMac)
            return true;
    }
    return false;
}

QString SmartRoutingController::otherConnectedDevicesSummary() const
{
    QStringList names;
    for (const auto &dev : m_connectedDevices)
    {
        if (!m_localMac.isEmpty() && dev.mac == m_localMac)
            continue;

        if (!dev.deviceType.isEmpty())
            names.append(QStringLiteral("%1 (%2)").arg(dev.deviceType, dev.mac));
        else
            names.append(dev.mac);
    }
    return names.join(QStringLiteral(", "));
}

bool SmartRoutingController::isRemoteAudioSourceActive() const
{
    if (!m_audioSource.has_value())
        return false;

    if (m_audioSource->type == AudioSourceType::None)
        return false;

    if (m_localMac.isEmpty())
        return true;

    return m_audioSource->mac != m_localMac;
}

bool SmartRoutingController::shouldActivateAudioOnEarDetection() const
{
    if (!m_enabled)
        return true;

    if (isRemoteAudioSourceActive())
        return false;

    if (m_hasOwnershipState && !m_ownsConnection)
        return false;

    return true;
}

bool SmartRoutingController::handlePacket(const QByteArray &data)
{
    if (data.startsWith(AirPodsPackets::OwnsConnection::HEADER))
    {
        if (auto state = AirPodsPackets::OwnsConnection::parseState(data))
        {
            handleOwnsConnection(state.value());
            return true;
        }
        return false;
    }

    if (data.startsWith(CONNECTED_DEVICES_HEADER))
    {
        if (auto devices = parseConnectedDevices(data))
        {
            handleConnectedDevices(devices.value());
            return true;
        }
        return false;
    }

    if (data.startsWith(AUDIO_SOURCE_HEADER))
    {
        if (auto source = parseAudioSource(data))
        {
            handleAudioSource(source.value());
            return true;
        }
        return false;
    }

    if (data.startsWith(RESPONSE_HEADER))
    {
        if (auto response = parseSmartRoutingResponse(data))
        {
            handleSmartRoutingResponse(response.value());
            return true;
        }
        return false;
    }

    return false;
}

void SmartRoutingController::handleOwnsConnection(bool owns)
{
    const bool previouslyOwned = m_ownsConnection;
    const bool hadState = m_hasOwnershipState;

    m_ownsConnection = owns;
    m_hasOwnershipState = true;

    LOG_INFO("AACP connection ownership state received: " << (owns ? "owned" : "not owned"));

    if (!owns && m_enabled)
    {
        m_activateAudioTimer->stop();
        if (previouslyOwned)
        {
            LOG_INFO("Lost connection ownership to another device; pausing media and releasing A2DP");
            startOwnershipLossCooldown();
            emit yieldAudioRequested(QStringLiteral("another device"));
        }
        else if (!hadState)
        {
            LOG_INFO("Connected without audio ownership; keeping A2DP released until takeover");
            emit yieldAudioRequested(QStringLiteral("another device"));
        }
    }

    emit stateChanged();
}

void SmartRoutingController::handleConnectedDevices(const QList<ConnectedDevice> &devices)
{
    const QList<ConnectedDevice> oldDevices = m_connectedDevices;
    QList<ConnectedDevice> updatedDevices = devices;

    // Preserve previously learned device names/types across updates and reconnects (3+ devices).
    for (auto &newDev : updatedDevices)
    {
        if (m_knownPeerTypes.contains(newDev.mac))
        {
            newDev.deviceType = m_knownPeerTypes.value(newDev.mac);
        }
        else
        {
            for (const auto &oldDev : oldDevices)
            {
                if (oldDev.mac == newDev.mac && !oldDev.deviceType.isEmpty())
                {
                    newDev.deviceType = oldDev.deviceType;
                    m_knownPeerTypes.insert(newDev.mac, oldDev.deviceType);
                    break;
                }
            }
        }
        LOG_INFO("Connected AirPods peer: " << newDev.mac
                 << " info1=0x" << QString::number(newDev.info1, 16)
                 << " info2=0x" << QString::number(newDev.info2, 16));
    }

    m_connectedDevices = updatedDevices;

    if (m_enabled && isValidMac(m_localMac))
    {
        for (const auto &newDev : m_connectedDevices)
        {
            if (newDev.mac == m_localMac)
                continue;

            bool alreadyKnown = false;
            for (const auto &oldDev : oldDevices)
            {
                if (oldDev.mac == newDev.mac)
                {
                    alreadyKnown = true;
                    break;
                }
            }

            if (!alreadyKnown)
            {
                LOG_INFO("New multi-device peer detected (" << newDev.mac << "); registering TiPi peer");
                const QByteArray mediaInfo = createMediaInformationNewDevicePacket(m_localMac, newDev.mac, m_deviceLabel);
                if (!mediaInfo.isEmpty())
                    emit sendPacketRequested(mediaInfo, QStringLiteral("SmartRouting media info (new device) written: "));

                const QByteArray addTipi = createAddTiPiDevicePacket(m_localMac, newDev.mac, m_deviceLabel);
                if (!addTipi.isEmpty())
                    emit sendPacketRequested(addTipi, QStringLiteral("SmartRouting AddTiPi packet written: "));
            }
        }
    }

    emit stateChanged();
}

void SmartRoutingController::handleAudioSource(const AudioSource &source)
{
    m_audioSource = source;
    LOG_INFO("Audio source changed: mac=" << source.mac << " type=" << static_cast<int>(source.type));

    if (source.type == AudioSourceType::None)
    {
        m_disconnectedBecauseReversed = false;
    }
    else if (m_enabled && !m_localMac.isEmpty() && source.mac != m_localMac)
    {
        const QString peerName = deviceLabelForMac(source.mac);
        LOG_INFO("Remote device " << peerName << " (" << source.mac << ") became active audio source; yielding ownership");
        m_activateAudioTimer->stop();
        m_ownsConnection = false;
        m_hasOwnershipState = true;
        startOwnershipLossCooldown();

        emit sendPacketRequested(
            AirPodsPackets::OwnsConnection::RELEASE,
            QStringLiteral("OwnsConnection release packet written: "));
        emit yieldAudioRequested(peerName);
    }

    emit stateChanged();
}

void SmartRoutingController::handleSmartRoutingResponse(const SmartRoutingResponse &response)
{
    if (!response.detectedDeviceType.isEmpty())
    {
        m_knownPeerTypes.insert(response.senderMac, response.detectedDeviceType);
        for (auto &dev : m_connectedDevices)
        {
            if (dev.mac == response.senderMac)
            {
                dev.deviceType = response.detectedDeviceType;
                break;
            }
        }
    }

    const QString peerName = deviceLabelForMac(response.senderMac, response.detectedDeviceType);
    LOG_INFO("SmartRouting response from " << peerName << " (" << response.senderMac << ")"
             << " setOwnershipToFalse=" << response.setOwnershipToFalse
             << " reverseBannerTapped=" << response.reverseBannerTapped
             << " showNearbyUI=" << response.showNearbyUI);

    if (response.setOwnershipToFalse && m_enabled)
    {
        if (response.reverseBannerTapped)
        {
            m_disconnectedBecauseReversed = true;
        }
        m_activateAudioTimer->stop();
        m_ownsConnection = false;
        m_hasOwnershipState = true;
        startOwnershipLossCooldown();

        emit sendPacketRequested(
            AirPodsPackets::OwnsConnection::RELEASE,
            QStringLiteral("OwnsConnection release packet written: "));
        emit yieldAudioRequested(peerName);
        emit showNotificationRequested(
            tr("Audio Moved"),
            tr("AirPods switched to %1").arg(peerName));
    }
    else if (response.showNearbyUI && m_enabled)
    {
        emit showNotificationRequested(
            tr("Audio Moved"),
            tr("AirPods switched to %1").arg(peerName));
    }

    emit stateChanged();
}

bool SmartRoutingController::requestTakeOver(bool manual, bool reverse, bool budsInEar)
{
    if (!manual)
    {
        if (!m_enabled)
        {
            LOG_DEBUG("SmartRouting auto-switch disabled; skipping automatic takeover");
            return false;
        }
        if (m_recentlyLostOwnership)
        {
            LOG_DEBUG("Recently lost ownership; skipping automatic takeover during cooldown");
            return false;
        }
        if (!budsInEar)
        {
            LOG_INFO("Media playback started but buds not in ear; skipping automatic takeover");
            return false;
        }
        if (m_disconnectedBecauseReversed)
        {
            LOG_INFO("Other device reversed takeover; waiting for manual takeover or remote audio stop");
            return false;
        }
    }

    const bool needsTakeOver = manual || reverse || !m_ownsConnection || isRemoteAudioSourceActive();
    if (!needsTakeOver)
    {
        LOG_DEBUG("Already own AACP connection and no remote audio source active; skipping takeover");
        return false;
    }

    LOG_INFO("Taking over AirPods audio ownership (manual=" << manual << ", reverse=" << reverse << ")");
    m_disconnectedBecauseReversed = false;
    m_recentlyLostOwnership = false;
    m_ownershipCooldownTimer->stop();
    m_ownsConnection = true;
    m_hasOwnershipState = true;

    emit sendPacketRequested(
        AirPodsPackets::OwnsConnection::OWN,
        QStringLiteral("OwnsConnection acquire packet written: "));

    const bool hasPeers = hasOtherConnectedDevices();
    for (const auto &dev : m_connectedDevices)
    {
        if (!m_localMac.isEmpty() && dev.mac == m_localMac)
            continue;

        if (isValidMac(m_localMac))
        {
            const QByteArray mediaInfo = createMediaInformationPacket(m_localMac, dev.mac, true, m_deviceLabel);
            if (!mediaInfo.isEmpty())
                emit sendPacketRequested(mediaInfo, QStringLiteral("SmartRouting media information written: "));
        }

        if (reverse)
        {
            const QByteArray reversePkt = createHijackReversedPacket(dev.mac);
            if (!reversePkt.isEmpty())
                emit sendPacketRequested(reversePkt, QStringLiteral("SmartRouting hijack reversed written: "));
        }
        else
        {
            const QByteArray showUiPkt = createSmartRoutingShowUIPacket(dev.mac);
            if (!showUiPkt.isEmpty())
                emit sendPacketRequested(showUiPkt, QStringLiteral("SmartRouting show nearby UI written: "));

            const QByteArray hijackPkt = createHijackRequestPacket(dev.mac);
            if (!hijackPkt.isEmpty())
                emit sendPacketRequested(hijackPkt, QStringLiteral("SmartRouting hijack request written: "));
        }
    }

    if (hasPeers)
    {
        // Delay A2DP activation slightly so paced hijack packets are processed by AirPods & peer first.
        m_activateAudioTimer->start();
        emit showNotificationRequested(
            tr("Audio Connected"),
            tr("AirPods switched to this PC"));
    }
    else
    {
        emit activateAudioRequested();
    }

    emit stateChanged();
    return true;
}

void SmartRoutingController::reset()
{
    resetConnectionState();
    m_knownPeerTypes.clear();
}

void SmartRoutingController::resetConnectionState()
{
    m_ownershipCooldownTimer->stop();
    m_activateAudioTimer->stop();
    m_ownsConnection = false;
    m_hasOwnershipState = false;
    m_recentlyLostOwnership = false;
    m_disconnectedBecauseReversed = false;
    m_connectedDevices.clear();
    m_audioSource.reset();
    emit stateChanged();
}

void SmartRoutingController::startOwnershipLossCooldown()
{
    m_recentlyLostOwnership = true;
    m_ownershipCooldownTimer->start();
}

QString SmartRoutingController::deviceLabelForMac(const QString &mac, const QString &fallback) const
{
    for (const auto &dev : m_connectedDevices)
    {
        if (dev.mac == mac && !dev.deviceType.isEmpty())
            return dev.deviceType;
    }
    if (m_knownPeerTypes.contains(mac))
        return m_knownPeerTypes.value(mac);
    if (!fallback.isEmpty())
        return fallback;
    return tr("Other device");
}

bool SmartRoutingController::isVendorIdSpoofed(const QString &confPath)
{
    QFile file(confPath);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return false;

    static const QRegularExpression deviceIdRe(
        QStringLiteral("^\\s*DeviceID\\s*=\\s*bluetooth:004[Cc]:"),
        QRegularExpression::CaseInsensitiveOption);

    QTextStream in(&file);
    while (!in.atEnd())
    {
        const QString line = in.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        if (deviceIdRe.match(line).hasMatch())
            return true;
    }
    return false;
}
