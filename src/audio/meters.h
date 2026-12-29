// Live measurements and the speaker test. Nothing here runs unless `running` is true,
// which the interface binds to being visible.
#pragma once
#include "backend.h"
#include <QVariantList>
#include <pulse/stream.h>

class PulseStream : public QObject
{
    Q_OBJECT
public:
    explicit PulseStream(QObject *parent = nullptr) : QObject(parent) {}
    ~PulseStream() override { closeStream(); }
protected:
    virtual void readable(const float *data, size_t samples) { Q_UNUSED(data) Q_UNUSED(samples) }
    virtual size_t writable(float *data, size_t samples) { Q_UNUSED(data) return samples; }
    virtual void failed() {}
    // `monitorOf`: record one playback stream instead of the whole device.
    bool record(const QByteArray &source, int channels, int rate, bool peaks, int fragmentMs, quint32 monitorOf = PA_INVALID_INDEX, const pa_channel_map *map = nullptr);
    static bool deviceMap(DeviceEntry *d, pa_channel_map *map);
    bool playback(const QByteArray &sink, const pa_channel_map &map, const char *role);
    void closeStream();
    bool open() const { return m_stream; }
private:
    pa_stream *m_stream = nullptr;
};

// Peak level of a device or a single playback stream.
class LevelMeter : public PulseStream
{
    Q_OBJECT

    Q_PROPERTY(QObject *source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(bool perChannel MEMBER m_perChannel NOTIFY sourceChanged)
    Q_PROPERTY(double level READ level NOTIFY levelChanged)
    Q_PROPERTY(double peak READ peak NOTIFY levelChanged)
    Q_PROPERTY(QVariantList levels READ levels NOTIFY levelChanged)
    Q_PROPERTY(bool clip READ clip NOTIFY clipChanged)
public:
    explicit LevelMeter(QObject *parent = nullptr);
    QObject *source() const { return m_source; }
    void setSource(QObject *s);
    bool running() const { return m_running; }
    void setRunning(bool r);
    double level() const { return m_level; }
    double peak() const { return m_peak; }
    QVariantList levels() const;
    bool clip() const { return m_clip.isActive(); }
    static double scale(double linear); // -60..0 dBFS -> 0..1
Q_SIGNALS:
    void sourceChanged();
    void runningChanged();
    void levelChanged();
    void clipChanged();
protected:
    void readable(const float *data, size_t samples) override;
private:
    void update();
    QPointer<QObject> m_source;
    bool m_running = false, m_perChannel = false;
    double m_level = 0, m_peak = 0;
    QVector<double> m_levels;
    int m_channels = 1;
    QTimer m_clip, m_restart, m_decay;
};

class SpectrumTap : public PulseStream
{
    Q_OBJECT

    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(DeviceEntry *device READ device WRITE setDevice NOTIFY runningChanged)
    Q_PROPERTY(QVariantList bins READ bins NOTIFY binsChanged) // dB, log-spaced 20 Hz .. 20 kHz
public:
    using PulseStream::PulseStream;
    bool running() const { return m_running; }
    void setRunning(bool r);
    DeviceEntry *device() const { return m_device; }
    void setDevice(DeviceEntry *d);
    QVariantList bins() const { return m_bins; }
Q_SIGNALS:
    void runningChanged();
    void binsChanged();
protected:
    void readable(const float *data, size_t samples) override;
private:
    void update();
    bool m_running = false;
    QPointer<DeviceEntry> m_device;
    QVector<float> m_ring = QVector<float>(4096, 0.f);
    int m_pos = 0, m_since = 0;
    QVariantList m_bins;
};

// Quiet band-limited noise on one speaker at a time.
class SpeakerTest : public PulseStream
{
    Q_OBJECT

    Q_PROPERTY(DeviceEntry *device READ device WRITE setDevice NOTIFY deviceChanged)
    Q_PROPERTY(QString channel READ channel NOTIFY channelChanged) // "" when silent
    Q_PROPERTY(bool sequence READ sequence NOTIFY channelChanged)
public:
    explicit SpeakerTest(QObject *parent = nullptr);
    DeviceEntry *device() const { return m_device; }
    void setDevice(DeviceEntry *d);
    QString channel() const { return m_channel; }
    bool sequence() const { return !m_queue.isEmpty(); }
    Q_INVOKABLE void play(const QString &channel);
    Q_INVOKABLE void playAll();
    Q_INVOKABLE void stop();
Q_SIGNALS:
    void deviceChanged();
    void channelChanged();
protected:
    size_t writable(float *data, size_t samples) override;
    void failed() override { stop(); }
private:
    void next();
    QPointer<DeviceEntry> m_device;
    QString m_channel;
    QStringList m_queue, m_channels;
    qint64 m_frame = 0;
    double m_lp = 0, m_lp2 = 0, m_hp = 0;
    quint32 m_seed = 22222;
    QTimer m_step;
};
