#pragma once

#include <QObject>
#include <QString>
#include <QTimer>
#include <QVector>
#include <QPair>
#include <atomic>
#include <pulse/pulseaudio.h>

class SoundLevelMonitor : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ isActive NOTIFY activeChanged)
    Q_PROPERTY(int currentDb READ currentDb NOTIFY levelChanged)
    Q_PROPERTY(int peakDb READ peakDb NOTIFY levelChanged)
    Q_PROPERTY(int averageDb READ averageDb NOTIFY levelChanged)
    Q_PROPERTY(QString levelCategory READ levelCategory NOTIFY levelChanged)
    Q_PROPERTY(QString sourceLabel READ sourceLabel NOTIFY levelChanged)
    Q_PROPERTY(bool capExceeded READ capExceeded NOTIFY levelChanged)
    Q_PROPERTY(int capLevelDb READ capLevelDb WRITE setCapLevelDb NOTIFY capLevelDbChanged)
    Q_PROPERTY(bool autoLimitEnabled READ autoLimitEnabled WRITE setAutoLimitEnabled NOTIFY autoLimitEnabledChanged)

public:
    explicit SoundLevelMonitor(QObject *parent = nullptr);
    ~SoundLevelMonitor() override;

    bool isActive() const { return m_active; }
    int currentDb() const { return m_currentDb; }
    int peakDb() const { return m_peakDb; }
    int averageDb() const { return m_averageDb; }
    QString levelCategory() const { return m_levelCategory; }
    QString sourceLabel() const { return m_sourceLabel; }
    bool capExceeded() const { return m_capExceeded; }

    int capLevelDb() const { return m_capLevelDb; }
    void setCapLevelDb(int db);

    bool autoLimitEnabled() const { return m_autoLimitEnabled; }
    void setAutoLimitEnabled(bool enabled);

    void startMonitoring(const QString &sinkName);
    void stopMonitoring();
    void setSinkVolumePercent(int volumePercent);
    void reportHardwareSpl(double dbSpl);
    void resetStats();

    static double computeCalibratedSplDb(double peakAmplitude, int sinkVolumePercent);
    static QString categoryForDb(int db);

signals:
    void activeChanged(bool active);
    void levelChanged();
    void capLevelDbChanged(int db);
    void autoLimitEnabledChanged(bool enabled);
    void limitVolumeRequested(int targetVolumePercent);

private slots:
    void onSampleTick();

private:
    void teardownPulse();
    bool connectMonitorStream(const QString &monitorSource);

    static void contextStateCallback(pa_context *c, void *userdata);
    static void streamStateCallback(pa_stream *s, void *userdata);
    static void streamReadCallback(pa_stream *s, size_t nbytes, void *userdata);

    pa_threaded_mainloop *m_mainloop = nullptr;
    pa_context *m_context = nullptr;
    pa_stream *m_stream = nullptr;
    QString m_currentSinkName;

    std::atomic<float> m_latestAmplitude{0.0f};
    std::atomic<bool> m_streamReady{false};

    QTimer *m_tickTimer = nullptr;
    bool m_active = false;
    int m_sinkVolumePercent = 50;
    int m_capLevelDb = 82;
    bool m_autoLimitEnabled = false;

    double m_smoothedDb = 0.0;
    int m_currentDb = 0;
    int m_peakDb = 0;
    int m_averageDb = 0;
    QString m_levelCategory = QStringLiteral("Silent");
    QString m_sourceLabel = QStringLiteral("Headphone Output");
    bool m_capExceeded = false;

    double m_lastHardwareSplDb = 0.0;
    qint64 m_lastHardwareSplMs = 0;
    qint64 m_lastLimitNudgeMs = 0;

    // Rolling windows: (timestampMs, db)
    QVector<QPair<qint64, int>> m_recentPeakWindow;
    QVector<QPair<qint64, int>> m_recentAvgWindow;
};
