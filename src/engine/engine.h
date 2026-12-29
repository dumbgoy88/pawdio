// Hosts PipeWire filter chains and steers streams through them.
//
// The real device always stays the default output. The engine only points individual streams
// at its own sinks. If it exits or crashes, those sinks vanish and WirePlumber links every
// stream straight back to the device.
#pragma once
#include "dsp/graph.h"
#include <QElapsedTimer>
#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QSocketNotifier>
#include <QTimer>
#include <pipewire/extensions/metadata.h>
#include <pipewire/impl.h>
#include <pipewire/pipewire.h>

class Engine : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.pawdio.Engine")
public:
    explicit Engine(QObject *parent = nullptr);
    ~Engine() override;
    bool start();

public Q_SLOTS:
    // {"outputs": {sink: output}, "inputs": {source: input}, "apps": {key: "direct"|"noupmix"}, "combine": {...}}
    Q_SCRIPTABLE void Apply(const QString &json);
    Q_SCRIPTABLE void SetBypass(bool on);
    Q_SCRIPTABLE void SetMonitor(bool on); // hear the microphone; never persisted
    Q_SCRIPTABLE QString Status() const;
    Q_SCRIPTABLE void Quit();
Q_SIGNALS:
    Q_SCRIPTABLE void StatusChanged(const QString &json);

public:
    struct Obj { // a node we follow
        Engine *engine;
        uint32_t id;
        QString name, cls;
        quint64 serial = 0;
        QVariantMap props;
        QStringList positions;
        int channels = 0;
        bool ready = false;
        pw_node_state state = PW_NODE_STATE_CREATING;
        pw_proxy *proxy = nullptr;
        spa_hook proxyHook{}, nodeHook{};
    };
    struct Module {
        Engine *engine;
        QString role;       // main, stereo, surround, mic
        QString sinkName;   // name of the node applications connect to
        dsp::Graph graph;
        pw_impl_module *module = nullptr;
        spa_hook hook{};
        ~Module();
    };
    using ModuleSet = QVector<Module *>;

    void onGlobal(uint32_t id, const char *type, const spa_dict *props);
    void onGlobalRemove(uint32_t id);
    void onNodeInfo(Obj *o, const pw_node_info *info);
    void onNodeParam(Obj *o, uint32_t id, const spa_pod *param);
    int onMetadata(uint32_t subject, const char *key, const char *value);
    void onCoreDone(int seq);
    void onCoreError(uint32_t id, int res, const char *message);

private:
    bool connectCore();
    void disconnectCore();
    void schedule() { if (!m_resolve.isActive()) m_resolve.start(); }
    void resolve();
    void resolveOutput();
    void resolveInput();
    void resolveCombine();
    void route();
    Obj *nodeByName(const QString &name) const;
    bool isOurs(const Obj *o) const;
    bool isStuck(const ModuleSet &set) const;
    void checkStuck();
    Module *load(const QString &role, const dsp::Graph &g, const QString &capture, const QString &playback);
    void pushControls(Module *m, const dsp::Graph &g);
    // Brings `set` in line with `plans`; true when new nodes are still appearing.
    void setTarget(uint32_t node, quint64 serial);
    void clearTarget(uint32_t node);
    void publish();
    void save() const;
    void safeDelete(ModuleSet set);
    static QString configPath();

    QJsonObject m_config;
    dsp::Caps m_caps;
    bool m_bypass = false, m_monitor = false;
    QString m_error, m_lastStatus;
    QStringList m_skipped;

    pw_main_loop *m_loop = nullptr;
    pw_context *m_context = nullptr;
    pw_core *m_core = nullptr;
    pw_registry *m_registry = nullptr;
    pw_metadata *m_metadata = nullptr;
    int m_syncSeq = -1, m_syncRounds = 0;
    bool m_synced = false; // the first registry listing is complete
    uint32_t m_metadataId = SPA_ID_INVALID;
    spa_hook m_coreHook{}, m_registryHook{}, m_metadataHook{};
    QSocketNotifier *m_notifier = nullptr;
    QTimer m_resolve, m_reconnect, m_pendingTimeout, m_saveTimer, m_stuck;

    QHash<uint32_t, Obj *> m_nodes;
    QHash<uint32_t, QVariantMap> m_clients;
    QString m_defaultSink, m_defaultSource;
    QHash<uint32_t, quint64> m_streamTarget; // target.object seen in metadata
    QHash<uint32_t, quint64> m_ourTarget;    // targets we set
    QSet<quint64> m_ourSerials;              // every sink we ever created this session

    // Active and incoming generation: a new chain is running before the old one goes away.
    ModuleSet m_out, m_outNext, m_mic, m_micNext;
    QString m_outTarget, m_micTarget, m_failedOut, m_failedMic;
    pw_impl_module *m_combine = nullptr, *m_loopback = nullptr;
    QString m_combineArgs, m_loopbackArgs;
    int m_generation = 0;
};
