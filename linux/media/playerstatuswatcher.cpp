#include "playerstatuswatcher.h"
#include <QDBusConnection>
#include <QDBusPendingReply>
#include <QVariantMap>
#include <QDBusReply>
#include <QDBusConnectionInterface>

PlayerStatusWatcher::PlayerStatusWatcher(const QString &playerService, QObject *parent)
    : QObject(parent),
      m_playerService(playerService),
      m_iface(new QDBusInterface(playerService, "/org/mpris/MediaPlayer2",
                                 "org.mpris.MediaPlayer2.Player", QDBusConnection::sessionBus(), this)),
      m_serviceWatcher(new QDBusServiceWatcher(playerService, QDBusConnection::sessionBus(),
                                               QDBusServiceWatcher::WatchForOwnerChange, this)),
      m_pollTimer(new QTimer(this))
{
    QDBusConnection::sessionBus().connect(
        playerService, "/org/mpris/MediaPlayer2", "org.freedesktop.DBus.Properties",
        "PropertiesChanged", this, SLOT(onPropertiesChanged(QString,QVariantMap,QStringList))
    );
    connect(m_serviceWatcher, &QDBusServiceWatcher::serviceOwnerChanged,
            this, &PlayerStatusWatcher::onServiceOwnerChanged);

    // Polling fallback ensures playback transitions from players that do not reliably
    // emit D-Bus PropertiesChanged (e.g., some Electron/Chromium MPRIS players) are detected.
    m_pollTimer->setInterval(500);
    connect(m_pollTimer, &QTimer::timeout, this, &PlayerStatusWatcher::pollPlaybackStatus);
    m_pollTimer->start();

    updateStatus();
}

void PlayerStatusWatcher::onPropertiesChanged(const QString &interface,
                                              const QVariantMap &changed,
                                              const QStringList &)
{
    if (interface == "org.mpris.MediaPlayer2.Player" && changed.contains("PlaybackStatus")) {
        const QString status = changed.value("PlaybackStatus").toString();
        m_wasPlaying = (status == "Playing");
        emit playbackStatusChanged(status);
    }
}

void PlayerStatusWatcher::pollPlaybackStatus()
{
    const bool isPlaying = (getCurrentPlaybackStatus(m_playerService) == "Playing");
    if (isPlaying && !m_wasPlaying) {
        m_wasPlaying = true;
        emit playbackStatusChanged(QStringLiteral("Playing"));
    } else if (!isPlaying && m_wasPlaying) {
        m_wasPlaying = false;
        emit playbackStatusChanged(QStringLiteral("Paused"));
    }
}

void PlayerStatusWatcher::updateStatus() {
    QVariant reply = m_iface->property("PlaybackStatus");
    if (reply.isValid()) {
        emit playbackStatusChanged(reply.toString());
    }
}

void PlayerStatusWatcher::onServiceOwnerChanged(const QString &name, const QString &, const QString &newOwner)
{
    if (name == m_playerService && newOwner.isEmpty()) {
        emit playbackStatusChanged(""); // player disappeared
    } else if (name == m_playerService && !newOwner.isEmpty()) {
        updateStatus(); // player appeared/reappeared
    }
}

QString PlayerStatusWatcher::getCurrentPlaybackStatus(const QString &playerService)
{
    QDBusConnection bus = QDBusConnection::sessionBus();
    QStringList services = bus.interface()->registeredServiceNames().value();

    for (const QString &service : services) {
        if (service.startsWith("org.mpris.MediaPlayer2.") &&
            !service.startsWith("org.mpris.MediaPlayer2.kdeconnect.mpris_")) {
            QDBusInterface iface(service, "/org/mpris/MediaPlayer2",
                               "org.mpris.MediaPlayer2.Player", bus);
            
            if (iface.isValid()) {
                QVariant status = iface.property("PlaybackStatus");
                if (status.isValid() && status.toString() == "Playing") {
                    return status.toString();
                }
            }
        }
    }

    return QString();
}