#include "processing.h"
#include "dsp/eq.h"
#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusServiceWatcher>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QProcess>
#include <QUrl>
#include <sndfile.h>

static const QString SERVICE = "org.pawdio.Engine";

// ---------------------------------------------------------------- chain model

ChainModel::ChainModel(Processing *p, bool mic) : QAbstractListModel(p), m_proc(p), m_mic(mic) {}

QHash<int, QByteArray> ChainModel::roleNames() const
{
    return {{Type, "type"}, {Name, "name"}, {Blurb, "blurb"}, {Enabled, "on"}, {Params, "params"}, {Specs, "specs"}, {Available, "available"}, {Needs, "needs"}};
}
static bool usable(const dsp::EffectSpec &e, const dsp::Caps &c) { return e.needs.isEmpty() || (e.needs == u"lsp" && c.lsp) || (e.needs == u"calf" && c.calf) || (e.needs == u"rnnoise" && c.rnnoise); }
static QString packageFor(const QString &needs) { return needs == u"lsp" ? "lsp-plugins-lv2" : needs == u"calf" ? "calf" : needs == u"rnnoise" ? "rnnoise" : QString(); }

QVariant ChainModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid() || i.row() >= m_chain.size())
        return {};
    const QJsonObject fx = m_chain[i.row()].toObject();
    const dsp::EffectSpec *spec = dsp::effect(fx["type"].toString());
    switch (role) {
    case Type: return fx["type"].toString();
    case Name: return spec ? spec->name : fx["type"].toString();
    case Blurb: return spec ? spec->blurb : "This version of Pawdio does not know this effect.";
    case Enabled: return fx["enabled"].toBool(true);
    case Params: return params(i.row());
    case Available: return spec && usable(*spec, m_proc->caps());
    case Needs: return spec ? packageFor(spec->needs) : QString();
    case Specs: {
        QVariantList l;
        if (spec)
            for (const auto &s : spec->params)
                l << QVariantMap{{"key", s.key}, {"name", s.name}, {"suffix", s.suffix}, {"min", s.min}, {"max", s.max}, {"def", s.def}, {"decimals", s.decimals}, {"log", s.log}, {"options", s.options}};
        return l;
    }
    }
    return {};
}
QVariantMap ChainModel::params(int row) const
{
    if (row < 0 || row >= m_chain.size())
        return {};
    const QJsonObject fx = m_chain[row].toObject();
    QVariantMap p = dsp::defaultParams(fx["type"].toString()).toVariantMap();
    const QVariantMap own = fx["params"].toObject().toVariantMap();
    for (auto it = own.begin(); it != own.end(); ++it)
        p[it.key()] = it.value();
    return p;
}
void ChainModel::sync(const QJsonArray &chain)
{
    if (chain == m_chain)
        return;
    bool same = chain.size() == m_chain.size();
    for (int i = 0; same && i < chain.size(); ++i)
        same = chain[i].toObject()["type"] == m_chain[i].toObject()["type"];
    if (same) { // same effects in the same order: only values moved
        const QJsonArray old = std::exchange(m_chain, chain);
        for (int i = 0; i < chain.size(); ++i)
            if (old[i] != chain[i])
                Q_EMIT dataChanged(index(i), index(i), {Enabled, Params});
    } else {
        beginResetModel();
        m_chain = chain;
        endResetModel();
    }
    Q_EMIT changed();
}
void ChainModel::commit(const QString &what)
{
    QJsonObject c = m_mic ? m_proc->inputConfig() : m_proc->outputConfig();
    c["chain"] = m_chain;
    m_mic ? m_proc->setInputConfig(c, what) : m_proc->setOutputConfig(c, what);
    Q_EMIT m_proc->edited();
    Q_EMIT changed();
}
void ChainModel::add(const QString &type)
{
    if (!dsp::effect(type))
        return;
    // Limiters belong at the end, equalizers before dynamics; other effects go last but
    // stay in front of a limiter.
    int row = m_chain.size();
    if (type != u"limiter")
        while (row > 0 && m_chain[row - 1].toObject()["type"].toString() == u"limiter")
            --row;
    beginInsertRows({}, row, row);
    m_chain.insert(row, dsp::makeEffect(type));
    endInsertRows();
    commit("Add effect");
}
void ChainModel::removeAt(int row)
{
    if (row < 0 || row >= m_chain.size())
        return;
    beginRemoveRows({}, row, row);
    m_chain.removeAt(row);
    endRemoveRows();
    commit("Remove effect");
}
void ChainModel::moveRow(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_chain.size() || to >= m_chain.size())
        return;
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    const QJsonValue v = m_chain.takeAt(from);
    m_chain.insert(to, v);
    endMoveRows();
    commit("Reorder effects");
}
void ChainModel::setEnabled(int row, bool on)
{
    if (row < 0 || row >= m_chain.size())
        return;
    QJsonObject fx = m_chain[row].toObject();
    fx["enabled"] = on;
    m_chain[row] = fx;
    Q_EMIT dataChanged(index(row), index(row), {Enabled});
    commit(on ? "Turn effect on" : "Turn effect off");
}
void ChainModel::setParam(int row, const QString &key, const QVariant &value)
{
    if (row < 0 || row >= m_chain.size())
        return;
    QJsonObject fx = m_chain[row].toObject(), p = fx["params"].toObject();
    p[key] = QJsonValue::fromVariant(value);
    fx["params"] = p;
    m_chain[row] = fx;
    Q_EMIT dataChanged(index(row), index(row), {Params});
    commit("Change " + data(index(row), Name).toString().toLower());
}
void ChainModel::resetRow(int row)
{
    if (row < 0 || row >= m_chain.size())
        return;
    QJsonObject fx = m_chain[row].toObject();
    fx["params"] = dsp::defaultParams(fx["type"].toString());
    m_chain[row] = fx;
    Q_EMIT dataChanged(index(row), index(row), {Params});
    commit("Reset effect");
}
QVariantList ChainModel::available() const
{
    QVariantList l;
    for (const auto &e : dsp::effects())
        if (m_mic ? e.mic : e.speaker) {
            const bool ok = usable(e, m_proc->caps());
            l << QVariantMap{{"text", ok ? e.name : e.name + " (needs " + packageFor(e.needs) + ")"}, {"value", e.type}, {"enabled", ok}, {"blurb", e.blurb}};
        }
    return l;
}
int ChainModel::find(const QString &type) const
{
    for (int i = 0; i < m_chain.size(); ++i)
        if (m_chain[i].toObject()["type"].toString() == type)
            return i;
    return -1;
}
int ChainModel::ensure(const QString &type)
{
    if (find(type) < 0)
        add(type);
    return find(type);
}

// ---------------------------------------------------------------- processing

Processing::Processing(Store *store, AudioBackend *backend, QObject *parent)
    : QObject(parent), m_store(store), m_backend(backend), m_caps(dsp::Caps::detect()), m_chain(this, false), m_mic(this, true)
{
    m_push.setSingleShot(true);
    m_push.setInterval(15); // a slider drag becomes at most ~60 updates a second
    connect(&m_push, &QTimer::timeout, this, &Processing::push);
    connect(store, &Store::changed, this, [this](const QString &s) { if (s == u"processing") reload(); });
    connect(backend, &AudioBackend::defaultsChanged, this, &Processing::reload);
    connect(backend, &AudioBackend::devicesChanged, this, &Processing::configChanged);
    connect(backend, &AudioBackend::appRulesChanged, &m_push, qOverload<>(&QTimer::start));

    auto bus = QDBusConnection::sessionBus();
    bus.connect(SERVICE, "/Engine", SERVICE, "StatusChanged", this, SLOT(onStatus(QString)));
    auto *w = new QDBusServiceWatcher(SERVICE, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(w, &QDBusServiceWatcher::serviceRegistered, this, [this] { QTimer::singleShot(50, this, &Processing::push); });
    connect(w, &QDBusServiceWatcher::serviceUnregistered, this, [this] {
        const bool bypass = m_status["bypass"].toBool();
        m_status = {{"bypass", bypass}};
        Q_EMIT statusChanged();
        if (needsEngine())
            QTimer::singleShot(500, this, &Processing::ensureEngine);
    });
    reload();
}

QString Processing::error() const
{
    if (m_starts > 3)
        return "The audio engine keeps stopping. Sound is playing without processing.";
    return m_status["error"].toString();
}
bool Processing::needsEngine() const
{
    const QJsonObject p = m_store->section("processing");
    const auto busy = [](const QJsonObject &group) {
        for (const auto &v : group) {
            const QJsonObject o = v.toObject();
            if (!dsp::speakersAreDefault(o) || o["upmix"].toObject()["mode"].toString("off") != u"off" || o["downmix"].toObject()["enabled"].toBool())
                return true;
            for (const auto &fx : o["chain"].toArray())
                if (fx.toObject()["enabled"].toBool(true))
                    return true;
        }
        return false;
    };
    return busy(p["outputs"].toObject()) || busy(p["inputs"].toObject()) || p["combine"].toObject()["enabled"].toBool() || monitor();
}
void Processing::call(const QString &method, const QVariantList &args)
{
    auto m = QDBusMessage::createMethodCall(SERVICE, "/Engine", SERVICE, method);
    m.setAutoStartService(false);
    m.setArguments(args);
    QDBusConnection::sessionBus().asyncCall(m, 2000);
}
void Processing::ensureEngine()
{
    if (QDBusConnection::sessionBus().interface()->isServiceRegistered(SERVICE))
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    m_starts = now - m_lastStart < 10000 ? m_starts + 1 : 1;
    m_lastStart = now;
    if (m_starts > 3) { // do not fight a crash loop: unprocessed sound is better
        Q_EMIT statusChanged();
        return;
    }
    // Installed: let systemd own it, so it outlives this process. From a build tree: detach.
    const QString local = QCoreApplication::applicationDirPath() + "/pawdio-engine";
    const bool unit = !qEnvironmentVariableIsSet("PAWDIO_SANDBOX") && QCoreApplication::applicationDirPath() == u"/usr/bin";
    if (!unit || QProcess::execute("systemctl", {"--user", "start", "pawdio-engine.service"}) != 0)
    {
        QProcess p;
        p.setProgram(QFileInfo::exists(local) ? local : "pawdio-engine");
        // It outlives us, so it must not hold on to our terminal or a pipe we were started with.
        p.setStandardInputFile(QProcess::nullDevice());
        p.setStandardOutputFile(QProcess::nullDevice());
        p.setStandardErrorFile(QProcess::nullDevice());
        p.startDetached();
    }
}
void Processing::push()
{
    if (!QDBusConnection::sessionBus().interface()->isServiceRegistered(SERVICE)) {
        if (needsEngine())
            ensureEngine(); // registering triggers another push
        return;
    }
    QJsonObject cfg = m_store->section("processing"), apps;
    const QJsonObject rules = m_store->section("apps");
    for (auto it = rules.begin(); it != rules.end(); ++it)
        if (const QString m = it->toObject()["processing"].toString(); !m.isEmpty())
            apps[it.key()] = m;
    const QJsonObject aliases = m_store->section("aliases");
    for (auto it = aliases.begin(); it != aliases.end(); ++it)
        if (apps.contains(it->toString()))
            apps[it.key()] = apps[it->toString()];
    cfg["apps"] = apps;
    call("Apply", {QString::fromUtf8(QJsonDocument(cfg).toJson(QJsonDocument::Compact))});
    auto m = QDBusMessage::createMethodCall(SERVICE, "/Engine", SERVICE, "Status");
    m.setAutoStartService(false);
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m, 2000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, w] {
        if (const auto a = w->reply().arguments(); !w->isError() && !a.isEmpty())
            onStatus(a[0].toString());
        w->deleteLater();
    });
}
void Processing::onStatus(const QString &json)
{
    const QJsonObject s = QJsonDocument::fromJson(json.toUtf8()).object();
    if (s != m_status) {
        m_status = s;
        Q_EMIT statusChanged();
    }
}
void Processing::restartEngine()
{
    m_starts = 0;
    call("Quit");
}
void Processing::setBypass(bool on)
{
    if (on == bypass())
        return;
    m_status["bypass"] = on;
    call("SetBypass", {on});
    Q_EMIT statusChanged();
}
void Processing::setMonitor(bool on)
{
    m_status["monitor"] = on;
    if (on)
        ensureEngine();
    QTimer::singleShot(on ? 400 : 0, this, [this, on] { call("SetMonitor", {on}); });
    Q_EMIT statusChanged();
}

QJsonObject Processing::outputConfig(const QString &sink) const
{
    const QString s = sink.isEmpty() && m_backend->output() ? m_backend->output()->name() : sink;
    return m_store->section("processing")["outputs"].toObject()[s].toObject();
}
QJsonObject Processing::inputConfig(const QString &source) const
{
    const QString s = source.isEmpty() && m_backend->input() ? m_backend->input()->name() : source;
    return m_store->section("processing")["inputs"].toObject()[s].toObject();
}
static void writeDevice(Store *st, const char *group, const QString &device, const QJsonObject &o, const QString &what)
{
    if (device.isEmpty())
        return;
    QJsonObject p = st->section("processing"), g = p[QLatin1String(group)].toObject();
    g[device] = o;
    p[QLatin1String(group)] = g;
    st->write("processing", p, what);
}
void Processing::setOutputConfig(const QJsonObject &o, const QString &what, const QString &sink)
{
    writeDevice(m_store, "outputs", sink.isEmpty() && m_backend->output() ? m_backend->output()->name() : sink, o, what);
}
void Processing::setInputConfig(const QJsonObject &o, const QString &what, const QString &source)
{
    writeDevice(m_store, "inputs", source.isEmpty() && m_backend->input() ? m_backend->input()->name() : source, o, what);
}
void Processing::reload()
{
    m_chain.sync(outputConfig()["chain"].toArray());
    m_mic.sync(inputConfig()["chain"].toArray());
    m_push.start();
    Q_EMIT configChanged();
}

QString Processing::upmixMode() const { return outputConfig()["upmix"].toObject()["mode"].toString("off"); }
void Processing::setUpmixMode(const QString &mode)
{
    if (mode == upmixMode() || !dsp::upmixModes().contains(mode))
        return;
    QJsonObject o = outputConfig(), kept = o["upmixKept"].toObject();
    // Remember the adjustments made to each mode.
    if (const QJsonObject now = o["upmix"].toObject(); !now.isEmpty())
        kept[now["mode"].toString()] = now;
    o["upmix"] = kept.contains(mode) ? kept[mode].toObject() : dsp::upmixPreset(mode);
    o["upmixKept"] = kept;
    setOutputConfig(o, "Change surround mode");
    Q_EMIT edited();
}
QVariantMap Processing::upmix() const
{
    QVariantMap m = dsp::upmixPreset(upmixMode()).toVariantMap();
    const QVariantMap own = outputConfig()["upmix"].toObject().toVariantMap();
    for (auto it = own.begin(); it != own.end(); ++it)
        m[it.key()] = it.value();
    return m;
}
bool Processing::upmixModified() const { return QJsonObject::fromVariantMap(upmix()) != dsp::upmixPreset(upmixMode()); }
QVariantMap Processing::matrix() const
{
    QVariantMap out;
    if (!m_backend->output())
        return out;
    const auto m = dsp::upmixMatrix(QJsonObject::fromVariantMap(upmix()), m_backend->output()->channels());
    for (auto it = m.begin(); it != m.end(); ++it)
        out[it.key()] = QVariantList{it->first, it->second};
    return out;
}
void Processing::setUpmixParam(const QString &key, const QVariant &v)
{
    QJsonObject o = outputConfig(), u = QJsonObject::fromVariantMap(upmix());
    u[key] = QJsonValue::fromVariant(v);
    o["upmix"] = u;
    setOutputConfig(o, "Adjust surround");
    Q_EMIT edited();
}
void Processing::setMatrixCell(const QString &c, int side, double v)
{
    QJsonObject u = QJsonObject::fromVariantMap(upmix()), m = u["matrix"].toObject();
    QJsonArray row = m[c].toArray();
    while (row.size() < 2)
        row.append(0);
    row[side ? 1 : 0] = v;
    m[c] = row;
    setUpmixParam("matrix", m.toVariantMap());
}
void Processing::resetUpmix()
{
    QJsonObject o = outputConfig();
    o["upmix"] = dsp::upmixPreset(upmixMode());
    setOutputConfig(o, "Reset surround mode");
    Q_EMIT edited();
}
QVariantMap Processing::downmix() const
{
    QVariantMap m{{"enabled", false}, {"center", -3.0}, {"surround", -3.0}, {"lfe", -90.0}, {"normalize", true}, {"mono", false}};
    const QVariantMap own = outputConfig()["downmix"].toObject().toVariantMap();
    for (auto it = own.begin(); it != own.end(); ++it)
        m[it.key()] = it.value();
    return m;
}
void Processing::setDownmixParam(const QString &key, const QVariant &v)
{
    QJsonObject o = outputConfig(), d = QJsonObject::fromVariantMap(downmix());
    d[key] = QJsonValue::fromVariant(v);
    o["downmix"] = d;
    setOutputConfig(o, "Adjust downmix");
    Q_EMIT edited();
}
void Processing::setSpeaker(const QString &c, const QString &key, const QVariant &v)
{
    QJsonObject o = outputConfig(), sp = o["speakers"].toObject(), s = sp[c].toObject();
    s[key] = QJsonValue::fromVariant(v);
    sp[c] = s;
    o["speakers"] = sp;
    setOutputConfig(o, "Adjust speaker");
}
void Processing::swapSpeakers(const QString &a, const QString &b)
{
    QJsonObject o = outputConfig(), sp = o["speakers"].toObject(), x = sp[a].toObject(), y = sp[b].toObject();
    const QString sa = x["source"].toString(a), sb = y["source"].toString(b);
    x["source"] = sb;
    y["source"] = sa;
    sp[a] = x;
    sp[b] = y;
    o["speakers"] = sp;
    setOutputConfig(o, "Swap speakers");
}
void Processing::resetSpeakers()
{
    QJsonObject o = outputConfig();
    for (const char *k : {"speakers", "bassRedirect", "bassCrossover"})
        o.remove(QLatin1String(k));
    setOutputConfig(o, "Reset speakers");
}
void Processing::setProtect(bool p)
{
    QJsonObject o = outputConfig();
    o["protect"] = p;
    setOutputConfig(o, "Change output protection");
}
void Processing::setBass(bool on, double f)
{
    QJsonObject o = outputConfig();
    o["bassRedirect"] = on;
    o["bassCrossover"] = f;
    setOutputConfig(o, "Adjust bass redirection");
}
QStringList Processing::combine() const
{
    QStringList l;
    for (const auto &v : m_store->section("processing")["combine"].toObject()["devices"].toArray())
        l << v.toString();
    return l;
}
void Processing::setCombine(const QStringList &d)
{
    QJsonObject p = m_store->section("processing");
    p["combine"] = QJsonObject{{"enabled", d.size() > 1}, {"devices", QJsonArray::fromStringList(d)}};
    m_store->write("processing", p, "Change combined output");
}

QVariantList Processing::response(const QVariantMap &eq, const QString &side, int points) const
{
    const QJsonArray bands = QJsonArray::fromVariantList(eq["bands"].toList());
    QVariantList l;
    for (int i = 0; i < points; ++i)
        l << dsp::eqResponse(bands, 20 * std::pow(1000.0, double(i) / (points - 1)), side) + eq["preamp"].toDouble();
    return l;
}
double Processing::suggestedPreamp(const QVariantMap &eq) const { return dsp::suggestedPreamp(QJsonArray::fromVariantList(eq["bands"].toList())); }
QVariantList Processing::graphicBands(int n) const { return dsp::graphicBands(n).toVariantList(); }

QVariantMap Processing::importEq(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly))
        return {{"ok", false}, {"message", "The file could not be opened: " + f.errorString()}};
    const dsp::ImportResult r = dsp::importPreset(f.read(5 * 1024 * 1024));
    if (!r.ok())
        return {{"ok", false}, {"message", r.error}};
    QJsonObject o = outputConfig();
    QJsonArray chain = o["chain"].toArray();
    if (!r.params["bands"].toArray().isEmpty()) {
        QJsonObject eq = dsp::makeEffect("eq");
        eq["params"] = r.params;
        const int row = m_chain.find("eq");
        row >= 0 ? (void)(chain[row] = eq) : chain.prepend(eq);
    }
    for (const auto &fx : r.extra)
        chain.append(fx);
    o["chain"] = chain;
    setOutputConfig(o, "Import equalizer preset");
    Q_EMIT edited();
    const QString head = QStringLiteral("Imported %1 filters from %2.").arg(r.params["bands"].toArray().size()).arg(QFileInfo(f).fileName());
    return {{"ok", true}, {"message", (QStringList(head) + r.warnings).join(u'\n')}};
}
QString Processing::exportEq(const QVariantMap &eq, const QUrl &file) const
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly))
        return "The file could not be written: " + f.errorString();
    f.write(dsp::exportApo(QJsonObject::fromVariantMap(eq)));
    return {};
}
QVariantMap Processing::inspectImpulse(const QUrl &file) const
{
    SF_INFO i{};
    const QString path = file.toLocalFile();
    SNDFILE *f = sf_open(QFile::encodeName(path).constData(), SFM_READ, &i);
    if (!f)
        return {{"ok", false}, {"text", "This is not a readable WAV or FLAC file."}};
    sf_close(f);
    const double secs = double(i.frames) / std::max(1, i.samplerate);
    if (!dsp::impulseUsable(path))
        return {{"ok", false}, {"text", "The impulse response is empty or longer than ten seconds."}};
    return {{"ok", true}, {"path", path}, {"text", QStringLiteral("%1 · %2 ch · %3 kHz · %4 s").arg(QFileInfo(path).fileName()).arg(i.channels).arg(i.samplerate / 1000.0).arg(secs, 0, 'f', 2)}};
}
void Processing::copyTo(const QString &sink)
{
    QJsonObject o = outputConfig(sink);
    o["chain"] = outputConfig()["chain"];
    setOutputConfig(o, "Copy effects to another output", sink);
}
void Processing::flat()
{
    QJsonObject o = outputConfig();
    for (const char *k : {"chain", "upmix", "downmix", "speakers", "bassRedirect"})
        o.remove(QLatin1String(k));
    setOutputConfig(o, "Reset to flat audio");
    Q_EMIT edited();
}

static QJsonObject eqFrom(std::initializer_list<double> gains)
{
    QJsonArray b = dsp::graphicBands(10);
    int i = 0;
    for (double g : gains) {
        QJsonObject o = b[i].toObject();
        o["gain"] = g;
        b[i++] = o;
    }
    return {{"bands", b}, {"preamp", dsp::suggestedPreamp(b)}};
}
QVariantList Processing::eqPresets() const
{
    static const QList<QPair<QString, QJsonObject>> builtin = {
        {"Flat", eqFrom({0, 0, 0, 0, 0, 0, 0, 0, 0, 0})}, {"Warm", eqFrom({3, 3, 2, 1, 0, 0, -1, -1.5, -2, -2.5})}, {"Bass lift", eqFrom({5, 4.5, 3, 1, 0, 0, 0, 0, 0, 0})},
        {"Bright", eqFrom({0, 0, 0, 0, 0, 0, 1, 2, 3.5, 4})}, {"Smile", eqFrom({4, 3, 1, -1, -2, -2, -1, 1, 3, 4})}, {"Speech", eqFrom({-8, -6, -3, 0, 1, 2, 3, 2, 0, -2})},
        {"Small speakers", eqFrom({-6, 0, 4, 3, 0, 0, 0, 1, 2, 2})}};
    QVariantList l;
    for (const auto &[n, eq] : builtin)
        l << QVariantMap{{"name", n}, {"eq", eq.toVariantMap()}, {"builtin", true}};
    const QJsonObject own = m_store->section("eqPresets");
    for (auto it = own.begin(); it != own.end(); ++it)
        l << QVariantMap{{"name", it.key()}, {"eq", it->toObject().toVariantMap()}, {"builtin", false}};
    return l;
}
void Processing::saveEqPreset(const QString &name, const QVariantMap &eq)
{
    if (name.trimmed().isEmpty())
        return;
    QJsonObject own = m_store->section("eqPresets");
    own[name.trimmed()] = QJsonObject{{"bands", QJsonArray::fromVariantList(eq["bands"].toList())}, {"preamp", eq["preamp"].toDouble()}};
    m_store->write("eqPresets", own);
    Q_EMIT configChanged();
}
void Processing::deleteEqPreset(const QString &name)
{
    QJsonObject own = m_store->section("eqPresets");
    own.remove(name);
    m_store->write("eqPresets", own);
    Q_EMIT configChanged();
}
