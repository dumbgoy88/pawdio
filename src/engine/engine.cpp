#include "engine.h"
#include "core/appid.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <spa/debug/types.h>
#include <spa/param/audio/raw-utils.h>
#include <spa/param/format-utils.h>
#include <spa/param/props.h>
#include <spa/pod/builder.h>
#include <spa/utils/json.h>

Engine::Module::~Module()
{
    if (module) {
        spa_hook_remove(&hook);
        pw_impl_module_destroy(module);
    }
}

// ---------------------------------------------------------------- C callbacks

static const pw_node_events nodeEvents = {
    .version = PW_VERSION_NODE_EVENTS,
    .info = [](void *d, const pw_node_info *info) { auto *o = static_cast<Engine::Obj *>(d); o->engine->onNodeInfo(o, info); },
    .param = [](void *d, int, uint32_t id, uint32_t, uint32_t, const spa_pod *p) { auto *o = static_cast<Engine::Obj *>(d); o->engine->onNodeParam(o, id, p); },
};
static const pw_registry_events registryEvents = {
    .version = PW_VERSION_REGISTRY_EVENTS,
    .global = [](void *d, uint32_t id, uint32_t, const char *type, uint32_t, const spa_dict *props) { static_cast<Engine *>(d)->onGlobal(id, type, props); },
    .global_remove = [](void *d, uint32_t id) { static_cast<Engine *>(d)->onGlobalRemove(id); },
};
static const pw_metadata_events metadataEvents = {
    .version = PW_VERSION_METADATA_EVENTS,
    .property = [](void *d, uint32_t subject, const char *key, const char *, const char *value) { return static_cast<Engine *>(d)->onMetadata(subject, key, value); },
};
static const pw_core_events coreEvents = {
    .version = PW_VERSION_CORE_EVENTS,
    .done = [](void *d, uint32_t, int seq) { static_cast<Engine *>(d)->onCoreDone(seq); },
    .error = [](void *d, uint32_t id, int, int res, const char *msg) { static_cast<Engine *>(d)->onCoreError(id, res, msg); },
};

static QVariantMap toMap(const spa_dict *d)
{
    QVariantMap m;
    if (d)
        for (uint32_t i = 0; i < d->n_items; ++i)
            m.insert(QString::fromUtf8(d->items[i].key), QString::fromUtf8(d->items[i].value));
    return m;
}

// ---------------------------------------------------------------- life cycle

Engine::Engine(QObject *parent) : QObject(parent), m_caps(dsp::Caps::detect())
{
    m_resolve.setSingleShot(true);
    m_resolve.setInterval(0);
    connect(&m_resolve, &QTimer::timeout, this, &Engine::resolve);
    m_reconnect.setInterval(1000);
    connect(&m_reconnect, &QTimer::timeout, this, [this] { if (connectCore()) m_reconnect.stop(); });
    m_pendingTimeout.setSingleShot(true);
    m_pendingTimeout.setInterval(4000);
    connect(&m_pendingTimeout, &QTimer::timeout, this, [this] {
        // A chain that never came up is dropped; whatever ran before keeps running.
        if (!m_outNext.isEmpty()) {
            m_failedOut = m_outNext.last()->graph.signature();
            safeDelete(std::exchange(m_outNext, {}));
        }
        if (!m_micNext.isEmpty()) {
            m_failedMic = m_micNext.last()->graph.signature();
            safeDelete(std::exchange(m_micNext, {}));
        }
        m_error = "The processing chain did not start, so it was left out.";
        schedule();
    });
    m_stuck.setSingleShot(true);
    m_stuck.setInterval(1500);
    connect(&m_stuck, &QTimer::timeout, this, &Engine::checkStuck);
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(500);
    connect(&m_saveTimer, &QTimer::timeout, this, &Engine::save);
}

QString Engine::configPath() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/pawdio/engine.json"; }

void Engine::save() const
{
    QDir().mkpath(QFileInfo(configPath()).path());
    QSaveFile f(configPath());
    QJsonObject c = m_config;
    c["bypass"] = m_bypass;
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(c).toJson());
        f.commit();
    }
}

bool Engine::start()
{
    if (QFile f(configPath()); f.open(QIODevice::ReadOnly)) {
        const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
        if (d.isObject()) {
            m_config = d.object();
            m_bypass = m_config["bypass"].toBool();
        } else {
            m_error = "The saved processing settings were unreadable and were ignored.";
        }
    }
    pw_init(nullptr, nullptr);
    m_loop = pw_main_loop_new(nullptr);
    if (!m_loop)
        return false;
    pw_loop *l = pw_main_loop_get_loop(m_loop);
    pw_loop_enter(l);
    // Run PipeWire's control loop inside Qt's.
    m_notifier = new QSocketNotifier(pw_loop_get_fd(l), QSocketNotifier::Read, this);
    connect(m_notifier, &QSocketNotifier::activated, this, [this, l] {
        for (int i = 0; i < 32 && pw_loop_iterate(l, 0) > 0; ++i) { }
    });
    if (!connectCore())
        m_reconnect.start();
    return true;
}

Engine::~Engine()
{
    if (m_saveTimer.isActive())
        save();
    disconnectCore();
    if (m_loop) {
        delete m_notifier;
        pw_loop_leave(pw_main_loop_get_loop(m_loop));
        pw_main_loop_destroy(m_loop);
        pw_deinit();
    }
}

bool Engine::connectCore()
{
    m_context = pw_context_new(pw_main_loop_get_loop(m_loop), pw_properties_new(PW_KEY_CONFIG_NAME, "client.conf", nullptr), 0);
    if (!m_context)
        return false;
    m_core = pw_context_connect(m_context, pw_properties_new(PW_KEY_APP_NAME, "Pawdio Engine", PW_KEY_APP_ID, "org.pawdio.Engine", nullptr), 0);
    if (!m_core) {
        pw_context_destroy(std::exchange(m_context, nullptr));
        return false;
    }
    pw_core_add_listener(m_core, &m_coreHook, &coreEvents, this);
    m_registry = pw_core_get_registry(m_core, PW_VERSION_REGISTRY, 0);
    pw_registry_add_listener(m_registry, &m_registryHook, &registryEvents, this);
    m_synced = false;
    m_syncRounds = 0;
    m_syncSeq = pw_core_sync(m_core, PW_ID_CORE, 0);
    pw_loop_iterate(pw_main_loop_get_loop(m_loop), 0);
    return true;
}

void Engine::disconnectCore()
{
    if (!m_context)
        return;
    // Hand streams back first, so they never wait on a sink that is going away.
    if (m_metadata)
        for (uint32_t id : m_ourTarget.keys())
            clearTarget(id);
    if (m_core)
        pw_core_sync(m_core, 0, 0);
    for (ModuleSet *s : {&m_out, &m_outNext, &m_mic, &m_micNext})
        qDeleteAll(std::exchange(*s, {}));
    for (pw_impl_module **m : {&m_combine, &m_loopback})
        if (*m)
            pw_impl_module_destroy(std::exchange(*m, nullptr));
    m_combineArgs.clear();
    m_loopbackArgs.clear();
    for (Obj *o : std::as_const(m_nodes)) {
        if (o->proxy) {
            spa_hook_remove(&o->nodeHook);
            pw_proxy_destroy(o->proxy);
        }
        delete o;
    }
    m_nodes.clear();
    m_clients.clear();
    m_streamTarget.clear();
    m_ourTarget.clear();
    m_ourSerials.clear();
    m_defaultSink.clear();
    m_defaultSource.clear();
    if (m_metadata) {
        spa_hook_remove(&m_metadataHook);
        pw_proxy_destroy(reinterpret_cast<pw_proxy *>(std::exchange(m_metadata, nullptr)));
    }
    if (m_registry) {
        spa_hook_remove(&m_registryHook);
        pw_proxy_destroy(reinterpret_cast<pw_proxy *>(std::exchange(m_registry, nullptr)));
    }
    if (m_core) {
        spa_hook_remove(&m_coreHook);
        pw_core_disconnect(std::exchange(m_core, nullptr));
    }
    pw_context_destroy(std::exchange(m_context, nullptr));
}

void Engine::onCoreDone(int seq)
{
    if (m_synced || seq != m_syncSeq)
        return;
    // One more round trip: objects bound during the listing report their state first.
    if (++m_syncRounds == 1) {
        m_syncSeq = pw_core_sync(m_core, PW_ID_CORE, 0);
        return;
    }
    m_synced = true;
    schedule();
}

void Engine::onCoreError(uint32_t id, int res, const char *message)
{
    if (id != PW_ID_CORE) {
        qWarning("pipewire object %u: %s", id, message);
        return;
    }
    if (res == -EPIPE) {
        // The server went away. Tear down outside this callback, then keep trying.
        QTimer::singleShot(0, this, [this] {
            disconnectCore();
            m_error.clear();
            publish();
            m_reconnect.start();
        });
    }
}

// ---------------------------------------------------------------- registry

void Engine::onGlobal(uint32_t id, const char *type, const spa_dict *props)
{
    if (!strcmp(type, PW_TYPE_INTERFACE_Client)) {
        m_clients[id] = toMap(props);
        return;
    }
    if (!strcmp(type, PW_TYPE_INTERFACE_Metadata)) {
        const char *name = props ? spa_dict_lookup(props, PW_KEY_METADATA_NAME) : nullptr;
        if (!m_metadata && name && !strcmp(name, "default")) {
            m_metadata = static_cast<pw_metadata *>(pw_registry_bind(m_registry, id, type, PW_VERSION_METADATA, 0));
            m_metadataId = id;
            pw_metadata_add_listener(m_metadata, &m_metadataHook, &metadataEvents, this);
        }
        return;
    }
    if (strcmp(type, PW_TYPE_INTERFACE_Node))
        return;
    const QVariantMap p = toMap(props);
    const QString cls = p["media.class"].toString();
    if (!cls.startsWith(u"Audio/") && !cls.startsWith(u"Stream/"))
        return;
    auto *o = new Obj{.engine = this, .id = id, .name = p["node.name"].toString(), .cls = cls, .serial = p["object.serial"].toULongLong(), .props = p};
    m_nodes[id] = o;
    o->proxy = static_cast<pw_proxy *>(pw_registry_bind(m_registry, id, type, PW_VERSION_NODE, 0));
    if (o->proxy)
        pw_node_add_listener(reinterpret_cast<pw_node *>(o->proxy), &o->nodeHook, &nodeEvents, o);
    if (cls.startsWith(u"Stream/") && o->proxy) {
        // EnumFormat still describes what the application plays; the port count does not.
        uint32_t ids[] = {SPA_PARAM_EnumFormat};
        pw_node_subscribe_params(reinterpret_cast<pw_node *>(o->proxy), ids, 1);
    }
    schedule();
}

void Engine::onGlobalRemove(uint32_t id)
{
    m_clients.remove(id);
    m_streamTarget.remove(id);
    m_ourTarget.remove(id);
    if (id == m_metadataId && m_metadata) {
        spa_hook_remove(&m_metadataHook);
        pw_proxy_destroy(reinterpret_cast<pw_proxy *>(std::exchange(m_metadata, nullptr)));
        m_metadataId = SPA_ID_INVALID;
    }
    if (Obj *o = m_nodes.take(id)) {
        if (o->proxy) {
            spa_hook_remove(&o->nodeHook);
            pw_proxy_destroy(o->proxy);
        }
        delete o;
        schedule();
    }
}

void Engine::onNodeInfo(Obj *o, const pw_node_info *info)
{
    if (info->change_mask & PW_NODE_CHANGE_MASK_STATE) {
        o->state = info->state;
        if (isOurs(o) && !m_stuck.isActive() && (isStuck(m_out) || isStuck(m_mic)))
            m_stuck.start();
    }
    if (info->change_mask & PW_NODE_CHANGE_MASK_PROPS) {
        const QVariantMap p = toMap(info->props);
        for (auto it = p.begin(); it != p.end(); ++it)
            o->props[it.key()] = it.value();
        QString pos = p["audio.position"].toString();
        QStringList list = pos.remove(u'[').remove(u']').replace(u',', u' ').split(u' ', Qt::SkipEmptyParts);
        if (!list.isEmpty())
            o->positions = list;
    }
    if (!o->ready || info->change_mask & PW_NODE_CHANGE_MASK_PROPS) {
        o->ready = true;
        schedule();
    }
}

void Engine::onNodeParam(Obj *o, uint32_t id, const spa_pod *param)
{
    if (id != SPA_PARAM_EnumFormat || !param)
        return;
    spa_audio_info_raw info{};
    uint32_t mt = 0, ms = 0;
    if (spa_format_parse(param, &mt, &ms) < 0 || mt != SPA_MEDIA_TYPE_audio || ms != SPA_MEDIA_SUBTYPE_raw)
        return;
    if (spa_format_audio_raw_parse(param, &info) >= 0 && info.channels > 0 && int(info.channels) != o->channels) {
        o->channels = info.channels;
        schedule();
    }
}

int Engine::onMetadata(uint32_t subject, const char *key, const char *value)
{
    if (!key) { // everything about this subject was cleared
        m_streamTarget.remove(subject);
        schedule();
        return 0;
    }
    if (subject == PW_ID_CORE) {
        const QString name = value ? QJsonDocument::fromJson(value).object()["name"].toString() : QString();
        if (!strcmp(key, "default.audio.sink"))
            m_defaultSink = name;
        else if (!strcmp(key, "default.audio.source"))
            m_defaultSource = name;
        else
            return 0;
        schedule();
    } else if (!strcmp(key, "target.object")) {
        const quint64 serial = value ? QByteArray(value).replace('"', "").toULongLong() : 0;
        if (serial && serial != ~0ull)
            m_streamTarget[subject] = serial;
        else
            m_streamTarget.remove(subject);
        if (m_ourTarget.contains(subject) && m_ourTarget[subject] != serial)
            m_ourTarget.remove(subject);
        schedule();
    }
    return 0;
}

Engine::Obj *Engine::nodeByName(const QString &name) const
{
    if (!name.isEmpty())
        for (Obj *o : m_nodes)
            if (o->name == name)
                return o;
    return nullptr;
}
bool Engine::isOurs(const Obj *o) const { return o->name.startsWith(u"pawdio."); }

// ---------------------------------------------------------------- modules

// A graph can load and still fail when audio starts, for example on an unreadable impulse
// file. Its input then runs and swallows sound while its output stays asleep.
bool Engine::isStuck(const ModuleSet &set) const
{
    for (const Module *m : set) {
        const bool mic = m->role == u"mic";
        const Obj *a = nodeByName(m->sinkName), *b = nodeByName(m->sinkName + (mic ? ".in" : ".out"));
        if (!a || !b)
            continue;
        if (a->state == PW_NODE_STATE_ERROR || b->state == PW_NODE_STATE_ERROR)
            return true;
        if (a->state == PW_NODE_STATE_RUNNING && b->state != PW_NODE_STATE_RUNNING)
            return true;
    }
    return false;
}

void Engine::checkStuck()
{
    const auto drop = [&](ModuleSet &set, QString &failed, QString &target, const QString &message) {
        if (!isStuck(set))
            return;
        failed = set.first()->graph.signature();
        safeDelete(std::exchange(set, {}));
        target.clear();
        m_error = message;
        schedule();
    };
    drop(m_out, m_failedOut, m_outTarget, "An effect failed to start, so audio is playing without processing.");
    drop(m_mic, m_failedMic, m_micTarget, "An effect failed to start, so the microphone is unprocessed.");
}

static QString posList(const QStringList &p) { return "[ " + p.join(u' ') + " ]"; }

Engine::Module *Engine::load(const QString &role, const dsp::Graph &g, const QString &capture, const QString &playback)
{
    static const QHash<QString, QString> descriptions = {{"main", "Pawdio processing"}, {"stereo", "Pawdio surround upmix"}, {"surround", "Pawdio surround downmix"}, {"mic", "Pawdio microphone"}};
    auto *m = new Module{.engine = this, .role = role, .sinkName = QStringLiteral("pawdio.%1.%2").arg(role).arg(m_generation), .graph = g};
    const bool mic = role == u"mic";
    const QString shared = "state.restore-props = false state.restore-target = false ";
    // The device side never falls back to another output: a chain is tuned for one device.
    const QString inner = QStringLiteral("node.name = \"%1.%2\" node.passive = true node.dont-fallback = true node.linger = true stream.dont-remix = true ").arg(m->sinkName, mic ? "in" : "out") + shared;
    const QString outer = QStringLiteral("node.name = \"%1\" node.description = \"%2\" node.virtual = true ").arg(m->sinkName, descriptions[role]) + shared;
    QString args = "{ node.description = \"" + descriptions[role] + "\" media.name = \"" + descriptions[role] + "\" filter.graph = " + g.toSpa() + ' ';
    if (mic) {
        args += "capture.props = { " + inner + "target.object = \"" + capture + "\" audio.position = " + posList(g.inPos) + " } ";
        args += "playback.props = { " + outer + "media.class = Audio/Source audio.position = " + posList(g.outPos) + " } }";
    } else {
        args += "capture.props = { " + outer + "media.class = Audio/Sink audio.position = " + posList(g.inPos) + " } ";
        args += "playback.props = { " + inner + "target.object = \"" + playback + "\" audio.position = " + posList(g.outPos) + " } }";
    }
    m->module = pw_context_load_module(m_context, "libpipewire-module-filter-chain", args.toUtf8().constData(), nullptr);
    if (!m->module) {
        qWarning("could not load the %s chain: %s", qPrintable(role), strerror(errno));
        delete m;
        return nullptr;
    }
    static const pw_impl_module_events events = {
        .version = PW_VERSION_IMPL_MODULE_EVENTS,
        .destroy = [](void *d) { // the module can remove itself, e.g. when its stream fails
            auto *mod = static_cast<Module *>(d);
            spa_hook_remove(&mod->hook);
            mod->module = nullptr;
            mod->engine->schedule();
        },
    };
    pw_impl_module_add_listener(m->module, &m->hook, &events, m);
    return m;
}

void Engine::safeDelete(ModuleSet set)
{
    // Streams need a moment to move over before their old sink disappears.
    if (!set.isEmpty())
        QTimer::singleShot(400, this, [set] { qDeleteAll(set); });
}

void Engine::pushControls(Module *m, const dsp::Graph &g)
{
    const auto before = m->graph.controls(), after = g.controls();
    m->graph = g;
    // The filter graph's controls live on the capture side.
    Obj *node = nodeByName(m->role == u"mic" ? m->sinkName + ".in" : m->sinkName);
    if (!node || !node->proxy)
        return;
    QVector<QPair<QByteArray, float>> changed;
    for (auto it = after.begin(); it != after.end(); ++it)
        if (before.value(it.key(), qQNaN()) != it.value())
            changed.append({it.key().toUtf8(), float(it.value())});
    if (changed.isEmpty())
        return;
    QByteArray buffer(1024 + changed.size() * 96, 0);
    spa_pod_builder b;
    spa_pod_builder_init(&b, buffer.data(), buffer.size());
    spa_pod_frame f[2];
    spa_pod_builder_push_object(&b, &f[0], SPA_TYPE_OBJECT_Props, SPA_PARAM_Props);
    spa_pod_builder_prop(&b, SPA_PROP_params, 0);
    spa_pod_builder_push_struct(&b, &f[1]);
    for (const auto &[k, v] : changed) {
        spa_pod_builder_string(&b, k.constData());
        spa_pod_builder_float(&b, v);
    }
    spa_pod_builder_pop(&b, &f[1]);
    if (auto *pod = static_cast<spa_pod *>(spa_pod_builder_pop(&b, &f[0])))
        pw_node_set_param(reinterpret_cast<pw_node *>(node->proxy), SPA_PARAM_Props, 0, pod);
}

// ---------------------------------------------------------------- decisions

static bool hasEnabledEffect(const QJsonObject &o)
{
    for (const auto &fx : o["chain"].toArray())
        if (fx.toObject()["enabled"].toBool(true))
            return true;
    return false;
}

void Engine::resolve()
{
    if (!m_core || !m_metadata || !m_synced)
        return;
    resolveOutput();
    resolveInput();
    resolveCombine();
    route();
    publish();
}

void Engine::resolveOutput()
{
    const QJsonObject outputs = m_config["outputs"].toObject();
    Obj *sink = nodeByName(m_defaultSink);
    struct Plan { QString role; dsp::Graph graph; };
    QVector<Plan> plans;
    if (sink && sink->ready && !sink->positions.isEmpty() && !isOurs(sink) && outputs.contains(sink->name)) {
        const QJsonObject o = outputs[sink->name].toObject();
        const QStringList pos = sink->positions;
        const bool multi = pos.size() > 2;
        const bool up = multi && pos.contains("FL") && o["upmix"].toObject()["mode"].toString("off") != u"off";
        const bool down = !multi && o["downmix"].toObject()["enabled"].toBool();
        if (o["enabled"].toBool(true) && (up || down || hasEnabledEffect(o) || !dsp::speakersAreDefault(o))) {
            m_skipped.clear();
            plans.append({"main", dsp::buildMain(o, pos, m_caps)});
            m_skipped = plans[0].graph.skipped;
            if (up)
                plans.append({"stereo", dsp::buildUpmix(o["upmix"].toObject(), pos)});
            if (down)
                plans.append({"surround", dsp::buildDownmix(o["downmix"].toObject(), pos)});
        }
    }
    const QString target = plans.isEmpty() ? QString() : sink->name;
    const auto matches = [&](const ModuleSet &set) {
        if (set.size() != plans.size() || m_outTarget != target)
            return false;
        for (int i = 0; i < plans.size(); ++i)
            if (!set[i]->module || set[i]->graph.signature() != plans[i].graph.signature())
                return false;
        return true;
    };
    if (plans.isEmpty()) {
        safeDelete(std::exchange(m_outNext, {}));
        safeDelete(std::exchange(m_out, {}));
        m_outTarget.clear();
        return;
    }
    if (!m_outNext.isEmpty() && !matches(m_outNext))
        safeDelete(std::exchange(m_outNext, {}));
    if (m_outNext.isEmpty() && matches(m_out)) {
        for (int i = 0; i < plans.size(); ++i)
            pushControls(m_out[i], plans[i].graph);
        return;
    }
    if (m_outNext.isEmpty()) {
        if (plans[0].graph.signature() == m_failedOut)
            return;
        ++m_generation;
        // `main` first: the other two play into it.
        for (const Plan &p : plans) {
            Module *m = load(p.role, p.graph, {}, p.role == u"main" ? target : QStringLiteral("pawdio.main.%1").arg(m_generation));
            if (!m) {
                m_failedOut = plans[0].graph.signature();
                m_error = "PipeWire rejected the processing chain, so audio is playing without it.";
                qDeleteAll(std::exchange(m_outNext, {}));
                return;
            }
            m_outNext.append(m);
        }
        m_outTarget = target;
        m_pendingTimeout.start();
    } else {
        for (int i = 0; i < plans.size(); ++i)
            pushControls(m_outNext[i], plans[i].graph);
    }
    // Swap once every new sink is visible.
    for (Module *m : std::as_const(m_outNext)) {
        Obj *o = nodeByName(m->sinkName);
        if (!o || !o->ready || !nodeByName(m->sinkName + ".out"))
            return;
        m_ourSerials.insert(o->serial);
    }
    safeDelete(std::exchange(m_out, std::exchange(m_outNext, {})));
    m_error.clear();
    m_failedOut.clear();
    if (m_micNext.isEmpty())
        m_pendingTimeout.stop();
}

void Engine::resolveInput()
{
    const QJsonObject inputs = m_config["inputs"].toObject();
    Obj *src = nodeByName(m_defaultSource);
    const QJsonObject cfg = src ? inputs[src->name].toObject() : QJsonObject();
    const bool want = src && src->ready && !isOurs(src) && src->cls.startsWith(u"Audio/Source") && cfg["enabled"].toBool(true) && hasEnabledEffect(cfg);

    // Speech monitoring is a plain loopback, off unless asked for in this session.
    const QString monitorArgs = m_monitor && src
        ? QStringLiteral("{ node.description = \"Pawdio microphone monitor\" capture.props = { node.name = pawdio.monitor.in target.object = \"%1\" node.passive = true } playback.props = { node.name = pawdio.monitor.out media.role = Communication node.dont-reconnect = false } }").arg(src->name)
        : QString();
    if (monitorArgs != m_loopbackArgs) {
        if (m_loopback)
            pw_impl_module_destroy(std::exchange(m_loopback, nullptr));
        m_loopbackArgs = monitorArgs;
        if (!monitorArgs.isEmpty())
            m_loopback = pw_context_load_module(m_context, "libpipewire-module-loopback", monitorArgs.toUtf8().constData(), nullptr);
    }

    if (!want) {
        safeDelete(std::exchange(m_micNext, {}));
        safeDelete(std::exchange(m_mic, {}));
        m_micTarget.clear();
        return;
    }
    const dsp::Graph g = dsp::buildMic(cfg, src->positions.isEmpty() ? QStringList{"MONO"} : src->positions, m_caps);
    const QString sig = g.signature();
    const auto matches = [&](const ModuleSet &s) { return s.size() == 1 && s[0]->module && m_micTarget == src->name && s[0]->graph.signature() == sig; };
    if (!m_micNext.isEmpty() && !matches(m_micNext))
        safeDelete(std::exchange(m_micNext, {}));
    if (m_micNext.isEmpty() && matches(m_mic)) {
        pushControls(m_mic[0], g);
        return;
    }
    if (m_micNext.isEmpty()) {
        if (sig == m_failedMic)
            return;
        ++m_generation;
        Module *m = load("mic", g, src->name, {});
        if (!m) {
            m_failedMic = sig;
            m_error = "PipeWire rejected the microphone chain, so the microphone is unprocessed.";
            return;
        }
        m_micNext.append(m);
        m_micTarget = src->name;
        m_pendingTimeout.start();
    }
    Obj *o = nodeByName(m_micNext[0]->sinkName);
    if (!o || !o->ready || !nodeByName(m_micNext[0]->sinkName + ".in"))
        return;
    m_ourSerials.insert(o->serial);
    safeDelete(std::exchange(m_mic, std::exchange(m_micNext, {})));
    m_failedMic.clear();
    if (m_outNext.isEmpty())
        m_pendingTimeout.stop();
}

void Engine::resolveCombine()
{
    const QJsonObject c = m_config["combine"].toObject();
    const QJsonArray devices = c["devices"].toArray();
    QString args;
    if (c["enabled"].toBool() && devices.size() > 1) {
        QString rules;
        for (const auto &d : devices) {
            QString name = d.toString();
            name.remove(u'"').remove(u'\\');
            rules += "{ matches = [ { media.class = \"Audio/Sink\" node.name = \"" + name + "\" } ] actions = { create-stream = { } } } ";
        }
        args = "{ combine.mode = sink node.name = pawdio_everywhere node.description = \"Several outputs at once\" combine.latency-compensate = true "
               "combine.props = { audio.position = [ FL FR ] node.virtual = true } stream.props = { } stream.rules = [ " + rules + "] }";
    }
    if (args == m_combineArgs)
        return;
    if (m_combine)
        pw_impl_module_destroy(std::exchange(m_combine, nullptr));
    m_combineArgs = args;
    if (!args.isEmpty())
        m_combine = pw_context_load_module(m_context, "libpipewire-module-combine-stream", args.toUtf8().constData(), nullptr);
}

void Engine::setTarget(uint32_t node, quint64 serial)
{
    if (m_streamTarget.value(node) == serial)
        return;
    m_ourTarget[node] = serial;
    m_streamTarget[node] = serial;
    pw_metadata_set_property(m_metadata, node, "target.object", "Spa:Id", QByteArray::number(serial).constData());
}

void Engine::clearTarget(uint32_t node)
{
    m_ourTarget.remove(node);
    m_streamTarget.remove(node);
    pw_metadata_set_property(m_metadata, node, "target.object", nullptr, nullptr);
}

void Engine::route()
{
    const QJsonObject apps = m_config["apps"].toObject();
    const auto serialOf = [&](const ModuleSet &set, const char *role) -> quint64 {
        for (Module *m : set)
            if (m->role == QLatin1String(role) && m->module)
                if (Obj *o = nodeByName(m->sinkName))
                    return o->serial;
        return 0;
    };
    const quint64 mainSink = serialOf(m_out, "main"), stereo = serialOf(m_out, "stereo"), surround = serialOf(m_out, "surround"), mic = serialOf(m_mic, "mic");
    const Obj *device = nodeByName(m_outTarget), *source = nodeByName(m_micTarget);
    QSet<quint64> serials;
    for (const Obj *o : std::as_const(m_nodes))
        serials.insert(o->serial);

    for (Obj *o : std::as_const(m_nodes)) {
        const bool playback = o->cls == u"Stream/Output/Audio", capture = o->cls == u"Stream/Input/Audio";
        if ((!playback && !capture) || isOurs(o) || !o->ready)
            continue;
        const quint64 now = m_streamTarget.value(o->id);
        // Ours, or left over from an engine that crashed: nothing with that serial exists.
        const bool dangling = now && (m_ourSerials.contains(now) || !serials.contains(now));
        // Respect an explicit choice of another device, whoever made it.
        const Obj *home = playback ? device : source;
        if (now && !dangling && !(home && now == home->serial))
            continue;
        // Never touch other processors' own streams, or programs that opted out of being moved.
        if (o->props.contains("node.link-group") || o->props["node.dont-reconnect"].toString() == u"true" || o->props["node.dont-move"].toString() == u"true"
            || o->props["node.exclusive"].toString() == u"true" || o->props.contains("node.target")
            || (!o->props["target.object"].toString().isEmpty() && !(home && (o->props["target.object"].toString() == home->name || o->props["target.object"].toString() == QString::number(home->serial))))
            || o->props["stream.monitor"].toString() == u"true" || o->props["stream.capture.sink"].toString() == u"true")
            continue;

        quint64 want = 0;
        if (!m_bypass) {
            QVariantMap id = m_clients.value(o->props["client.id"].toUInt());
            for (auto it = o->props.begin(); it != o->props.end(); ++it)
                id[it.key()] = it.value();
            const QString mode = apps[identifyApp(id).key].toString();
            if (mode == u"direct")
                want = 0;
            else if (capture)
                want = mic;
            else if (mainSink && o->channels == 0)
                continue; // format not known yet; decide when it arrives
            else if (stereo && o->channels <= 2 && mode != u"noupmix")
                want = stereo;
            else if (surround && o->channels > 2)
                want = surround;
            else
                want = mainSink;
        }
        if (want)
            setTarget(o->id, want);
        else if (dangling)
            clearTarget(o->id);
    }
}

// ---------------------------------------------------------------- D-Bus

void Engine::Apply(const QString &json)
{
    const QJsonDocument d = QJsonDocument::fromJson(json.toUtf8());
    if (!d.isObject())
        return;
    if (d.object() == m_config)
        return;
    m_config = d.object();
    m_failedOut.clear();
    m_failedMic.clear();
    m_error.clear();
    m_saveTimer.start();
    schedule();
}

void Engine::SetBypass(bool on)
{
    if (m_bypass == on)
        return;
    m_bypass = on;
    m_saveTimer.start();
    schedule();
    publish();
}

void Engine::SetMonitor(bool on)
{
    m_monitor = on;
    schedule();
}

QString Engine::Status() const
{
    QJsonArray roles;
    double latency = 0;
    for (const Module *m : m_out) {
        roles.append(m->role);
        latency += m->graph.latencyMs;
    }
    const Obj *sink = nodeByName(m_defaultSink);
    const QJsonObject s{
        {"connected", m_core != nullptr}, {"bypass", m_bypass}, {"active", !m_out.isEmpty()}, {"device", m_outTarget}, {"stages", roles},
        {"micActive", !m_mic.isEmpty()}, {"monitor", m_monitor && m_loopback}, {"latencyMs", latency}, {"error", m_error},
        {"skipped", QJsonArray::fromStringList(m_skipped)}, {"defaultSink", m_defaultSink}, {"positions", QJsonArray::fromStringList(sink ? sink->positions : QStringList())},
        {"lsp", m_caps.lsp}, {"calf", m_caps.calf}, {"rnnoise", m_caps.rnnoise}};
    return QString::fromUtf8(QJsonDocument(s).toJson(QJsonDocument::Compact));
}

void Engine::publish()
{
    const QString s = Status();
    if (s != m_lastStatus) {
        m_lastStatus = s;
        Q_EMIT StatusChanged(s);
    }
}

void Engine::Quit() { QCoreApplication::quit(); }
