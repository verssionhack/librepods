#include "mediacontroller.h"
#include "logger.h"
#include "eardetection.hpp"
#include "playerstatuswatcher.h"
#include "pulseaudiocontroller.h"

#include <QDebug>
#include <QProcess>
#include <QThread>
#include <QTimer>
#include <QRegularExpression>
#include <QDBusConnection>
#include <QDBusConnectionInterface>

MediaController::MediaController(QObject *parent) : QObject(parent) {
  m_pulseAudio = new PulseAudioController(this);
  if (!m_pulseAudio->initialize())
  {
    LOG_ERROR("Failed to initialize PulseAudio controller");
  }
}

void MediaController::handleEarDetection(EarDetection *earDetection, bool allowActivateA2dp)
{
  if (earDetectionBehavior == Disabled)
  {
    LOG_DEBUG("Ear detection is disabled, ignoring status");
    return;
  }

  bool primaryInEar = earDetection->isPrimaryInEar();
  bool secondaryInEar = earDetection->isSecondaryInEar();

  LOG_DEBUG("Ear detection status: primaryInEar="
            << primaryInEar << ", secondaryInEar=" << secondaryInEar
            << ", isAirPodsActive=" << isActiveOutputDeviceAirPods()
            << ", allowActivateA2dp=" << allowActivateA2dp);

  // First handle playback pausing based on selected behavior
  bool shouldPause = false;
  bool shouldResume = false;

  if (earDetectionBehavior == PauseWhenOneRemoved)
  {
    shouldPause = !primaryInEar || !secondaryInEar;
    shouldResume = primaryInEar && secondaryInEar;
  }
  else if (earDetectionBehavior == PauseWhenBothRemoved)
  {
    shouldPause = !primaryInEar && !secondaryInEar;
    shouldResume = primaryInEar || secondaryInEar;
  }

  if (shouldPause && isActiveOutputDeviceAirPods())
  {
    if (getCurrentMediaState() == Playing)
    {
      LOG_DEBUG("Pausing playback for ear detection");
      pause();
    }
  }

  // Then handle device profile switching
  if (primaryInEar || secondaryInEar)
  {
    LOG_INFO("At least one AirPod is in ear");
    if (allowActivateA2dp)
    {
      activateA2dpProfile();

      // Resume if conditions are met and we previously paused
      if (shouldResume && !pausedByAppServices.isEmpty() && isActiveOutputDeviceAirPods())
      {
        play();
      }
    }
    else
    {
      LOG_DEBUG("Skipping A2DP activation on ear detection because another device owns audio");
    }
  }
  else
  {
    LOG_INFO("Both AirPods are out of ear");
    removeAudioOutputDevice();
  }
}

void MediaController::setEarDetectionBehavior(EarDetectionBehavior behavior)
{
  earDetectionBehavior = behavior;
  LOG_INFO("Set ear detection behavior to: " << behavior);
}

void MediaController::followMediaChanges() {
  playerStatusWatcher = new PlayerStatusWatcher("", this);
  connect(playerStatusWatcher, &PlayerStatusWatcher::playbackStatusChanged,
          this, [this](const QString &status)
          {
            LOG_DEBUG("Playback status changed: " << status);
            MediaState state = mediaStateFromPlayerctlOutput(status);
            if (state == MediaState::Playing && getPlayingMediaPlayers().isEmpty()) {
              LOG_DEBUG("Ignoring Playing signal with no active local MPRIS player");
              return;
            }
            emit mediaStateChanged(state);
          });
}

bool MediaController::isActiveOutputDeviceAirPods() {
  QString defaultSink = m_pulseAudio->getDefaultSink();
  LOG_DEBUG("Default sink: " << defaultSink);
  return defaultSink.contains(connectedDeviceMacAddress);
}

void MediaController::handleConversationalAwareness(const QByteArray &data) {
    if (data.size() < 10) {
        LOG_ERROR("Invalid conversational awareness packet");
        return;
    }

    uint8_t flag = (uint8_t)data[9];

    switch (flag) {
    case 0x01:
        LOG_INFO("Conversational awareness event: voice detected");

        if (initialVolume == -1 && isActiveOutputDeviceAirPods()) {
            QString sink = m_pulseAudio->getDefaultSink();
            initialVolume = m_pulseAudio->getSinkVolume(sink);
            LOG_DEBUG("Initial volume saved: " << initialVolume << "%");
        }

        if (initialVolume != -1) {
            QString sink = m_pulseAudio->getDefaultSink();
            int target = initialVolume * 0.20;
            m_pulseAudio->setSinkVolume(sink, target);
            LOG_INFO("Volume lowered to " << target << "%");
        }
        break;

    case 0x08:
        LOG_INFO("Conversational awareness disabled");
        initialVolume = -1;
        break;

    case 0x09:
        LOG_INFO("Conversational awareness enabled");
        break;

    default:
        LOG_INFO("Conversational awareness event: voice ended");

        if (initialVolume != -1 && isActiveOutputDeviceAirPods()) {
            QString sink = m_pulseAudio->getDefaultSink();
            m_pulseAudio->setSinkVolume(sink, initialVolume);
            LOG_INFO("Volume restored to " << initialVolume << "%");
            initialVolume = -1;
        }
        break;
    }
}


bool MediaController::isA2dpProfileAvailable() {
  if (m_deviceOutputName.isEmpty()) {
    return false;
  }

  return m_pulseAudio->isProfileAvailable(m_deviceOutputName, "a2dp-sink-sbc_xq") || 
         m_pulseAudio->isProfileAvailable(m_deviceOutputName, "a2dp-sink-sbc") ||
         m_pulseAudio->isProfileAvailable(m_deviceOutputName, "a2dp-sink");
}

QString MediaController::getPreferredA2dpProfile() {
  if (m_deviceOutputName.isEmpty()) {
    return QString();
  }

  if (!m_cachedA2dpProfile.isEmpty() && 
      m_pulseAudio->isProfileAvailable(m_deviceOutputName, m_cachedA2dpProfile)) {
    return m_cachedA2dpProfile;
  }

  QStringList profiles = {"a2dp-sink-sbc_xq", "a2dp-sink-sbc", "a2dp-sink"};

  for (const QString &profile : profiles) {
    if (m_pulseAudio->isProfileAvailable(m_deviceOutputName, profile)) {
      LOG_INFO("Selected best available A2DP profile: " << profile);
      m_cachedA2dpProfile = profile;
      return profile;
    }
  }

  m_cachedA2dpProfile.clear();
  return QString();
}

bool MediaController::restartWirePlumber() {
  LOG_INFO("Restarting WirePlumber to rediscover A2DP profiles");
  int result = QProcess::execute("systemctl", QStringList() << "--user" << "restart" << "wireplumber");
  if (result == 0) {
    LOG_INFO("WirePlumber restarted successfully");
    QThread::sleep(2);
    return true;
  } else {
    LOG_ERROR("Failed to restart WirePlumber. Do you use wireplumber?");
    return false;
  }
}

void MediaController::activateA2dpProfile(bool forceReset) {
  if (connectedDeviceMacAddress.isEmpty()) {
    LOG_WARN("Connected device MAC address is empty, cannot activate A2DP profile");
    return;
  }

  if (m_deviceOutputName.isEmpty()) {
    m_deviceOutputName = getAudioDeviceName();
  }
  if (m_deviceOutputName.isEmpty()) {
    LOG_WARN("Output device name is empty, cannot activate A2DP profile");
    return;
  }

  if (!isA2dpProfileAvailable()) {
    LOG_WARN("A2DP profile not available, attempting to restart WirePlumber");
    if (restartWirePlumber()) {
      m_deviceOutputName = getAudioDeviceName();
      if (!isA2dpProfileAvailable()) {
        LOG_ERROR("A2DP profile still not available after WirePlumber restart");
        return;
      }
    } else {
      LOG_ERROR("Could not restart WirePlumber, A2DP profile unavailable");
      return;
    }
  }

  QString preferredProfile = getPreferredA2dpProfile();
  if (preferredProfile.isEmpty()) {
    LOG_ERROR("No suitable A2DP profile found");
    return;
  }

  auto applyProfileAndSetDefault = [this, preferredProfile]() {
    LOG_INFO("Activating A2DP profile for AirPods: " << preferredProfile);
    if (!m_pulseAudio->setCardProfile(m_deviceOutputName, preferredProfile)) {
      LOG_ERROR("Failed to activate A2DP profile: " << preferredProfile);
      return;
    }
    LOG_INFO("A2DP profile activated successfully");

    // Ensure AirPods sink becomes the active default output after WirePlumber creates it
    QTimer::singleShot(250, this, [this]() {
      QString sinkName = m_pulseAudio->getSinkNameForDevice(connectedDeviceMacAddress);
      if (!sinkName.isEmpty()) {
        m_pulseAudio->setDefaultSink(sinkName);
        LOG_INFO("Set default audio sink to AirPods: " << sinkName);
      }
    });
  };

  if (forceReset) {
    QString currentProfile = m_pulseAudio->getActiveCardProfile(m_deviceOutputName);
    if (currentProfile.startsWith("a2dp")) {
      LOG_INFO("Resetting active A2DP profile via off -> " << preferredProfile << " to cleanly re-acquire BlueZ transport");
      m_pulseAudio->setCardProfile(m_deviceOutputName, "off");
      QTimer::singleShot(150, this, applyProfileAndSetDefault);
      return;
    }
  }

  applyProfileAndSetDefault();
}

void MediaController::removeAudioOutputDevice() {
  if (connectedDeviceMacAddress.isEmpty()) {
    LOG_WARN("Connected device MAC address is empty, cannot remove audio output device");
    return;
  }
  if (m_deviceOutputName.isEmpty()) {
    m_deviceOutputName = getAudioDeviceName();
  }
  if (m_deviceOutputName.isEmpty()) {
    LOG_WARN("Output device name is empty, cannot remove audio output device");
    return;
  }
  
  LOG_INFO("Removing AirPods as audio output device");
  if (!m_pulseAudio->setCardProfile(m_deviceOutputName, "off")) {
    LOG_ERROR("Failed to remove AirPods as audio output device");
  }
}

void MediaController::setConnectedDeviceMacAddress(const QString &macAddress) {
  connectedDeviceMacAddress = macAddress;
  m_deviceOutputName = getAudioDeviceName();
  m_cachedA2dpProfile.clear();
  LOG_INFO("Device output name set to: " << m_deviceOutputName);
}

QString MediaController::getAirPodsSinkName() {
  if (connectedDeviceMacAddress.isEmpty() || !m_pulseAudio) {
    return QString();
  }
  return m_pulseAudio->getSinkNameForDevice(connectedDeviceMacAddress);
}

int MediaController::getAirPodsSinkVolume() {
  QString sink = getAirPodsSinkName();
  if (sink.isEmpty() || !m_pulseAudio) {
    return -1;
  }
  return m_pulseAudio->getSinkVolume(sink);
}

bool MediaController::setAirPodsSinkVolume(int volumePercent) {
  QString sink = getAirPodsSinkName();
  if (sink.isEmpty() || !m_pulseAudio) {
    return false;
  }
  return m_pulseAudio->setSinkVolume(sink, qBound(0, volumePercent, 100));
}

MediaController::MediaState MediaController::mediaStateFromPlayerctlOutput(
    const QString &output) const {
  if (output == "Playing") {
    return MediaState::Playing;
  } else if (output == "Paused") {
    return MediaState::Paused;
  } else {
    return MediaState::Stopped;
  }
}

MediaController::MediaState MediaController::getCurrentMediaState() const
{
  return mediaStateFromPlayerctlOutput(PlayerStatusWatcher::getCurrentPlaybackStatus(""));
}

QStringList MediaController::getPlayingMediaPlayers()
{
  QStringList playingServices;
  QDBusConnection bus = QDBusConnection::sessionBus();

  QStringList services = bus.interface()->registeredServiceNames().value();
  for (const QString &service : services)
  {
    if (!service.startsWith("org.mpris.MediaPlayer2.") ||
        service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_"))
    {
      continue;
    }

    QDBusInterface playerInterface(
        service,
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        bus);

    if (!playerInterface.isValid())
    {
      continue;
    }

    QVariant playbackStatus = playerInterface.property("PlaybackStatus");
    if (playbackStatus.isValid() && playbackStatus.toString() == "Playing")
    {
      playingServices << service;
      LOG_DEBUG("Found playing service: " << service);
    }
  }

  return playingServices;
}

void MediaController::play()
{
  if (pausedByAppServices.isEmpty())
  {
    LOG_INFO("No services to resume");
    return;
  }

  QDBusConnection bus = QDBusConnection::sessionBus();
  int resumedCount = 0;

  for (const QString &service : pausedByAppServices)
  {
    QDBusInterface playerInterface(
        service,
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        bus);

    if (!playerInterface.isValid())
    {
      LOG_WARN("Service no longer available: " << service);
      continue;
    }

    QDBusReply<void> reply = playerInterface.call("Play");
    if (reply.isValid())
    {
      LOG_INFO("Resumed playback for: " << service);
      resumedCount++;
    }
    else
    {
      LOG_ERROR("Failed to resume " << service << ": " << reply.error().message());
    }
  }

  if (resumedCount > 0)
  {
    LOG_INFO("Resumed " << resumedCount << " media player(s) via DBus");
    pausedByAppServices.clear();
  }
  else
  {
    LOG_ERROR("Failed to resume any media players via DBus");
  }
}

void MediaController::pause()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  QStringList services = bus.interface()->registeredServiceNames().value();

  pausedByAppServices.clear();
  int pausedCount = 0;

  for (const QString &service : services)
  {
    if (!service.startsWith("org.mpris.MediaPlayer2.") ||
        service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_"))
    {
      continue;
    }

    QDBusInterface playerInterface(
        service,
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        bus);

    if (!playerInterface.isValid())
    {
      continue;
    }

    QVariant playbackStatus = playerInterface.property("PlaybackStatus");
    LOG_DEBUG("PlaybackStatus for " << service << ": " << playbackStatus.toString());
    if (!playbackStatus.isValid() || playbackStatus.toString() != "Playing")
    {
      continue;
    }

    QDBusReply<void> reply = playerInterface.call("Pause");
    LOG_DEBUG("Pausing service: " << service);
    if (reply.isValid())
    {
      LOG_INFO("Paused playback for: " << service);
      pausedByAppServices << service;
      pausedCount++;
    }
    else
    {
      LOG_ERROR("Failed to pause " << service << ": " << reply.error().message());
    }
  }

  if (pausedCount > 0)
  {
    LOG_INFO("Paused " << pausedCount << " media player(s) via DBus");
  }
  else
  {
    LOG_INFO("No playing media players found to pause");
  }
}

void MediaController::pauseAllMedia()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  QStringList services = bus.interface()->registeredServiceNames().value();

  pausedByAppServices.clear();
  int pausedCount = 0;

  for (const QString &service : services)
  {
    if (!service.startsWith("org.mpris.MediaPlayer2.") ||
        service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_"))
    {
      continue;
    }

    QDBusInterface playerInterface(
        service,
        "/org/mpris/MediaPlayer2",
        "org.mpris.MediaPlayer2.Player",
        bus);

    if (!playerInterface.isValid())
    {
      continue;
    }

    QVariant playbackStatus = playerInterface.property("PlaybackStatus");
    if (!playbackStatus.isValid() || playbackStatus.toString() != "Playing")
    {
      continue;
    }

    QDBusReply<void> reply = playerInterface.call("Pause");
    if (reply.isValid())
    {
      LOG_INFO("Paused playback due to device switch: " << service);
      pausedCount++;
    }
    else
    {
      LOG_ERROR("Failed to pause " << service << ": " << reply.error().message());
    }
  }

  if (pausedCount > 0)
  {
    LOG_INFO("Paused " << pausedCount << " media player(s) after ownership yield");
  }
}

void MediaController::nextTrack()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  QStringList services = bus.interface()->registeredServiceNames().value();
  QString target;
  for (const QString &service : services)
  {
    if (!service.startsWith("org.mpris.MediaPlayer2.") ||
        service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_"))
      continue;

    QDBusInterface iface(service, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", bus);
    if (!iface.isValid())
      continue;
    if (iface.property("PlaybackStatus").toString() == "Playing")
    {
      target = service;
      break;
    }
    if (target.isEmpty())
      target = service;
  }
  if (!target.isEmpty())
  {
    QDBusInterface iface(target, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", bus);
    iface.call("Next");
    LOG_INFO("Sent Next track command to: " << target);
  }
}

void MediaController::previousTrack()
{
  QDBusConnection bus = QDBusConnection::sessionBus();
  QStringList services = bus.interface()->registeredServiceNames().value();
  QString target;
  for (const QString &service : services)
  {
    if (!service.startsWith("org.mpris.MediaPlayer2.") ||
        service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_"))
      continue;

    QDBusInterface iface(service, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", bus);
    if (!iface.isValid())
      continue;
    if (iface.property("PlaybackStatus").toString() == "Playing")
    {
      target = service;
      break;
    }
    if (target.isEmpty())
      target = service;
  }
  if (!target.isEmpty())
  {
    QDBusInterface iface(target, "/org/mpris/MediaPlayer2", "org.mpris.MediaPlayer2.Player", bus);
    iface.call("Previous");
    LOG_INFO("Sent Previous track command to: " << target);
  }
}

MediaController::~MediaController() {
}

QString MediaController::getAudioDeviceName()
{
  if (connectedDeviceMacAddress.isEmpty()) { return QString(); }

  QString cardName = m_pulseAudio->getCardNameForDevice(connectedDeviceMacAddress);
  if (cardName.isEmpty()) {
    LOG_ERROR("No matching Bluetooth card found for MAC address: " << connectedDeviceMacAddress);
  }
  return cardName;
}