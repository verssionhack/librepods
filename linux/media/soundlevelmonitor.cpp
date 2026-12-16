#include "soundlevelmonitor.h"
#include "logger.h"

#include <QDateTime>
#include <algorithm>
#include <cmath>

SoundLevelMonitor::SoundLevelMonitor(QObject *parent)
    : QObject(parent), m_tickTimer(new QTimer(this))
{
    m_tickTimer->setInterval(120);
    connect(m_tickTimer, &QTimer::timeout, this, &SoundLevelMonitor::onSampleTick);
}

SoundLevelMonitor::~SoundLevelMonitor()
{
    stopMonitoring();
}

void SoundLevelMonitor::setCapLevelDb(int db)
{
    db = qBound(75, db, 100);
    if (m_capLevelDb == db)
        return;
    m_capLevelDb = db;
    m_capExceeded = (m_currentDb > 0 && m_currentDb >= m_capLevelDb);
    emit capLevelDbChanged(db);
    emit levelChanged();
}

void SoundLevelMonitor::setAutoLimitEnabled(bool enabled)
{
    if (m_autoLimitEnabled == enabled)
        return;
    m_autoLimitEnabled = enabled;
    emit autoLimitEnabledChanged(enabled);
}

void SoundLevelMonitor::setSinkVolumePercent(int volumePercent)
{
    if (volumePercent >= 0)
    {
        m_sinkVolumePercent = qBound(0, volumePercent, 150);
    }
}

void SoundLevelMonitor::reportHardwareSpl(double dbSpl)
{
    if (dbSpl < 20.0 || dbSpl > 130.0)
        return;

    m_lastHardwareSplDb = dbSpl;
    m_lastHardwareSplMs = QDateTime::currentMSecsSinceEpoch();
}

void SoundLevelMonitor::resetStats()
{
    m_smoothedDb = 0.0;
    m_currentDb = 0;
    m_peakDb = 0;
    m_averageDb = 0;
    m_levelCategory = QStringLiteral("Silent");
    m_capExceeded = false;
    m_recentPeakWindow.clear();
    m_recentAvgWindow.clear();
    emit levelChanged();
}

double SoundLevelMonitor::computeCalibratedSplDb(double rmsAmplitude, int sinkVolumePercent)
{
    if (rmsAmplitude <= 0.0001 || sinkVolumePercent <= 0)
        return 0.0;

    const double clampedRms = std::clamp(rmsAmplitude, 1e-5, 1.0);
    const double clampedVol = std::clamp(static_cast<double>(sinkVolumePercent), 1.0, 150.0);

    // PulseAudio/PipeWire uses a cubic volume curve: dB = 60 * log10(vol / 100)
    // Calibrated against AirPods Pro acoustic output (~108 dB SPL at 0 dBFS RMS, 100% volume)
    constexpr double kAirPodsRefSplDb = 108.0;

    const double signalDbfs = 20.0 * std::log10(clampedRms);
    const double volumeGainDb = 60.0 * std::log10(clampedVol / 100.0);
    const double spl = kAirPodsRefSplDb + signalDbfs + volumeGainDb;

    return std::clamp(spl, 25.0, 115.0);
}

QString SoundLevelMonitor::categoryForDb(int db)
{
    if (db <= 0)
        return QStringLiteral("Silent");
    if (db < 80)
        return QStringLiteral("OK");
    if (db < 90)
        return QStringLiteral("Loud");
    return QStringLiteral("High");
}

void SoundLevelMonitor::startMonitoring(const QString &sinkName)
{
    if (sinkName.isEmpty())
        return;

    if (m_active && m_currentSinkName == sinkName && m_streamReady.load())
        return;

    stopMonitoring();

    m_currentSinkName = sinkName;
    const QString monitorSource = sinkName + QStringLiteral(".monitor");

    if (!connectMonitorStream(monitorSource))
    {
        LOG_WARN("SoundLevelMonitor could not attach to monitor source: " << monitorSource);
        teardownPulse();
        return;
    }

    m_active = true;
    m_tickTimer->start();
    emit activeChanged(true);
    LOG_INFO("SoundLevelMonitor started on " << monitorSource);
}

void SoundLevelMonitor::stopMonitoring()
{
    m_tickTimer->stop();
    teardownPulse();
    m_currentSinkName.clear();
    m_latestAmplitude.store(0.0f);
    m_streamReady.store(false);
    m_lastHardwareSplMs = 0;

    const bool wasActive = m_active;
    m_active = false;
    resetStats();
    if (wasActive)
        emit activeChanged(false);
}

bool SoundLevelMonitor::connectMonitorStream(const QString &monitorSource)
{
    m_mainloop = pa_threaded_mainloop_new();
    if (!m_mainloop)
        return false;

    pa_mainloop_api *api = pa_threaded_mainloop_get_api(m_mainloop);
    m_context = pa_context_new(api, "LibrePods-SoundLevelMonitor");
    if (!m_context)
        return false;

    pa_context_set_state_callback(m_context, contextStateCallback, this);
    if (pa_threaded_mainloop_start(m_mainloop) < 0)
        return false;

    pa_threaded_mainloop_lock(m_mainloop);
    if (pa_context_connect(m_context, nullptr, PA_CONTEXT_NOFLAGS, nullptr) < 0)
    {
        pa_threaded_mainloop_unlock(m_mainloop);
        return false;
    }

    while (pa_context_get_state(m_context) != PA_CONTEXT_READY)
    {
        if (!PA_CONTEXT_IS_GOOD(pa_context_get_state(m_context)))
        {
            pa_threaded_mainloop_unlock(m_mainloop);
            return false;
        }
        pa_threaded_mainloop_wait(m_mainloop);
    }

    // Use standard 48 kHz mono float32 with 40ms fragsize (PipeWire bluez monitor nodes
    // stall on PA_STREAM_PEAK_DETECT at 25 Hz, whereas standard 48 kHz streams reliably).
    pa_sample_spec ss;
    ss.format = PA_SAMPLE_FLOAT32LE;
    ss.rate = 48000;
    ss.channels = 1;

    m_stream = pa_stream_new(m_context, "AirPods SPL Meter", &ss, nullptr);
    if (!m_stream)
    {
        pa_threaded_mainloop_unlock(m_mainloop);
        return false;
    }

    pa_stream_set_state_callback(m_stream, streamStateCallback, this);
    pa_stream_set_read_callback(m_stream, streamReadCallback, this);

    pa_buffer_attr attr;
    attr.maxlength = static_cast<uint32_t>(-1);
    attr.fragsize = static_cast<uint32_t>(pa_usec_to_bytes(40000, &ss));
    attr.tlength = static_cast<uint32_t>(-1);
    attr.prebuf = static_cast<uint32_t>(-1);
    attr.minreq = static_cast<uint32_t>(-1);

    const auto flags = static_cast<pa_stream_flags_t>(
        PA_STREAM_DONT_MOVE | PA_STREAM_ADJUST_LATENCY);

    if (pa_stream_connect_record(m_stream, monitorSource.toUtf8().constData(), &attr, flags) < 0)
    {
        pa_threaded_mainloop_unlock(m_mainloop);
        return false;
    }

    pa_threaded_mainloop_unlock(m_mainloop);
    return true;
}

void SoundLevelMonitor::teardownPulse()
{
    if (m_mainloop)
    {
        pa_threaded_mainloop_lock(m_mainloop);
        if (m_stream)
        {
            pa_stream_set_read_callback(m_stream, nullptr, nullptr);
            pa_stream_set_state_callback(m_stream, nullptr, nullptr);
            pa_stream_disconnect(m_stream);
            pa_stream_unref(m_stream);
            m_stream = nullptr;
        }
        if (m_context)
        {
            pa_context_set_state_callback(m_context, nullptr, nullptr);
            pa_context_disconnect(m_context);
            pa_context_unref(m_context);
            m_context = nullptr;
        }
        pa_threaded_mainloop_unlock(m_mainloop);

        pa_threaded_mainloop_stop(m_mainloop);
        pa_threaded_mainloop_free(m_mainloop);
        m_mainloop = nullptr;
    }
}

void SoundLevelMonitor::contextStateCallback(pa_context *c, void *userdata)
{
    Q_UNUSED(c);
    auto *self = static_cast<SoundLevelMonitor *>(userdata);
    if (self && self->m_mainloop)
        pa_threaded_mainloop_signal(self->m_mainloop, 0);
}

void SoundLevelMonitor::streamStateCallback(pa_stream *s, void *userdata)
{
    auto *self = static_cast<SoundLevelMonitor *>(userdata);
    if (!self)
        return;

    const pa_stream_state_t st = pa_stream_get_state(s);
    self->m_streamReady.store(st == PA_STREAM_READY);
}

void SoundLevelMonitor::streamReadCallback(pa_stream *s, size_t nbytes, void *userdata)
{
    Q_UNUSED(nbytes);
    auto *self = static_cast<SoundLevelMonitor *>(userdata);
    if (!self)
        return;

    const void *data = nullptr;
    size_t len = 0;
    if (pa_stream_peek(s, &data, &len) < 0)
        return;

    if (data && len >= sizeof(float))
    {
        const float *samples = static_cast<const float *>(data);
        const size_t count = len / sizeof(float);
        double sumSq = 0.0;
        size_t validCount = 0;
        for (size_t i = 0; i < count; ++i)
        {
            const float v = samples[i];
            if (std::isfinite(v))
            {
                sumSq += static_cast<double>(v) * static_cast<double>(v);
                ++validCount;
            }
        }
        if (validCount > 0)
        {
            const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(validCount)));
            const float prev = self->m_latestAmplitude.load();
            if (rms > prev)
                self->m_latestAmplitude.store(rms);
        }
    }

    if (len > 0)
        pa_stream_drop(s);
}

void SoundLevelMonitor::onSampleTick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    double rawDb = 0.0;
    QString newSourceLabel;

    if (m_lastHardwareSplMs > 0 && (now - m_lastHardwareSplMs) <= 3000)
    {
        rawDb = m_lastHardwareSplDb;
        newSourceLabel = QStringLiteral("AirPods SPL0 Sensor");
    }
    else
    {
        const float amp = m_latestAmplitude.exchange(0.0f);
        rawDb = computeCalibratedSplDb(static_cast<double>(amp), m_sinkVolumePercent);
        newSourceLabel = QStringLiteral("Headphone Output");
    }

    // Fast-attack, smooth-release exponential filter (iOS Control Center feel)
    if (rawDb <= 0.0)
    {
        m_smoothedDb *= 0.65;
        if (m_smoothedDb < 18.0)
            m_smoothedDb = 0.0;
    }
    else if (m_smoothedDb <= 0.0)
    {
        m_smoothedDb = rawDb;
    }
    else if (rawDb > m_smoothedDb)
    {
        m_smoothedDb = 0.65 * rawDb + 0.35 * m_smoothedDb;
    }
    else
    {
        m_smoothedDb = 0.25 * rawDb + 0.75 * m_smoothedDb;
    }

    const int roundedDb = (m_smoothedDb > 0.0) ? static_cast<int>(std::lround(m_smoothedDb)) : 0;

    // Update 5-second rolling peak and 60-second rolling average
    if (roundedDb > 0)
    {
        m_recentPeakWindow.append({now, roundedDb});
        m_recentAvgWindow.append({now, roundedDb});
    }

    while (!m_recentPeakWindow.isEmpty() && (now - m_recentPeakWindow.first().first) > 5000)
        m_recentPeakWindow.removeFirst();
    while (!m_recentAvgWindow.isEmpty() && (now - m_recentAvgWindow.first().first) > 60000)
        m_recentAvgWindow.removeFirst();

    int peak = 0;
    for (const auto &entry : m_recentPeakWindow)
        peak = std::max(peak, entry.second);

    int avg = 0;
    if (!m_recentAvgWindow.isEmpty())
    {
        long long sum = 0;
        for (const auto &entry : m_recentAvgWindow)
            sum += entry.second;
        avg = static_cast<int>(std::lround(static_cast<double>(sum) / m_recentAvgWindow.size()));
    }

    const QString cat = categoryForDb(roundedDb);
    const bool exceeded = (roundedDb > 0 && roundedDb >= m_capLevelDb);

    // Optional software loud-sound cap limiter: gently nudge sink volume down if exceeding cap
    if (m_autoLimitEnabled && exceeded && m_sinkVolumePercent > 10 && (now - m_lastLimitNudgeMs) >= 500)
    {
        m_lastLimitNudgeMs = now;
        const int overshoot = roundedDb - m_capLevelDb;
        const int step = std::clamp(overshoot + 2, 2, 8);
        const int targetVol = std::max(10, m_sinkVolumePercent - step);
        emit limitVolumeRequested(targetVol);
    }

    if (roundedDb != m_currentDb || peak != m_peakDb || avg != m_averageDb ||
        cat != m_levelCategory || newSourceLabel != m_sourceLabel || exceeded != m_capExceeded)
    {
        m_currentDb = roundedDb;
        m_peakDb = peak;
        m_averageDb = avg;
        m_levelCategory = cat;
        m_sourceLabel = newSourceLabel;
        m_capExceeded = exceeded;
        emit levelChanged();
    }
}
