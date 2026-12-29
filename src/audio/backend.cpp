#include "backend.h"
#include "app/store.h"
#include <PulseAudioQt/Card>
#include <PulseAudioQt/CardPort>
#include <PulseAudioQt/Client>
#include <PulseAudioQt/Port>
#include <PulseAudioQt/Profile>
#include <PulseAudioQt/Server>
#include <PulseAudioQt/StreamRestore>
#include <QSet>
#include <pulse/pulseaudio.h>

using namespace PulseAudioQt;

static const QVector<std::array<const char *, 3>> channelTable = {
    {"front-left", "FL", "Front left"}, {"front-right", "FR", "Front right"}, {"front-center", "FC", "Center"}, {"lfe", "LFE", "Subwoofer"},
    {"rear-left", "RL", "Rear left"}, {"rear-right", "RR", "Rear right"}, {"side-left", "SL", "Side left"}, {"side-right", "SR", "Side right"},
    {"rear-center", "RC", "Rear center"}, {"mono", "MONO", "Mono"}};
QString shortChannel(const QString &n)
{
    for (const auto &c : channelTable)
        if (n == QLatin1String(c[0]))
            return QLatin1String(c[1]);
    return n;
}
QString channelLabel(const QString &p)
{
    for (const auto &c : channelTable)
        if (p == QLatin1String(c[1]))
            return QLatin1String(c[2]);
    return p;
}

// ---------------------------------------------------------------- devices

DeviceEntry::DeviceEntry(AudioBackend *b, Device *d, bool input) : VolumeEntry(b), m_backend(b), m_dev(d), m_name(d->name()), m_input(input)
{
    m_virtual = d->isVirtualDevice() || d->pulseProperties().value("node.virtual").toString() == u"true" || d->cardIndex() == PA_INVALID_INDEX;
    connect(d, &VolumeObject::volumeChanged, this, [this] {
        if (volume() > limit() + 0.005 && !m_input)
            m_dev->setVolume(AudioBackend::toPulse(limit()));
        Q_EMIT volumeChanged();
    });
    connect(d, &VolumeObject::channelVolumesChanged, this, &DeviceEntry::volumeChanged);
    connect(d, &VolumeObject::mutedChanged, this, &DeviceEntry::mutedChanged);
    connect(d, &VolumeObject::channelsChanged, this, [this] { Q_EMIT channelsChanged(); refreshFormat(); });
    connect(d, &Device::descriptionChanged, this, &DeviceEntry::labelChanged);
    connect(d, &Device::defaultChanged, this, &DeviceEntry::defaultChanged);
    connect(d, &Device::portsChanged, this, &DeviceEntry::portsChanged);
    connect(d, &Device::activePortIndexChanged, this, &DeviceEntry::portsChanged);
    connect(d, &Device::cardIndexChanged, this, &DeviceEntry::profilesChanged);
    connect(b, &AudioBackend::cardsChanged, this, &DeviceEntry::profilesChanged);
}

QString DeviceEntry::description() const
{
    if (!m_dev)
        return m_name;
    // "Navi 48 HDMI/DP Audio Controller Digital Surround 5.1 (HDMI 2)": the connected
    // display or receiver says far more than the controller does.
    const QString nick = m_dev->pulseProperties().value("node.nick").toString();
    QString port;
    const auto ps = m_dev->ports();
    if (int(m_dev->activePortIndex()) < ps.size() && m_dev->activePortIndex() < quint32(ps.size()))
        port = ps[m_dev->activePortIndex()]->description();
    if (kind() == u"hdmi" && !nick.isEmpty())
        return nick;
    return m_dev->description();
}
QString DeviceEntry::label() const
{
    const QString own = m_backend->store()->section("devices")[m_name].toObject()["label"].toString();
    return own.isEmpty() ? description() : own;
}
void DeviceEntry::rename(const QString &label)
{
    QJsonObject all = m_backend->store()->section("devices"), d = all[m_name].toObject();
    label.trimmed().isEmpty() ? d.remove("label") : (void)(d["label"] = label.trimmed());
    all[m_name] = d;
    m_backend->store()->write("devices", all);
    Q_EMIT labelChanged();
}
bool DeviceEntry::favorite() const { return m_backend->store()->section("devices")[m_name].toObject()["favorite"].toBool(); }
void DeviceEntry::setFavorite(bool f)
{
    QJsonObject all = m_backend->store()->section("devices"), d = all[m_name].toObject();
    d["favorite"] = f;
    all[m_name] = d;
    m_backend->store()->write("devices", all);
    Q_EMIT labelChanged();
}
QString DeviceEntry::kind() const
{
    if (m_input)
        return "mic";
    if (m_virtual)
        return "route";
    const QString n = m_name;
    if (n.startsWith(u"bluez")) return "bluetooth";
    if (n.contains(u"hdmi")) return "hdmi";
    if (headphones()) return "headphones";
    if (n.contains(u"usb")) return "usb";
    return "speaker";
}
bool DeviceEntry::isDefault() const { return m_dev && m_dev->isDefault(); }
double DeviceEntry::volume() const { return m_dev ? AudioBackend::fromPulse(m_dev->volume()) : 0; }
void DeviceEntry::setVolume(double v)
{
    if (!m_dev)
        return;
    // Volumes above 100% stay reachable for a device that is already there.
    const double top = std::min(limit(), std::max(m_backend->maxVolume(), std::min(volume(), 1.5)));
    v = std::clamp(v, 0.0, top);
    const qint64 now = m_dev->volume(), want = AudioBackend::toPulse(v);
    const auto each = m_dev->channelVolumes();
    // PipeWire reports 0 for the third and later channels of a virtual device whose volume was
    // never set, although it plays them. Scaling would turn those zeros into real silence.
    const bool unset = m_virtual && each.size() > 2 && std::count(each.begin() + 2, each.end(), 0) == each.size() - 2;
    if (now > 0 && !unset) {
        m_dev->setVolume(want);
    } else {
        // Scaling zero loses the balance, so raise every channel together.
        m_dev->setChannelVolumes(QList<qint64>(m_dev->channels().size(), want));
    }
}
bool DeviceEntry::muted() const { return m_dev && m_dev->isMuted(); }
void DeviceEntry::setMuted(bool m) { if (m_dev) m_dev->setMuted(m); }
QStringList DeviceEntry::channels() const
{
    QStringList out;
    if (m_dev)
        for (const QString &c : m_dev->rawChannels())
            out << shortChannel(c);
    return out;
}
QString DeviceEntry::layout() const
{
    const QStringList c = channels();
    const int n = c.size();
    const bool lfe = c.contains("LFE");
    return n == 1 ? "Mono" : n == 2 ? "Stereo" : lfe ? QStringLiteral("%1.1").arg(n - 1) : n == 4 ? "Quad" : QStringLiteral("%1 channels").arg(n);
}
QVariantList DeviceEntry::channelVolumes() const
{
    QVariantList l;
    if (m_dev)
        for (qint64 v : m_dev->channelVolumes())
            l << AudioBackend::fromPulse(v);
    return l;
}
void DeviceEntry::setChannelVolume(int c, double v)
{
    if (m_dev && c >= 0 && c < m_dev->channels().size())
        m_dev->setChannelVolume(c, AudioBackend::toPulse(std::clamp(v, 0.0, std::min(limit(), m_backend->maxVolume()))));
}
static int side(const QString &c) { return c == u"FL" || c == u"RL" || c == u"SL" ? -1 : c == u"FR" || c == u"RR" || c == u"SR" ? 1 : 0; }
double DeviceEntry::balance() const
{
    if (!m_dev)
        return 0;
    qint64 l = 0, r = 0;
    const auto v = m_dev->channelVolumes();
    const auto c = channels();
    for (int i = 0; i < std::min(v.size(), c.size()); ++i) {
        if (side(c[i]) < 0) l = std::max(l, v[i]);
        if (side(c[i]) > 0) r = std::max(r, v[i]);
    }
    return l == r || std::max(l, r) == 0 ? 0 : l > r ? double(r) / l - 1 : 1 - double(l) / r;
}
void DeviceEntry::setBalance(double b)
{
    if (!m_dev)
        return;
    b = std::clamp(b, -1.0, 1.0);
    auto v = m_dev->channelVolumes();
    const auto c = channels();
    qint64 l = 0, r = 0;
    for (int i = 0; i < std::min(v.size(), c.size()); ++i)
        (side(c[i]) < 0 ? l : r) = std::max(side(c[i]) < 0 ? l : r, side(c[i]) ? v[i] : 0);
    const qint64 top = std::max(l, r);
    for (int i = 0; i < std::min(v.size(), c.size()); ++i) {
        const int s = side(c[i]);
        const qint64 own = s < 0 ? l : r;
        const double target = s < 0 ? std::min(1.0, 1 - b) : std::min(1.0, 1 + b);
        if (s)
            v[i] = own > 0 ? qRound64(double(v[i]) / own * top * target) : qRound64(top * target);
    }
    m_dev->setChannelVolumes(v);
}
double DeviceEntry::limit() const { return m_backend->store()->section("devices")[m_name].toObject()["limit"].toDouble(1.5); }
void DeviceEntry::setLimit(double l)
{
    QJsonObject all = m_backend->store()->section("devices"), d = all[m_name].toObject();
    d["limit"] = std::clamp(l, 0.05, 1.5);
    all[m_name] = d;
    m_backend->store()->write("devices", all);
    if (volume() > l)
        setVolume(l);
    Q_EMIT limitChanged();
}
QVariantList DeviceEntry::ports() const
{
    QVariantList l;
    if (m_dev) {
        int i = 0;
        for (Port *p : m_dev->ports())
            l << QVariantMap{{"text", p->description() + (p->availability() == Profile::Unavailable ? " (unplugged)" : "")}, {"value", i++}, {"enabled", p->availability() != Profile::Unavailable}};
    }
    return l;
}
int DeviceEntry::port() const { return m_dev && m_dev->activePortIndex() < quint32(m_dev->ports().size()) ? int(m_dev->activePortIndex()) : -1; }
void DeviceEntry::setPort(int p) { if (m_dev && p >= 0 && p < m_dev->ports().size()) m_dev->setActivePortIndex(p); }
bool DeviceEntry::headphones() const
{
    if (!m_dev || m_input)
        return false;
    const QString f = m_dev->formFactor();
    if (f == u"headphone" || f == u"headset")
        return true;
    const auto t = port() >= 0 ? m_dev->ports()[port()]->type() : Port::Unknown;
    return t == Port::Headphones || t == Port::Headset;
}
static Card *cardOf(Device *d)
{
    if (d)
        for (Card *c : Context::instance()->cards())
            if (c->index() == d->cardIndex())
                return c;
    return nullptr;
}
static QVariantList profileList(Card *c)
{
    QVariantList l;
    int i = 0;
    for (Profile *p : c->profiles())
        l << QVariantMap{{"text", p->description()}, {"value", i++}, {"enabled", p->availability() != Profile::Unavailable}};
    return l;
}
QVariantList DeviceEntry::profiles() const { Card *c = cardOf(m_dev); return c ? profileList(c) : QVariantList(); }
int DeviceEntry::profile() const { Card *c = cardOf(m_dev); return c ? int(c->activeProfileIndex()) : -1; }
void DeviceEntry::setProfile(int p)
{
    Card *c = cardOf(m_dev);
    if (c && p >= 0 && p < c->profiles().size())
        c->setActiveProfileIndex(p);
}
void DeviceEntry::makeDefault() { if (m_dev) m_dev->setDefault(true); }

// pulseaudio-qt does not expose the sample format, so ask the server directly.
struct FormatRequest { QPointer<DeviceEntry> entry; };
template<typename Info> static void gotFormat(pa_context *, const Info *i, int eol, void *data)
{
    auto *r = static_cast<FormatRequest *>(data);
    if (eol) {
        delete r;
        return;
    }
    if (r->entry && i)
        r->entry->setFormat(QStringLiteral("%1 kHz · %2").arg(i->sample_spec.rate / 1000.0).arg(QString::fromLatin1(pa_sample_format_to_string(i->sample_spec.format))));
}
void DeviceEntry::refreshFormat()
{
    pa_context *c = Context::instance()->context();
    if (!c || pa_context_get_state(c) != PA_CONTEXT_READY)
        return;
    auto *r = new FormatRequest{this};
    const QByteArray n = m_name.toUtf8();
    pa_operation *op = m_input ? pa_context_get_source_info_by_name(c, n.constData(), gotFormat<pa_source_info>, r) : pa_context_get_sink_info_by_name(c, n.constData(), gotFormat<pa_sink_info>, r);
    if (op) pa_operation_unref(op); else delete r;
}

// ---------------------------------------------------------------- streams

StreamEntry::StreamEntry(AudioBackend *b, Stream *s, bool input) : VolumeEntry(b), m_backend(b), m_stream(s), m_index(s->index()), m_input(input)
{
    age.start();
    QVariantMap p = s->client() ? s->client()->properties() : QVariantMap();
    const auto own = s->properties();
    for (auto it = own.begin(); it != own.end(); ++it)
        p[it.key()] = it.value();
    m_id = identifyApp(p);
    connect(s, &VolumeObject::volumeChanged, this, &StreamEntry::volumeChanged);
    connect(s, &VolumeObject::mutedChanged, this, &StreamEntry::mutedChanged);
    connect(s, &Stream::corkedChanged, this, &StreamEntry::activeChanged);
    connect(s, &Stream::deviceIndexChanged, this, &StreamEntry::deviceChanged);
    connect(s, &PulseObject::nameChanged, this, &StreamEntry::labelChanged);
    connect(s, &PulseObject::propertiesChanged, this, &StreamEntry::labelChanged);
}
QString StreamEntry::title() const
{
    if (!m_stream)
        return {};
    const QString t = m_stream->properties().value("media.name").toString();
    return t.isEmpty() ? m_stream->name() : t;
}
bool StreamEntry::active() const { return m_stream && !m_stream->isCorked(); }
QString StreamEntry::device() const
{
    DeviceEntry *d = m_stream ? m_backend->deviceByIndex(m_stream->deviceIndex(), m_input) : nullptr;
    return d ? d->name() : QString(); // empty while it plays through Pawdio's own sinks
}
double StreamEntry::volume() const { return m_stream ? AudioBackend::fromPulse(m_stream->volume()) : 0; }
void StreamEntry::setVolume(double v)
{
    if (!m_stream || !m_stream->hasVolume())
        return;
    const qint64 want = AudioBackend::toPulse(std::clamp(v, 0.0, std::max(m_backend->maxVolume(), 1.0)));
    if (m_stream->volume() > 0)
        m_stream->setVolume(want);
    else
        m_stream->setChannelVolumes(QList<qint64>(m_stream->channels().size(), want));
}
bool StreamEntry::muted() const { return m_stream && m_stream->isMuted(); }
void StreamEntry::setMuted(bool m) { if (m_stream) m_stream->setMuted(m); }
void StreamEntry::moveTo(const QString &name)
{
    DeviceEntry *d = name.isEmpty() ? (m_input ? m_backend->input() : m_backend->output()) : m_backend->device(name);
    if (m_stream && d && d->device())
        m_stream->setDeviceIndex(d->device()->index());
}

// ---------------------------------------------------------------- applications

static StreamRestore *eventVolume()
{
    for (StreamRestore *r : Context::instance()->streamRestores())
        if (r->name() == u"sink-input-by-media-role:event")
            return r;
    return nullptr;
}

AppEntry::AppEntry(AudioBackend *b, const AppIdentity &id, bool input) : VolumeEntry(b), m_backend(b), m_id(id), m_input(input)
{
    lastSeen.start();
    const QJsonObject r = b->store()->app(id.key);
    m_lastVolume = r["volume"].toDouble(1);
    m_lastMuted = r["muted"].toBool();
    if (m_id.event && eventVolume()) {
        connect(eventVolume(), &StreamRestore::volumeChanged, this, &AppEntry::volumeChanged);
        connect(eventVolume(), &StreamRestore::mutedChanged, this, &AppEntry::mutedChanged);
    }
}
QString AppEntry::label() const
{
    const QString own = m_backend->store()->app(key())["name"].toString();
    return own.isEmpty() ? m_id.name : own;
}
void AppEntry::saveRule(const QString &field, const QJsonValue &v)
{
    m_backend->store()->setApp(key(), field, v);
    // Enough to show a pinned application before it has ever played this session.
    if (!v.isNull() && !m_backend->store()->app(key()).contains("seenAs")) {
        m_backend->store()->setApp(key(), "seenAs", m_id.name);
        m_backend->store()->setApp(key(), "icon", m_id.icon);
    }
}
bool AppEntry::active() const { return std::any_of(m_streams.begin(), m_streams.end(), [](StreamEntry *s) { return s->active(); }); }
bool AppEntry::pinned() const { return m_backend->store()->app(key())["pinned"].toBool(); }
void AppEntry::setPinned(bool p) { saveRule("pinned", p ? QJsonValue(true) : QJsonValue()); Q_EMIT rulesChanged(); }
bool AppEntry::hidden() const { return m_backend->store()->app(key())["hidden"].toBool(); }
void AppEntry::setHidden(bool h) { saveRule("hidden", h ? QJsonValue(true) : QJsonValue()); Q_EMIT rulesChanged(); }
bool AppEntry::remembered() const
{
    const QJsonObject r = m_backend->store()->app(key());
    return r.contains("volume") || r.contains("output") || r.contains("muted") || r.contains("processing") || r.contains("name");
}
double AppEntry::volume() const
{
    if (m_id.event && eventVolume())
        return AudioBackend::fromPulse(eventVolume()->volume());
    if (m_streams.isEmpty())
        return m_lastVolume;
    double v = 0;
    for (StreamEntry *s : m_streams)
        v = std::max(v, s->volume());
    return v;
}
void AppEntry::setVolume(double v)
{
    v = std::clamp(v, 0.0, std::max(1.0, m_backend->maxVolume()));
    if (m_id.event && eventVolume()) {
        eventVolume()->setVolume(AudioBackend::toPulse(v));
        return;
    }
    // Keep the relative levels of grouped streams.
    const double now = volume();
    for (StreamEntry *s : std::as_const(m_streams))
        s->setVolume(now > 0.001 ? s->volume() / now * v : v);
    m_lastVolume = v;
    if (m_backend->store()->setting("rememberVolumes").toBool() && !m_input)
        saveRule("volume", std::round(v * 1000) / 1000);
    if (m_streams.isEmpty())
        Q_EMIT volumeChanged();
    Q_EMIT rulesChanged();
}
bool AppEntry::muted() const
{
    if (m_id.event && eventVolume())
        return eventVolume()->isMuted();
    return m_streams.isEmpty() ? m_lastMuted : std::all_of(m_streams.begin(), m_streams.end(), [](StreamEntry *s) { return s->muted(); });
}
void AppEntry::setMuted(bool m)
{
    if (m_id.event && eventVolume()) {
        eventVolume()->setMuted(m);
        return;
    }
    for (StreamEntry *s : std::as_const(m_streams))
        s->setMuted(m);
    m_lastMuted = m;
    if (m_backend->store()->setting("rememberVolumes").toBool() && !m_input)
        saveRule("muted", m ? QJsonValue(true) : QJsonValue());
    if (m_streams.isEmpty())
        Q_EMIT mutedChanged();
    Q_EMIT rulesChanged();
}
QString AppEntry::output() const { return m_backend->store()->app(key())[m_input ? "input" : "output"].toString(); }
void AppEntry::setOutput(const QString &name)
{
    saveRule(m_input ? "input" : "output", name.isEmpty() ? QJsonValue() : QJsonValue(name));
    for (StreamEntry *s : std::as_const(m_streams))
        s->moveTo(name);
    Q_EMIT outputChanged();
    Q_EMIT rulesChanged();
}
QString AppEntry::processing() const { return m_backend->store()->app(key())["processing"].toString(); }
void AppEntry::setProcessing(const QString &mode)
{
    saveRule("processing", mode.isEmpty() ? QJsonValue() : QJsonValue(mode));
    Q_EMIT rulesChanged();
    Q_EMIT m_backend->appRulesChanged();
}
QList<QObject *> AppEntry::streamObjects() const
{
    QList<QObject *> l;
    for (StreamEntry *s : m_streams)
        l << s;
    return l;
}
void AppEntry::attach(StreamEntry *s)
{
    m_streams << s;
    const auto fwd = [this, s](auto signal, auto mine) { connect(s, signal, this, mine); };
    fwd(&StreamEntry::activeChanged, &AppEntry::activeChanged);
    fwd(&StreamEntry::mutedChanged, &AppEntry::mutedChanged);
    connect(s, &StreamEntry::volumeChanged, this, [this, s] {
        m_lastVolume = volume();
        // Someone else moved it (Plasma, the application itself): follow, once it settled.
        if (!m_input && s->age.elapsed() > 1500 && m_backend->store()->app(key()).contains("volume") && m_backend->store()->setting("rememberVolumes").toBool())
            m_backend->store()->setApp(key(), "volume", std::round(m_lastVolume * 1000) / 1000);
        Q_EMIT volumeChanged();
    });
    if (!m_id.event) {
        const QJsonObject r = m_backend->store()->app(key());
        if (!m_input && m_backend->store()->setting("rememberVolumes").toBool()) {
            const auto restore = [this, s] {
                const QJsonObject r = m_backend->store()->app(key());
                if (r.contains("volume") && std::abs(s->volume() - r["volume"].toDouble(1)) > 0.005)
                    s->setVolume(r["volume"].toDouble(1));
                if (r["muted"].toBool() && !s->muted())
                    s->setMuted(true);
            };
            restore();
            // WirePlumber restores its own idea of a new stream's volume, sometimes after us.
            // A change made here meanwhile is already in the rule, so this never undoes it.
            // Only for streams on their own: a group may hold deliberate differences.
            if (m_streams.size() == 1)
                for (int ms : {200, 900})
                    QTimer::singleShot(ms, s, restore);
        }
        const QString out = output();
        if (!out.isEmpty() && m_backend->device(out))
            s->moveTo(out);
    }
    lastSeen.restart();
    Q_EMIT streamsChanged();
    Q_EMIT volumeChanged();
    Q_EMIT mutedChanged();
    Q_EMIT activeChanged();
}
void AppEntry::detach(StreamEntry *s)
{
    if (m_streams.size() == 1) {
        m_lastVolume = s->volume();
        m_lastMuted = s->muted();
    }
    m_streams.removeOne(s);
    s->disconnect(this);
    lastSeen.restart();
    Q_EMIT streamsChanged();
    Q_EMIT activeChanged();
    Q_EMIT volumeChanged();
}
void AppEntry::rename(const QString &n)
{
    saveRule("name", n.trimmed().isEmpty() ? QJsonValue() : QJsonValue(n.trimmed()));
    Q_EMIT labelChanged();
    Q_EMIT rulesChanged();
}
void AppEntry::mergeInto(const QString &other)
{
    QJsonObject a = m_backend->store()->section("aliases");
    a[key()] = other;
    m_backend->store()->write("aliases", a);
    m_backend->remerge(key());
}
void AppEntry::resetRules()
{
    QJsonObject apps = m_backend->store()->section("apps");
    apps.remove(key());
    m_backend->store()->write("apps", apps);
    QJsonObject al = m_backend->store()->section("aliases");
    for (const QString &k : al.keys())
        if (al[k] == key())
            al.remove(k);
    m_backend->store()->write("aliases", al);
    for (StreamEntry *s : std::as_const(m_streams)) {
        s->setVolume(1);
        s->setMuted(false);
        s->moveTo({});
    }
    m_lastVolume = 1;
    m_lastMuted = false;
    Q_EMIT labelChanged();
    Q_EMIT volumeChanged();
    Q_EMIT mutedChanged();
    Q_EMIT outputChanged();
    Q_EMIT rulesChanged();
    Q_EMIT m_backend->appRulesChanged();
}

QVariant AppModel::data(const QModelIndex &i, int role) const
{
    return i.isValid() && i.row() < m_items.size() && role == Qt::UserRole ? QVariant::fromValue<QObject *>(m_items[i.row()]) : QVariant();
}
AppEntry *AppModel::find(const QString &key) const
{
    for (AppEntry *e : m_items)
        if (e->key() == key)
            return e;
    return nullptr;
}
void AppModel::insert(AppEntry *e)
{
    // Pinned applications come first; everything else is appended in order of appearance.
    int row = m_items.size();
    if (e->pinned())
        for (row = 0; row < m_items.size() && m_items[row]->pinned(); ++row) { }
    beginInsertRows({}, row, row);
    m_items.insert(row, e);
    endInsertRows();
    Q_EMIT countChanged();
}
void AppModel::remove(AppEntry *e)
{
    const int row = m_items.indexOf(e);
    if (row < 0)
        return;
    beginRemoveRows({}, row, row);
    m_items.removeAt(row);
    endRemoveRows();
    e->deleteLater();
    Q_EMIT countChanged();
}

// ---------------------------------------------------------------- backend

AudioBackend::AudioBackend(Store *store, QObject *parent) : QObject(parent), m_store(store)
{
    Context::setApplicationId("org.pawdio.Pawdio");
    Context *c = Context::instance();
    const auto apps = store->section("apps");
    for (auto it = apps.begin(); it != apps.end(); ++it) {
        const QJsonObject r = it->toObject();
        if (r["pinned"].toBool())
            m_apps.insert(new AppEntry(this, {it.key(), r["seenAs"].toString(it.key()), r["icon"].toString(), false}, false));
    }
    connect(c, &Context::sinkAdded, this, [this](Sink *s) { addDevice(s, false); });
    connect(c, &Context::sinkRemoved, this, [this](Sink *s) { removeDevice(s, false); });
    connect(c, &Context::sourceAdded, this, [this](Source *s) { addDevice(s, true); });
    connect(c, &Context::sourceRemoved, this, [this](Source *s) { removeDevice(s, true); });
    connect(c, &Context::sinkInputAdded, this, [this](SinkInput *s) { addStream(s, false); });
    connect(c, &Context::sinkInputRemoved, this, [this](SinkInput *s) { removeStream(s->index(), false); });
    connect(c, &Context::sourceOutputAdded, this, [this](SourceOutput *s) { addStream(s, true); });
    connect(c, &Context::sourceOutputRemoved, this, [this](SourceOutput *s) { removeStream(s->index(), true); });
    const auto card = [this](Card *k) {
        connect(k, &Card::activeProfileIndexChanged, this, &AudioBackend::cardsChanged);
        connect(k, &Card::profilesChanged, this, &AudioBackend::cardsChanged);
        Q_EMIT cardsChanged();
    };
    connect(c, &Context::cardAdded, this, card);
    connect(c, &Context::cardRemoved, this, &AudioBackend::cardsChanged);
    connect(c, &Context::stateChanged, this, &AudioBackend::readyChanged);
    connect(c->server(), &Server::defaultSinkChanged, this, &AudioBackend::updateDefaults);
    connect(c->server(), &Server::defaultSourceChanged, this, &AudioBackend::updateDefaults);
    connect(c->server(), &Server::updated, this, &AudioBackend::readyChanged);
    for (Card *k : c->cards()) card(k);
    for (Sink *s : c->sinks()) addDevice(s, false);
    for (Source *s : c->sources()) addDevice(s, true);
    for (SinkInput *s : c->sinkInputs()) addStream(s, false);
    for (SourceOutput *s : c->sourceOutputs()) addStream(s, true);
}

bool AudioBackend::ready() const { return Context::instance()->state() == Context::State::Ready; }
static QList<QObject *> sorted(const QList<DeviceEntry *> &l)
{
    QList<DeviceEntry *> s = l;
    std::stable_sort(s.begin(), s.end(), [](DeviceEntry *a, DeviceEntry *b) {
        return std::tuple(!a->favorite(), a->isVirtual()) < std::tuple(!b->favorite(), b->isVirtual());
    });
    return QList<QObject *>(s.begin(), s.end());
}
QList<QObject *> AudioBackend::outputObjects() const { return sorted(m_outputs); }
QList<QObject *> AudioBackend::inputObjects() const { return sorted(m_inputs); }
double AudioBackend::maxVolume() const { return std::clamp(m_store->setting("maxVolume").toDouble() / 100, 0.1, 1.5); }

DeviceEntry *AudioBackend::device(const QString &name) const
{
    for (const auto &l : {m_outputs, m_inputs})
        for (DeviceEntry *d : l)
            if (d->name() == name)
                return d;
    return nullptr;
}
DeviceEntry *AudioBackend::deviceByIndex(quint32 index, bool input) const
{
    for (DeviceEntry *d : input ? m_inputs : m_outputs)
        if (d->device() && d->device()->index() == index)
            return d;
    return nullptr;
}

void AudioBackend::addDevice(Device *d, bool input)
{
    if (ours(d->name()) || (input && (d->name().endsWith(u".monitor") || d->pulseProperties().value("device.class").toString() == u"monitor")) || device(d->name()))
        return;
    auto *e = new DeviceEntry(this, d, input);
    (input ? m_inputs : m_outputs) << e;
    connect(e, &DeviceEntry::labelChanged, this, &AudioBackend::devicesChanged);
    e->refreshFormat();
    // Applications that asked for this device get it back.
    for (AppEntry *a : (input ? m_recorders : m_apps).items())
        if (a->output() == e->name())
            for (StreamEntry *s : a->streams())
                s->moveTo(e->name());
    Q_EMIT devicesChanged();
    updateDefaults();
    Q_EMIT deviceAdded(e->name(), e->label(), input);
}
void AudioBackend::removeDevice(Device *d, bool input)
{
    auto &list = input ? m_inputs : m_outputs;
    for (DeviceEntry *e : list)
        if (e->name() == d->name() && (!e->device() || e->device() == d)) {
            const QString name = e->name(), label = e->label();
            list.removeOne(e);
            e->deleteLater();
            Q_EMIT devicesChanged();
            updateDefaults();
            Q_EMIT deviceRemoved(name, label, input);
            return;
        }
}
void AudioBackend::updateDefaults()
{
    Server *s = Context::instance()->server();
    DeviceEntry *o = s->defaultSink() ? device(s->defaultSink()->name()) : nullptr;
    DeviceEntry *i = s->defaultSource() ? device(s->defaultSource()->name()) : nullptr;
    if (o != m_output || i != m_input) {
        m_output = o;
        m_input = i;
        Q_EMIT defaultsChanged();
    }
}

void AudioBackend::addStream(Stream *s, bool input)
{
    QVariantMap p = s->properties();
    if (s->client()) {
        const auto cp = s->client()->properties();
        for (auto it = cp.begin(); it != cp.end(); ++it)
            if (!p.contains(it.key()))
                p[it.key()] = it.value();
    }
    const QString node = p["node.name"].toString(), app = p["application.id"].toString();
    if (ours(node) || app.startsWith(u"org.pawdio.") || p.contains("node.link-group") || s->isVirtualStream()
        || (input && (p["stream.monitor"].toString() == u"true" || p["stream.capture.sink"].toString() == u"true" || app == u"org.PulseAudio.pavucontrol" || p["resample.method"].toString() == u"peaks")))
        return;
    auto *e = new StreamEntry(this, s, input);
    m_streams << e;
    connect(e, &StreamEntry::activeChanged, this, input ? &AudioBackend::recordingChanged : &AudioBackend::playingChanged);
    placeStream(e);
    Q_EMIT(input ? recordingChanged() : playingChanged());
    Q_EMIT streamsChanged();
}
void AudioBackend::placeStream(StreamEntry *e)
{
    AppIdentity id = e->identity();
    if (id.event)
        id = {"events", "Notification sounds", "preferences-desktop-notification", true};
    const QString alias = m_store->section("aliases")[id.key].toString();
    if (!alias.isEmpty())
        id.key = alias;
    AppModel &model = e->isInput() ? m_recorders : m_apps;
    AppEntry *a = model.find(id.key);
    if (!a) {
        a = new AppEntry(this, id, e->isInput());
        a->attach(e);
        model.insert(a);
    } else {
        a->attach(e);
    }
}
void AudioBackend::remerge(const QString &key)
{
    AppEntry *a = m_apps.find(key);
    if (!a)
        return;
    const auto streams = a->streams();
    for (StreamEntry *s : streams) {
        a->detach(s);
        placeStream(s);
    }
    m_apps.remove(a);
}
void AudioBackend::removeStream(quint32 index, bool input)
{
    for (StreamEntry *e : std::as_const(m_streams)) {
        if (e->isInput() != input || quint32(e->index()) != index)
            continue;
        m_streams.removeOne(e);
        AppModel &model = input ? m_recorders : m_apps;
        for (AppEntry *a : model.items())
            if (a->streams().contains(e)) {
                a->detach(e);
                if (input && a->streams().isEmpty())
                    model.remove(a);
                break;
            }
        e->deleteLater();
        Q_EMIT(input ? recordingChanged() : playingChanged());
        Q_EMIT streamsChanged();
        return;
    }
}
void AudioBackend::prune()
{
    const auto items = m_apps.items();
    for (AppEntry *a : items)
        if (a->streams().isEmpty() && !a->pinned() && a->lastSeen.elapsed() > 10 * 60 * 1000)
            m_apps.remove(a);
}
bool AudioBackend::recording() const { return std::any_of(m_streams.begin(), m_streams.end(), [](StreamEntry *s) { return s->isInput() && s->active(); }); }
bool AudioBackend::playing() const { return std::any_of(m_streams.begin(), m_streams.end(), [](StreamEntry *s) { return !s->isInput() && s->active(); }); }

QVariantList AudioBackend::cards() const
{
    QVariantList l;
    for (Card *c : Context::instance()->cards())
        l << QVariantMap{{"index", c->index()}, {"name", c->name()}, {"label", c->properties().value("device.description").toString()}, {"profiles", profileList(c)}, {"profile", c->activeProfileIndex()}};
    return l;
}
void AudioBackend::setCardProfile(int card, int profile)
{
    for (Card *c : Context::instance()->cards())
        if (int(c->index()) == card && profile >= 0 && profile < c->profiles().size())
            c->setActiveProfileIndex(profile);
}
void AudioBackend::stepOutputVolume(double step)
{
    if (!m_output)
        return;
    if (step > 0 && m_output->muted())
        m_output->setMuted(false);
    // Land on round numbers, so five clicks up and five down come back to the start.
    const double v = std::round((m_output->volume() + step) * 100) / 100;
    m_output->setVolume(v);
}
QString AudioBackend::serverText() const
{
    Server *s = Context::instance()->server();
    if (!ready())
        return "Waiting for the audio server…";
    return (s->isPipeWire() ? "PipeWire " : "PulseAudio ") + s->version() + (s->hasWirePlumber() ? " · WirePlumber " + s->wirePlumberVersion() : QString());
}
QString AudioBackend::foreignProcessor() const
{
    for (DeviceEntry *d : m_outputs)
        if (d->name() == u"easyeffects_sink")
            return "EasyEffects";
    if (m_output && m_output->isVirtual() && m_output->name() != u"pawdio_everywhere" && !m_output->name().startsWith(u"test_"))
        return m_output->label();
    return {};
}
