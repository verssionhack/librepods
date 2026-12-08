#include "trayiconmanager.h"

#include <QSystemTrayIcon>
#include <QMenu>
#include <QAction>
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <QColor>
#include <QActionGroup>
#include <QPixmap>

using namespace AirpodsTrayApp::Enums;

TrayIconManager::TrayIconManager(QObject *parent) : QObject(parent)
{
    trayIcon = new QSystemTrayIcon(QIcon(":/icons/assets/airpods.png"), this);
    trayMenu = new QMenu();

    setupMenuActions();

    trayIcon->setContextMenu(trayMenu);
    connect(trayIcon, &QSystemTrayIcon::activated, this, &TrayIconManager::onTrayIconActivated);

    refreshStatusBar();
    trayIcon->show();
}

void TrayIconManager::showNotification(const QString &title, const QString &message)
{
    if (!m_notificationsEnabled)
        return;
    trayIcon->showMessage(title, message, QSystemTrayIcon::Information, 3000);
}

void TrayIconManager::setStatusBarMode(int mode)
{
    mode = qBound(static_cast<int>(AutoMode), mode, static_cast<int>(IconOnlyMode));
    if (m_statusBarMode == mode)
        return;

    m_statusBarMode = mode;
    if (statusModeGroup)
    {
        for (QAction *action : statusModeGroup->actions())
            action->setChecked(action->data().toInt() == mode);
    }
    emit statusBarModeChanged(mode);
    renderStatusIcon();
}

void TrayIconManager::updateBatteryStatus(const QString &status)
{
    m_batteryStatus = status;
    m_minBatteryLevel = parseMinBattery(status);
    refreshStatusBar();
}

void TrayIconManager::updateNoiseControlState(NoiseControlMode mode)
{
    m_noiseMode = mode;
    QList<QAction *> actions = noiseControlGroup->actions();
    for (QAction *action : actions)
    {
        action->setChecked(action->data().toInt() == static_cast<int>(mode));
    }
    refreshStatusBar();
}

void TrayIconManager::updateConversationalAwareness(bool enabled)
{
    caToggleAction->setChecked(enabled);
}

void TrayIconManager::updateConnectionStatus(
    bool connected,
    const QString &deviceName,
    bool ownsAudio,
    const QString &otherPeers)
{
    m_connected = connected;
    if (!deviceName.isEmpty())
        m_deviceName = deviceName;
    m_ownsAudio = ownsAudio;
    m_otherPeers = otherPeers;
    refreshStatusBar();
}

void TrayIconManager::updateSoundLevel(int currentDb, const QString &category, int capDb)
{
    const bool iconNeedsUpdate =
        (m_statusBarMode == SoundLevelMode && currentDb != m_currentDb) ||
        (m_statusBarMode == AutoMode && ((currentDb >= 80) != (m_currentDb >= 80) ||
                                         (currentDb >= 80 && currentDb != m_currentDb))) ||
        (category != m_splCategory);

    m_currentDb = currentDb;
    m_splCategory = category;
    m_capDb = capDb;

    if (soundLevelSummaryAction)
    {
        soundLevelSummaryAction->setVisible(m_connected);
        soundLevelSummaryAction->setText(
            m_currentDb > 0
                ? tr("Audio Level: %1 dB (%2) · Cap %3 dB").arg(m_currentDb).arg(m_splCategory).arg(m_capDb)
                : tr("Audio Level: Silent · Cap %1 dB").arg(m_capDb));
    }

    // Update tooltip continuously
    QStringList tooltipLines;
    tooltipLines << QStringLiteral("%1 · %2").arg(m_deviceName, m_connected ? tr("Connected") : tr("Disconnected"));
    if (!m_batteryStatus.isEmpty())
        tooltipLines << tr("Battery: %1").arg(m_batteryStatus);
    if (m_connected)
    {
        tooltipLines << tr("Noise Control: %1").arg(noiseModeLabel(m_noiseMode));
        tooltipLines << (m_currentDb > 0
                             ? tr("Audio Level: %1 dB (%2) · Cap %3 dB").arg(m_currentDb).arg(m_splCategory).arg(m_capDb)
                             : tr("Audio Level: Silent · Cap %1 dB").arg(m_capDb));
        if (!m_otherPeers.isEmpty())
            tooltipLines << tr("Peers: %1").arg(m_otherPeers);
        else if (!m_ownsAudio)
            tooltipLines << tr("Audio routed to another device");
    }
    trayIcon->setToolTip(tooltipLines.join('\n'));

    if (iconNeedsUpdate)
        renderStatusIcon();
}

void TrayIconManager::updateChargingState(bool anyPodCharging)
{
    if (m_anyPodCharging != anyPodCharging)
    {
        m_anyPodCharging = anyPodCharging;
        renderStatusIcon();
    }
}

void TrayIconManager::resetTrayIcon()
{
    m_connected = false;
    m_batteryStatus.clear();
    m_minBatteryLevel = -1;
    m_anyPodCharging = false;
    m_currentDb = 0;
    m_splCategory = QStringLiteral("Silent");
    m_otherPeers.clear();
    m_ownsAudio = true;
    refreshStatusBar();
}

void TrayIconManager::setupMenuActions()
{
    // Live status summary header (non-clickable info rows like macOS menu bar)
    statusHeaderAction = new QAction(tr("AirPods — Disconnected"), trayMenu);
    statusHeaderAction->setEnabled(false);
    QFont boldFont = statusHeaderAction->font();
    boldFont.setBold(true);
    statusHeaderAction->setFont(boldFont);
    trayMenu->addAction(statusHeaderAction);

    batterySummaryAction = new QAction(trayMenu);
    batterySummaryAction->setEnabled(false);
    batterySummaryAction->setVisible(false);
    trayMenu->addAction(batterySummaryAction);

    soundLevelSummaryAction = new QAction(trayMenu);
    soundLevelSummaryAction->setEnabled(false);
    soundLevelSummaryAction->setVisible(false);
    trayMenu->addAction(soundLevelSummaryAction);

    trayMenu->addSeparator();

    // Open action
    QAction *openAction = new QAction(tr("Open LibrePods"), trayMenu);
    trayMenu->addAction(openAction);
    connect(openAction, &QAction::triggered, qApp, [this]() { emit openApp(); });

    // Settings Menu
    QAction *settingsMenu = new QAction(tr("Settings"), trayMenu);
    trayMenu->addAction(settingsMenu);
    connect(settingsMenu, &QAction::triggered, qApp, [this]() { emit openSettings(); });

    // Switch Audio Here (Apple / Multi-Device Takeover)
    switchAudioAction = new QAction(tr("Switch Audio Here"), trayMenu);
    trayMenu->addAction(switchAudioAction);
    connect(switchAudioAction, &QAction::triggered, this, [this]() { emit takeOverAudioRequested(); });

    trayMenu->addSeparator();

    // Conversational Awareness Toggle
    caToggleAction = new QAction(tr("Conversation Awareness"), trayMenu);
    caToggleAction->setCheckable(true);
    trayMenu->addAction(caToggleAction);
    connect(caToggleAction, &QAction::triggered, this, [this](bool checked) {
        emit conversationalAwarenessToggled(checked);
    });

    trayMenu->addSeparator();

    // Noise Control Options
    noiseControlGroup = new QActionGroup(trayMenu);
    const QPair<QString, NoiseControlMode> noiseOptions[] = {
        {tr("Adaptive"), NoiseControlMode::Adaptive},
        {tr("Transparency"), NoiseControlMode::Transparency},
        {tr("Noise Cancellation"), NoiseControlMode::NoiseCancellation},
        {tr("Off"), NoiseControlMode::Off}};

    for (auto option : noiseOptions)
    {
        QAction *action = new QAction(option.first, trayMenu);
        action->setCheckable(true);
        action->setData(static_cast<int>(option.second));
        noiseControlGroup->addAction(action);
        trayMenu->addAction(action);
        connect(action, &QAction::triggered, this, [this, mode = option.second]() {
            emit noiseControlChanged(mode);
        });
    }

    trayMenu->addSeparator();

    // Status Bar Display Style Submenu
    QMenu *displaySubmenu = trayMenu->addMenu(tr("Status Bar Display"));
    statusModeGroup = new QActionGroup(displaySubmenu);
    const QPair<QString, int> modeOptions[] = {
        {tr("Auto (Battery + Loud dB Alert)"), AutoMode},
        {tr("Battery Percentage"), BatteryMode},
        {tr("Live Sound Level (dB)"), SoundLevelMode},
        {tr("Icon Only"), IconOnlyMode}};
    for (const auto &opt : modeOptions)
    {
        QAction *act = new QAction(opt.first, displaySubmenu);
        act->setCheckable(true);
        act->setChecked(opt.second == m_statusBarMode);
        act->setData(opt.second);
        statusModeGroup->addAction(act);
        displaySubmenu->addAction(act);
        connect(act, &QAction::triggered, this, [this, m = opt.second]() {
            setStatusBarMode(m);
        });
    }

    trayMenu->addSeparator();

    // Quit action
    QAction *quitAction = new QAction(tr("Quit"), trayMenu);
    trayMenu->addAction(quitAction);
    connect(quitAction, &QAction::triggered, qApp, &QApplication::quit);
}

QString TrayIconManager::noiseModeLabel(NoiseControlMode mode) const
{
    switch (mode)
    {
    case NoiseControlMode::Off:
        return tr("Off");
    case NoiseControlMode::NoiseCancellation:
        return tr("Noise Cancellation");
    case NoiseControlMode::Transparency:
        return tr("Transparency");
    case NoiseControlMode::Adaptive:
        return tr("Adaptive");
    default:
        return tr("Unknown");
    }
}

int TrayIconManager::parseMinBattery(const QString &status) const
{
    if (status.isEmpty())
        return -1;

    int minLevel = -1;
    const QStringList parts = status.split(", ");
    for (const QString &part : parts)
    {
        if (part.startsWith("Case:", Qt::CaseInsensitive))
            continue; // Prefer pod battery over case for primary percentage
        const QStringList kv = part.split(": ");
        if (kv.size() < 2)
            continue;
        bool ok = false;
        int val = QString(kv[1]).replace("%", "").trimmed().toInt(&ok);
        if (ok && val > 0)
            minLevel = (minLevel < 0) ? val : qMin(minLevel, val);
    }

    if (minLevel < 0)
    {
        // Fallback if only Case or 0% was reported
        const QStringList kv = parts.first().split(": ");
        if (kv.size() >= 2)
        {
            bool ok = false;
            int val = QString(kv[1]).replace("%", "").trimmed().toInt(&ok);
            if (ok) minLevel = val;
        }
    }
    return minLevel;
}

void TrayIconManager::refreshStatusBar()
{
    if (statusHeaderAction)
    {
        QString stateText = m_connected
                                ? (m_ownsAudio ? tr("Connected") : tr("Connected · Other Device"))
                                : tr("Disconnected");
        statusHeaderAction->setText(QStringLiteral("%1 — %2").arg(m_deviceName, stateText));
    }

    if (batterySummaryAction)
    {
        batterySummaryAction->setVisible(!m_batteryStatus.isEmpty());
        batterySummaryAction->setText(tr("Battery: %1").arg(m_batteryStatus));
    }

    if (soundLevelSummaryAction)
    {
        soundLevelSummaryAction->setVisible(m_connected);
        soundLevelSummaryAction->setText(
            m_currentDb > 0
                ? tr("Audio Level: %1 dB (%2) · Cap %3 dB").arg(m_currentDb).arg(m_splCategory).arg(m_capDb)
                : tr("Audio Level: Silent · Cap %1 dB").arg(m_capDb));
    }

    // Refresh hover tooltip
    updateSoundLevel(m_currentDb, m_splCategory, m_capDb);
    renderStatusIcon();
}

void TrayIconManager::renderStatusIcon()
{
    const int size = 64;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);

    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    if (!m_connected && m_minBatteryLevel < 0)
    {
        // Disconnected AirPods icon with muted status dot
        QPixmap base(":/icons/assets/airpods.png");
        p.setOpacity(0.65);
        p.drawPixmap(QRect(4, 4, size - 8, size - 8), base);
        p.setOpacity(1.0);
        p.setPen(Qt::NoPen);
        p.setBrush(QColor("#8E8E93"));
        p.drawEllipse(QRect(size - 16, size - 16, 12, 12));
        p.end();
        trayIcon->setIcon(QIcon(pixmap));
        return;
    }

    // Determine accent color for Noise Control mode bar
    QColor noiseAccent("#8E8E93");
    switch (m_noiseMode)
    {
    case NoiseControlMode::NoiseCancellation:
        noiseAccent = QColor("#0A84FF");
        break;
    case NoiseControlMode::Transparency:
        noiseAccent = QColor("#30D158");
        break;
    case NoiseControlMode::Adaptive:
        noiseAccent = QColor("#BF5AF2");
        break;
    case NoiseControlMode::Off:
    default:
        noiseAccent = QColor("#8E8E93");
        break;
    }

    // Determine sound level status color
    QColor splColor("#30D158");
    if (m_currentDb >= 90)
        splColor = QColor("#FF453A");
    else if (m_currentDb >= 80)
        splColor = QColor("#FF9F0A");
    else if (m_currentDb <= 0)
        splColor = m_connected ? QColor("#30D158") : QColor("#8E8E93");

    if (m_statusBarMode == IconOnlyMode)
    {
        QPixmap base(":/icons/assets/airpods.png");
        p.drawPixmap(QRect(4, 4, size - 8, size - 8), base);
        p.setPen(QPen(QColor("#1E1E20"), 2));
        p.setBrush(m_ownsAudio ? splColor : QColor("#8E8E93"));
        p.drawEllipse(QRect(size - 18, size - 18, 14, 14));
        p.end();
        trayIcon->setIcon(QIcon(pixmap));
        return;
    }

    const bool showSoundLevel =
        (m_statusBarMode == SoundLevelMode) ||
        (m_statusBarMode == AutoMode && m_currentDb >= 80);

    // Rounded dark translucent macOS-style status pill background
    QColor pillBg = showSoundLevel
                        ? (m_currentDb >= 90 ? QColor(140, 24, 20, 235)
                                             : (m_currentDb >= 80 ? QColor(140, 82, 10, 235) : QColor(34, 34, 38, 225)))
                        : QColor(34, 34, 38, 225);
    p.setPen(QPen(QColor(255, 255, 255, 55), 2));
    p.setBrush(pillBg);
    p.drawRoundedRect(QRectF(2, 4, size - 4, size - 8), 14, 14);

    if (showSoundLevel)
    {
        // Show live dB SPL readout (e.g. "72" + tiny "dB")
        QString dbText = (m_currentDb > 0) ? QString::number(m_currentDb) : QStringLiteral("--");
        QFont numFont("Sans Serif", 24, QFont::Bold);
        p.setFont(numFont);
        p.setPen(m_currentDb >= 80 ? QColor("#FFFFFF") : splColor);
        p.drawText(QRect(4, 6, size - 8, 34), Qt::AlignCenter, dbText);

        QFont unitFont("Sans Serif", 11, QFont::DemiBold);
        p.setFont(unitFont);
        p.setPen(QColor(235, 235, 245, 210));
        p.drawText(QRect(4, 38, size - 8, 18), Qt::AlignCenter, QStringLiteral("dB"));
    }
    else
    {
        // Show bold battery percentage + bottom Noise Control / Battery indicator bar
        QColor textColor("#FFFFFF");
        if (m_minBatteryLevel >= 0 && m_minBatteryLevel <= 20 && !m_anyPodCharging)
            textColor = QColor("#FF453A");
        else if (m_anyPodCharging)
            textColor = QColor("#30D158");

        QString pctText = (m_minBatteryLevel >= 0)
                              ? (QString::number(m_minBatteryLevel) + QStringLiteral("%"))
                              : QStringLiteral("--");
        QFont pctFont("Sans Serif", pctText.length() >= 4 ? 17 : 20, QFont::Bold);
        p.setFont(pctFont);
        p.setPen(textColor);
        p.drawText(QRect(4, 8, size - 8, 34), Qt::AlignCenter, pctText);

        // Bottom status bar strip: Noise Control mode color (or dimmed gray if not owning audio)
        p.setPen(Qt::NoPen);
        p.setBrush(m_ownsAudio ? noiseAccent : QColor("#636366"));
        p.drawRoundedRect(QRectF(12, 46, size - 24, 6), 3, 3);
    }

    p.end();
    trayIcon->setIcon(QIcon(pixmap));
}

void TrayIconManager::onTrayIconActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason == QSystemTrayIcon::Trigger)
    {
        emit trayClicked();
    }
}
