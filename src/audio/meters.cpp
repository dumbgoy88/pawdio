#include "meters.h"
#include <cmath>
#include <complex>
#include <pulse/pulseaudio.h>

static pa_context *readyContext()
{
    pa_context *c = PulseAudioQt::Context::instance()->context();
    return c && pa_context_get_state(c) == PA_CONTEXT_READY ? c : nullptr;
}
static pa_proplist *props(const char *name, const char *role)
{
    pa_proplist *p = pa_proplist_new();
    pa_proplist_sets(p, PA_PROP_APPLICATION_ID, "org.pawdio.Pawdio");
    pa_proplist_sets(p, PA_PROP_APPLICATION_NAME, name);
    pa_proplist_sets(p, "state.restore-props", "false");
    pa_proplist_sets(p, "state.restore-target", "false");
    if (role)
        pa_proplist_sets(p, PA_PROP_MEDIA_ROLE, role);
    return p;
}

bool PulseStream::deviceMap(DeviceEntry *d, pa_channel_map *map)
{
    pa_channel_map_init(map);
    if (!d || !d->device())
        return false;
    const QStringList names = d->device()->rawChannels();
    map->channels = quint8(std::min<int>(names.size(), PA_CHANNELS_MAX));
    for (int i = 0; i < map->channels; ++i)
        map->map[i] = pa_channel_position_from_string(names[i].toLatin1().constData());
    return pa_channel_map_valid(map);
}

bool PulseStream::record(const QByteArray &source, int channels, int rate, bool peaks, int fragmentMs, quint32 monitorOf, const pa_channel_map *map)
{
    closeStream();
    pa_context *c = readyContext();
    if (!c)
        return false;
    const pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, quint32(rate), quint8(channels)};
    pa_proplist *p = props("Pawdio meter", nullptr);
    m_stream = pa_stream_new_with_proplist(c, "Level meter", &spec, map, p);
    pa_proplist_free(p);
    if (!m_stream)
        return false;
    if (monitorOf != PA_INVALID_INDEX)
        pa_stream_set_monitor_stream(m_stream, monitorOf);
    pa_stream_set_read_callback(m_stream, [](pa_stream *s, size_t, void *d) {
        const void *data = nullptr;
        size_t n = 0;
        while (pa_stream_readable_size(s) > 0 && pa_stream_peek(s, &data, &n) == 0 && n > 0) {
            if (data)
                static_cast<PulseStream *>(d)->readable(static_cast<const float *>(data), n / sizeof(float));
            pa_stream_drop(s);
        }
    }, this);
    pa_buffer_attr attr;
    memset(&attr, 0xff, sizeof attr);
    attr.fragsize = std::max<quint32>(sizeof(float) * channels, sizeof(float) * channels * rate * fragmentMs / 1000);
    // Not PA_STREAM_DONT_INHIBIT_AUTO_SUSPEND: on PipeWire such a stream is never completed while
    // the device sleeps, and does not reliably wake up with it.
    int flags = PA_STREAM_DONT_MOVE | PA_STREAM_ADJUST_LATENCY;
    if (peaks)
        flags |= PA_STREAM_PEAK_DETECT;
    if (pa_stream_connect_record(m_stream, source.isEmpty() ? nullptr : source.constData(), &attr, pa_stream_flags_t(flags)) < 0) {
        closeStream();
        return false;
    }
    return true;
}

bool PulseStream::playback(const QByteArray &sink, const pa_channel_map &map, const char *role)
{
    closeStream();
    pa_context *c = readyContext();
    if (!c)
        return false;
    const pa_sample_spec spec{PA_SAMPLE_FLOAT32NE, 48000, map.channels};
    pa_proplist *p = props("Pawdio speaker test", role);
    m_stream = pa_stream_new_with_proplist(c, "Speaker test", &spec, &map, p);
    pa_proplist_free(p);
    if (!m_stream)
        return false;
    pa_stream_set_write_callback(m_stream, [](pa_stream *s, size_t want, void *d) {
        void *data = nullptr;
        size_t n = want;
        if (pa_stream_begin_write(s, &data, &n) < 0 || !data)
            return;
        auto *self = static_cast<PulseStream *>(d);
        n = self->writable(static_cast<float *>(data), n / sizeof(float)) * sizeof(float);
        pa_stream_write(s, data, n, nullptr, 0, PA_SEEK_RELATIVE);
    }, this);
    pa_stream_set_state_callback(m_stream, [](pa_stream *s, void *d) {
        if (pa_stream_get_state(s) == PA_STREAM_FAILED)
            QMetaObject::invokeMethod(static_cast<PulseStream *>(d), [d] { static_cast<PulseStream *>(d)->failed(); }, Qt::QueuedConnection);
    }, this);
    pa_buffer_attr attr;
    memset(&attr, 0xff, sizeof attr);
    attr.tlength = pa_usec_to_bytes(60 * PA_USEC_PER_MSEC, &spec);
    if (pa_stream_connect_playback(m_stream, sink.constData(), &attr, pa_stream_flags_t(PA_STREAM_ADJUST_LATENCY), nullptr, nullptr) < 0) {
        closeStream();
        return false;
    }
    return true;
}

void PulseStream::closeStream()
{
    if (!m_stream)
        return;
    pa_stream_set_read_callback(m_stream, nullptr, nullptr);
    pa_stream_set_write_callback(m_stream, nullptr, nullptr);
    pa_stream_set_state_callback(m_stream, nullptr, nullptr);
    pa_stream *s = std::exchange(m_stream, nullptr);
    switch (pa_stream_get_state(s)) {
    case PA_STREAM_CREATING:
        // libpulse cannot cancel a stream the server is still setting up; dropping it now would
        // leave it running there for good. Let it finish, then take it down.
        pa_stream_set_state_callback(s, [](pa_stream *s, void *) {
            const pa_stream_state_t st = pa_stream_get_state(s);
            if (st == PA_STREAM_READY)
                pa_stream_disconnect(s);
            else if (st == PA_STREAM_FAILED || st == PA_STREAM_TERMINATED) {
                pa_stream_set_state_callback(s, nullptr, nullptr);
                pa_stream_unref(s);
            }
        }, nullptr);
        return;
    case PA_STREAM_READY:
        pa_stream_disconnect(s);
        break;
    default:
        break;
    }
    pa_stream_unref(s);
}

// ---------------------------------------------------------------- level meter

LevelMeter::LevelMeter(QObject *parent) : PulseStream(parent)
{
    m_clip.setSingleShot(true);
    m_clip.setInterval(1200);
    connect(&m_clip, &QTimer::timeout, this, &LevelMeter::clipChanged);
    m_restart.setSingleShot(true);
    m_restart.setInterval(50);
    connect(&m_restart, &QTimer::timeout, this, &LevelMeter::update);
    // Lets the bar fall back to zero when a stream stops sending.
    m_decay.setInterval(120);
    connect(&m_decay, &QTimer::timeout, this, [this] {
        for (double &l : m_levels) l *= 0.6;
        m_level *= 0.6;
        m_peak *= 0.8;
        if (m_level < 0.01) { m_level = m_peak = 0; m_decay.stop(); }
        Q_EMIT levelChanged();
    });
    connect(this, &LevelMeter::sourceChanged, &m_restart, qOverload<>(&QTimer::start));
    connect(this, &LevelMeter::runningChanged, &m_restart, qOverload<>(&QTimer::start));
    connect(PulseAudioQt::Context::instance(), &PulseAudioQt::Context::stateChanged, &m_restart, qOverload<>(&QTimer::start));
}
double LevelMeter::scale(double v) { return v <= 0.001 ? 0 : std::clamp(1 + std::log10(v) / 3, 0.0, 1.0); }
void LevelMeter::setSource(QObject *s)
{
    if (s == m_source)
        return;
    if (m_source)
        m_source->disconnect(this);
    m_source = s;
    if (auto *e = qobject_cast<StreamEntry *>(s))
        connect(e, &StreamEntry::deviceChanged, &m_restart, qOverload<>(&QTimer::start));
    if (auto *a = qobject_cast<AppEntry *>(s)) {
        connect(a, &AppEntry::streamsChanged, &m_restart, qOverload<>(&QTimer::start));
        connect(a, &AppEntry::activeChanged, &m_restart, qOverload<>(&QTimer::start));
    }
    if (auto *d = qobject_cast<DeviceEntry *>(s))
        connect(d, &DeviceEntry::channelsChanged, &m_restart, qOverload<>(&QTimer::start));
    Q_EMIT sourceChanged();
}
void LevelMeter::setRunning(bool r)
{
    if (r != m_running) {
        m_running = r;
        Q_EMIT runningChanged();
    }
}
QVariantList LevelMeter::levels() const { return QVariantList(m_levels.begin(), m_levels.end()); }
void LevelMeter::update()
{
    closeStream();
    if (!m_running || !m_source) {
        if (m_level > 0)
            m_decay.start();
        return;
    }
    QObject *s = m_source;
    if (auto *a = qobject_cast<AppEntry *>(s)) { // the first stream that is playing speaks for the group
        s = nullptr;
        for (StreamEntry *e : a->streams())
            if (e->active() && !s)
                s = e;
    }
    m_channels = 1;
    if (auto *d = qobject_cast<DeviceEntry *>(s)) {
        if (m_perChannel)
            m_channels = std::max<int>(1, d->channels().size());
        // Without the device's own map the server assumes another channel order.
        pa_channel_map map;
        const bool mapped = m_perChannel && deviceMap(d, &map) && map.channels == m_channels;
        record((d->isInput() ? d->name() : d->name() + ".monitor").toUtf8(), m_channels, 25, true, 40, PA_INVALID_INDEX, mapped ? &map : nullptr);
    } else if (auto *e = qobject_cast<StreamEntry *>(s); e && e->stream()) {
        if (e->isInput())
            return;
        // The stream may be playing into one of the engine's sinks, so ask for that monitor.
        for (auto *sink : PulseAudioQt::Context::instance()->sinks())
            if (sink->index() == e->stream()->deviceIndex())
                record(sink->name().toUtf8() + ".monitor", 1, 25, true, 40, e->index());
    }
    m_levels.fill(0, m_channels);
}
void LevelMeter::readable(const float *data, size_t n)
{
    QVector<double> now(m_channels, 0.0);
    for (size_t i = 0; i < n; ++i)
        now[i % m_channels] = std::max(now[i % m_channels], double(std::abs(data[i])));
    double top = 0;
    m_levels.resize(m_channels);
    for (int c = 0; c < m_channels; ++c) {
        if (now[c] >= 0.999) {
            const bool was = clip();
            m_clip.start();
            if (!was) Q_EMIT clipChanged();
        }
        const double v = scale(now[c]);
        m_levels[c] = std::max(v, m_levels[c] - 0.08); // fast attack, slow release
        top = std::max(top, m_levels[c]);
    }
    if (top == 0 && m_level == 0)
        return;
    m_level = top;
    m_peak = std::max(top, m_peak - 0.015);
    m_decay.start();
    Q_EMIT levelChanged();
}

// ---------------------------------------------------------------- spectrum

void SpectrumTap::setRunning(bool r) { if (r != m_running) { m_running = r; update(); Q_EMIT runningChanged(); } }
void SpectrumTap::setDevice(DeviceEntry *d) { if (d != m_device) { m_device = d; update(); Q_EMIT runningChanged(); } }
void SpectrumTap::update()
{
    closeStream();
    if (m_running && m_device)
        record((m_device->isInput() ? m_device->name() : m_device->name() + ".monitor").toUtf8(), 1, 48000, false, 30);
    else if (!m_bins.isEmpty()) {
        m_bins.clear();
        Q_EMIT binsChanged();
    }
}
static void fft(std::vector<std::complex<float>> &a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const std::complex<float> w = std::polar(1.f, float(-2 * M_PI / len));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> t(1);
            for (size_t k = 0; k < len / 2; ++k, t *= w) {
                const auto u = a[i + k], v = a[i + k + len / 2] * t;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
            }
        }
    }
}
void SpectrumTap::readable(const float *d, size_t n)
{
    const int size = m_ring.size();
    for (size_t i = 0; i < n; ++i, m_pos = (m_pos + 1) % size)
        m_ring[m_pos] = d[i];
    if ((m_since += int(n)) < 1900) // about 25 frames a second
        return;
    m_since = 0;
    std::vector<std::complex<float>> a(size);
    for (int i = 0; i < size; ++i)
        a[i] = m_ring[(m_pos + i) % size] * (0.5f - 0.5f * std::cos(float(2 * M_PI * i / size)));
    fft(a);
    constexpr int bins = 80;
    QVariantList out;
    for (int b = 0; b < bins; ++b) {
        const double f0 = 20 * std::pow(1000, double(b) / bins), f1 = 20 * std::pow(1000, double(b + 1) / bins);
        const int k0 = std::max(1, int(f0 * size / 48000)), k1 = std::max(k0, int(f1 * size / 48000));
        float m = 0;
        for (int k = k0; k <= k1 && k < size / 2; ++k)
            m = std::max(m, std::abs(a[k]));
        const double db = 20 * std::log10(m * 4 / size + 1e-6), prev = b < m_bins.size() ? m_bins[b].toDouble() : -120;
        out << std::max(db, prev - 3);
    }
    m_bins = out;
    Q_EMIT binsChanged();
}

// ---------------------------------------------------------------- speaker test

SpeakerTest::SpeakerTest(QObject *parent) : PulseStream(parent)
{
    m_step.setSingleShot(true);
    connect(&m_step, &QTimer::timeout, this, &SpeakerTest::next);
}
void SpeakerTest::setDevice(DeviceEntry *d)
{
    if (d == m_device)
        return;
    stop();
    m_device = d;
    Q_EMIT deviceChanged();
}
void SpeakerTest::play(const QString &c)
{
    m_queue.clear();
    m_queue << c;
    next();
}
void SpeakerTest::playAll()
{
    if (!m_device)
        return;
    // Around the listener, the way one would point at the speakers.
    m_queue.clear();
    for (const char *c : {"FL", "FC", "FR", "SR", "RR", "RL", "SL", "LFE", "MONO"})
        if (m_device->channels().contains(QLatin1String(c)))
            m_queue << c;
    next();
}
void SpeakerTest::next()
{
    if (m_queue.isEmpty() || !m_device) {
        stop();
        return;
    }
    m_channel = m_queue.takeFirst();
    m_frame = 0;
    if (!open()) {
        m_channels = m_device->channels();
        pa_channel_map map;
        if (!deviceMap(m_device, &map) || !playback(m_device->name().toUtf8(), map, "test")) {
            stop();
            return;
        }
    }
    m_step.start(1700);
    Q_EMIT channelChanged();
}
void SpeakerTest::stop()
{
    m_step.stop();
    m_queue.clear();
    closeStream();
    if (!m_channel.isEmpty()) {
        m_channel.clear();
        Q_EMIT channelChanged();
    }
}
size_t SpeakerTest::writable(float *out, size_t samples)
{
    const int n = std::max<int>(1, m_channels.size()), c = m_channels.indexOf(m_channel);
    const bool lfe = m_channel == u"LFE";
    // 500 Hz .. 2 kHz noise for speakers, 45 Hz for the subwoofer; both about -28 dBFS RMS.
    const double lp = lfe ? 0 : 0.23, hp = 0.063;
    const size_t frames = samples / n;
    for (size_t i = 0; i < frames; ++i, ++m_frame) {
        const double t = m_frame / 48000.0, env = std::clamp(std::min(t, 1.5 - t) / 0.03, 0.0, 1.0);
        double x;
        if (lfe) {
            x = 0.09 * std::sin(2 * M_PI * 45 * t);
        } else {
            m_seed = m_seed * 196314165 + 907633515;
            const double w = qint32(m_seed) / 2147483648.0;
            m_lp += lp * (w - m_lp);
            m_lp2 += lp * (m_lp - m_lp2);
            m_hp += hp * (m_lp2 - m_hp);
            x = 0.22 * (m_lp2 - m_hp);
        }
        for (int k = 0; k < n; ++k)
            out[i * n + k] = k == c ? float(std::clamp(x * env, -0.12, 0.12)) : 0.f;
    }
    return frames * n;
}
