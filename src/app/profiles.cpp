#include "profiles.h"
#include "dsp/eq.h"
#include <QFile>
#include <QJsonDocument>
#include <QUrl>
#include <QUuid>

using namespace dsp;

static QJsonObject fx(const char *type, std::initializer_list<std::pair<const char *, double>> p = {})
{
    QJsonObject o = makeEffect(QLatin1String(type)), q = o["params"].toObject();
    for (const auto &[k, v] : p)
        q[QLatin1String(k)] = v;
    o["params"] = q;
    return o;
}
static QJsonObject eq(std::initializer_list<double> gains)
{
    QJsonArray b = graphicBands(10);
    int i = 0;
    for (double g : gains) {
        QJsonObject o = b[i].toObject();
        o["gain"] = g;
        b[i++] = o;
    }
    QJsonObject o = makeEffect("eq");
    o["params"] = QJsonObject{{"bands", b}, {"preamp", suggestedPreamp(b)}};
    return o;
}

QJsonArray Profiles::builtins()
{
    const auto p = [](const char *id, const char *name, const char *about, const char *upmix, const QJsonArray &chain, const QJsonArray &mic = {}) {
        QJsonObject data{{"upmix", upmixPreset(QLatin1String(upmix))}, {"chain", chain}}, parts;
        if (!mic.isEmpty()) {
            data["mic"] = mic;
            parts["mic"] = true;
        }
        return QJsonObject{{"id", id}, {"name", name}, {"about", about}, {"builtin", true}, {"parts", parts}, {"data", data}};
    };
    static const QJsonArray l{
        p("everyday", "Everyday", "Plain sound with peaks kept in check", "off", {fx("limiter")}),
        p("music", "Music", "Gentle warmth; fills surround speakers lightly", "music", {eq({1.5, 1.5, 1, 0, 0, 0, 0, 0.5, 1, 1})}),
        p("movies", "Movies", "Voices to the center speaker, ambience to the rear", "cinema", {fx("compressor", {{"threshold", -20}, {"ratio", 2}, {"makeup", 2}})}),
        p("gaming", "Gaming", "Quiet details a little louder, ambience around you", "surround", {fx("compressor", {{"threshold", -28}, {"ratio", 2.5}, {"attack", 5}, {"makeup", 4}})}),
        p("headphones", "Headphones", "Crossfeed, so hard-panned music is less tiring", "off", {fx("crossfeed")}),
        p("surround", "5.1 Surround", "Spreads stereo ambience to the rear speakers", "surround", {}),
        p("latenight", "Late Night", "Small dynamics, bass kept audible at low volume", "off",
          {fx("loudness", {{"amount", 12}}), fx("compressor", {{"threshold", -32}, {"ratio", 4}, {"attack", 5}, {"release", 250}, {"makeup", 6}})}),
        p("voicechat", "Voice Chat", "Clear speech, and a cleaned-up microphone", "off", {eq({-6, -4, -2, 0, 0, 1, 2, 1.5, 0, 0})},
          {fx("highpass", {{"freq", 80}}), fx("denoise"), fx("gate", {{"threshold", -50}}), fx("compressor", {{"threshold", -22}, {"ratio", 3}, {"makeup", 4}})}),
        p("unprocessed", "Unprocessed", "Nothing between applications and the device", "off", {}),
    };
    return l;
}

Profiles::Profiles(Store *store, AudioBackend *backend, Processing *processing, QObject *parent) : QObject(parent), m_store(store), m_backend(backend), m_proc(processing)
{
    m_evaluate.setSingleShot(true);
    m_evaluate.setInterval(300);
    connect(&m_evaluate, &QTimer::timeout, this, &Profiles::evaluate);
    for (auto s : {&AudioBackend::devicesChanged, &AudioBackend::defaultsChanged, &AudioBackend::streamsChanged, &AudioBackend::playingChanged, &AudioBackend::cardsChanged})
        connect(backend, s, &m_evaluate, qOverload<>(&QTimer::start));
    connect(store, &Store::changed, this, [this](const QString &s) {
        if (s == u"rules" || s == u"settings")
            m_evaluate.start();
        if (s == u"rules" || s == u"profiles" || s == u"processing")
            Q_EMIT changed();
    });
    connect(backend, &AudioBackend::defaultsChanged, this, &Profiles::changed);
}

QJsonArray Profiles::all() const
{
    const QJsonArray own = m_store->list("profiles");
    QJsonArray l;
    QStringList seen;
    for (const auto &b : builtins()) { // an edited built-in replaces the original
        QJsonValue use = b;
        for (const auto &o : own)
            if (o.toObject()["id"] == b.toObject()["id"])
                use = o;
        l.append(use);
        seen << b.toObject()["id"].toString();
    }
    for (const auto &o : own)
        if (!seen.contains(o.toObject()["id"].toString()))
            l.append(o);
    return l;
}
QJsonObject Profiles::find(const QString &id) const
{
    for (const auto &p : all())
        if (p.toObject()["id"].toString() == id)
            return p.toObject();
    return {};
}
QVariantList Profiles::list() const
{
    QVariantList l;
    for (const auto &v : all()) {
        const QJsonObject p = v.toObject();
        l << QVariantMap{{"text", p["name"].toString()}, {"value", p["id"].toString()}, {"builtin", p["builtin"].toBool()}, {"edited", p["edited"].toBool()}, {"about", p["about"].toString()}};
    }
    return l;
}
QString Profiles::current() const
{
    const QString id = m_proc->outputConfig()["profile"].toString();
    return find(id).isEmpty() ? QStringLiteral("unprocessed") : id;
}
QString Profiles::currentName() const { return find(current())["name"].toString(); }

static QJsonObject normal(const QJsonObject &o) // ignores bookkeeping when comparing
{
    QJsonObject u = o["upmix"].toObject();
    if (u.isEmpty())
        u = upmixPreset("off");
    QJsonObject d = o["downmix"].toObject();
    if (!d["enabled"].toBool())
        d = {};
    return {{"upmix", u}, {"chain", o["chain"].toArray()}, {"downmix", d}};
}
bool Profiles::modified() const { return normal(m_proc->outputConfig()) != normal(find(current())["data"].toObject()); }

QJsonObject Profiles::capture(const QJsonObject &parts) const
{
    const QJsonObject o = m_proc->outputConfig();
    QJsonObject d = normal(o);
    if (parts["output"].toBool() && m_backend->output()) d["output"] = m_backend->output()->name();
    if (parts["input"].toBool() && m_backend->input()) d["input"] = m_backend->input()->name();
    if (parts["volume"].toBool() && m_backend->output()) d["volume"] = m_backend->output()->volume();
    if (parts["mic"].toBool()) d["mic"] = m_proc->inputConfig()["chain"].toArray();
    if (parts["speakers"].toBool())
        d["speakers"] = QJsonObject{{"speakers", o["speakers"]}, {"bassRedirect", o["bassRedirect"]}, {"bassCrossover", o["bassCrossover"]}};
    if (parts["apps"].toBool()) {
        QJsonObject apps;
        const QJsonObject all = m_store->section("apps");
        for (auto it = all.begin(); it != all.end(); ++it) {
            QJsonObject r;
            for (const char *k : {"output", "volume", "processing"})
                if (it->toObject().contains(QLatin1String(k)))
                    r[QLatin1String(k)] = it->toObject()[QLatin1String(k)];
            if (!r.isEmpty())
                apps[it.key()] = r;
        }
        d["apps"] = apps;
    }
    return d;
}

void Profiles::apply(const QString &id, bool automatic)
{
    const QJsonObject p = find(id), d = p["data"].toObject(), parts = p["parts"].toObject();
    if (p.isEmpty() || m_applying)
        return;
    m_applying = true;
    QString sink = m_backend->output() ? m_backend->output()->name() : QString();
    if (parts["output"].toBool())
        if (DeviceEntry *dev = m_backend->device(d["output"].toString())) {
            sink = dev->name();
            dev->makeDefault();
        }
    if (parts["input"].toBool())
        if (DeviceEntry *dev = m_backend->device(d["input"].toString()))
            dev->makeDefault();
    QJsonObject o = m_proc->outputConfig(sink);
    o["upmix"] = d.contains("upmix") ? d["upmix"] : QJsonValue(upmixPreset("off"));
    o["chain"] = d["chain"].toArray();
    if (d["downmix"].toObject()["enabled"].toBool())
        o["downmix"] = d["downmix"];
    else
        o.remove("downmix");
    if (parts["speakers"].toBool()) {
        const QJsonObject s = d["speakers"].toObject();
        for (auto it = s.begin(); it != s.end(); ++it)
            it->isNull() || it->isUndefined() ? o.remove(it.key()) : (void)(o[it.key()] = *it);
    }
    o["profile"] = id;
    m_proc->setOutputConfig(o, "Switch profile", sink);
    if (parts["mic"].toBool()) {
        QJsonObject in = m_proc->inputConfig();
        in["chain"] = d["mic"].toArray();
        m_proc->setInputConfig(in, "Switch profile");
    }
    if (parts["volume"].toBool() && d.contains("volume"))
        if (DeviceEntry *dev = m_backend->device(sink)) {
            const double v = d["volume"].toDouble();
            // Nothing automatic may make the room louder.
            if (!automatic || v < dev->volume())
                dev->setVolume(v);
        }
    if (parts["apps"].toBool()) {
        const QJsonObject apps = d["apps"].toObject();
        for (auto it = apps.begin(); it != apps.end(); ++it) {
            const QJsonObject r = it->toObject();
            for (auto f = r.begin(); f != r.end(); ++f)
                m_store->setApp(it.key(), f.key(), *f);
            for (AppEntry *a : m_backend->apps()->items())
                if (a->key() == it.key()) {
                    if (r.contains("output")) a->setOutput(r["output"].toString());
                    if (r.contains("volume") && (!automatic || r["volume"].toDouble() < a->volume())) a->setVolume(r["volume"].toDouble());
                    if (r.contains("processing")) a->setProcessing(r["processing"].toString());
                }
        }
    }
    m_applying = false;
    Q_EMIT changed();
    Q_EMIT applied(p["name"].toString(), automatic);
}

void Profiles::select(const QString &id)
{
    // Choosing by hand wins until a rule's situation newly begins.
    m_before.clear();
    m_activeText.clear();
    apply(id, false);
}
void Profiles::selectNext()
{
    const QVariantList l = list();
    int i = 0;
    while (i < l.size() && l[i].toMap()["value"].toString() != current())
        ++i;
    if (!l.isEmpty())
        select(l[(i + 1) % l.size()].toMap()["value"].toString());
}
void Profiles::put(const QJsonObject &p, const QString &what)
{
    QJsonArray own = m_store->list("profiles");
    bool done = false;
    for (int i = 0; i < own.size(); ++i)
        if (own[i].toObject()["id"] == p["id"]) {
            own[i] = p;
            done = true;
        }
    if (!done)
        own.append(p);
    m_store->write("profiles", own, what);
}
static QString newId() { return QUuid::createUuid().toString(QUuid::WithoutBraces).left(8); }
QString Profiles::create(const QString &name)
{
    const QString id = newId();
    put({{"id", id}, {"name", name.trimmed().isEmpty() ? QStringLiteral("New profile") : name.trimmed()}, {"parts", QJsonObject()}, {"data", capture({})}}, "Create profile");
    QJsonObject o = m_proc->outputConfig();
    o["profile"] = id;
    m_proc->setOutputConfig(o, "Create profile");
    return id;
}
QString Profiles::duplicate(const QString &id)
{
    QJsonObject p = find(id);
    if (p.isEmpty())
        return {};
    p["id"] = newId();
    p["name"] = p["name"].toString() + " copy";
    p.remove("builtin");
    p.remove("edited");
    put(p, "Duplicate profile");
    return p["id"].toString();
}
void Profiles::rename(const QString &id, const QString &name)
{
    QJsonObject p = find(id);
    if (p.isEmpty() || name.trimmed().isEmpty())
        return;
    p["name"] = name.trimmed();
    if (p["builtin"].toBool()) p["edited"] = true;
    put(p, "Rename profile");
}
void Profiles::update(const QString &id)
{
    QJsonObject p = find(id);
    if (p.isEmpty())
        return;
    p["data"] = capture(p["parts"].toObject());
    if (p["builtin"].toBool()) p["edited"] = true;
    put(p, "Update profile");
}
void Profiles::include(const QString &id, const QString &part, bool on)
{
    QJsonObject p = find(id), parts = p["parts"].toObject(), d = p["data"].toObject();
    if (p.isEmpty())
        return;
    parts[part] = on;
    p["parts"] = parts;
    const QJsonObject now = capture(QJsonObject{{part, true}});
    on ? (void)(d[part] = now[part]) : d.remove(part);
    p["data"] = d;
    if (p["builtin"].toBool()) p["edited"] = true;
    put(p, "Edit profile");
}
void Profiles::remove(const QString &id)
{
    QJsonArray own = m_store->list("profiles");
    for (int i = own.size() - 1; i >= 0; --i)
        if (own[i].toObject()["id"].toString() == id)
            own.removeAt(i);
    m_store->write("profiles", own, "Delete profile");
}
void Profiles::resetBuiltin(const QString &id) { remove(id); }
QVariantMap Profiles::details(const QString &id) const
{
    const QJsonObject p = find(id), d = p["data"].toObject();
    QStringList effects;
    for (const auto &f : d["chain"].toArray())
        if (const auto *e = effect(f.toObject()["type"].toString()))
            effects << e->name;
    DeviceEntry *out = m_backend->device(d["output"].toString()), *in = m_backend->device(d["input"].toString());
    return {{"id", id}, {"name", p["name"].toString()}, {"about", p["about"].toString()}, {"builtin", p["builtin"].toBool()}, {"edited", p["edited"].toBool()}, {"parts", p["parts"].toObject().toVariantMap()},
            {"effects", effects}, {"upmix", d["upmix"].toObject()["mode"].toString("off")}, {"volume", d["volume"].toDouble()},
            {"output", out ? out->label() : d["output"].toString()}, {"input", in ? in->label() : d["input"].toString()}};
}
QString Profiles::exportTo(const QString &id, const QUrl &file) const
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::WriteOnly))
        return "The file could not be written: " + f.errorString();
    QJsonObject p = find(id);
    p.remove("builtin");
    f.write(QJsonDocument(QJsonObject{{"pawdio", "profile"}, {"version", 1}, {"profile", p}}).toJson());
    return {};
}
QVariantMap Profiles::importFrom(const QUrl &file)
{
    QFile f(file.toLocalFile());
    if (!f.open(QIODevice::ReadOnly))
        return {{"ok", false}, {"message", "The file could not be opened: " + f.errorString()}};
    const QJsonObject o = QJsonDocument::fromJson(f.read(4 * 1024 * 1024)).object();
    QJsonObject p = o["profile"].toObject();
    if (o["pawdio"].toString() != u"profile" || !p["data"].isObject())
        return {{"ok", false}, {"message", "This is not a Pawdio profile."}};
    QStringList unknown;
    for (const auto &e : p["data"].toObject()["chain"].toArray())
        if (!effect(e.toObject()["type"].toString()))
            unknown << e.toObject()["type"].toString();
    p["id"] = newId();
    p.remove("builtin");
    if (p["name"].toString().isEmpty())
        p["name"] = "Imported profile";
    put(p, "Import profile");
    return {{"ok", true}, {"id", p["id"].toString()}, {"message", unknown.isEmpty() ? "Imported “" + p["name"].toString() + "”." : "Imported, but these effects are unknown here: " + unknown.join(", ")}};
}

// ---------------------------------------------------------------- rules

bool Profiles::matches(const QJsonObject &r) const
{
    if (!r["enabled"].toBool(true))
        return false;
    const QString when = r["when"].toString(), v = r["value"].toString();
    DeviceEntry *out = m_backend->output();
    if (when == u"output")
        return out && out->name() == v;
    if (when == u"connected")
        return m_backend->device(v) != nullptr;
    if (when == u"headphones")
        return out && out->headphones();
    if (when == u"running" || when == u"playing") {
        AppEntry *a = m_backend->apps()->find(v);
        return a && (when == u"playing" ? a->active() : !a->streams().isEmpty());
    }
    return false;
}
void Profiles::evaluate()
{
    if (!m_backend->ready() || !m_store->setting("autoRules").toBool())
        return;
    QJsonObject top;
    for (const auto &r : m_store->list("rules"))
        if (matches(r.toObject())) {
            top = r.toObject();
            break;
        }
    const QString id = top["id"].toString();
    if (id == m_lastRule)
        return; // the situation has not changed, so a manual choice stands
    const QString previous = std::exchange(m_lastRule, id);
    if (id.isEmpty()) {
        // The last rule stopped applying: go back, unless a person chose something since.
        if (!m_before.isEmpty())
            apply(m_before, true);
        m_before.clear();
        m_activeText.clear();
        Q_EMIT changed();
        return;
    }
    if (previous.isEmpty())
        m_before = current();
    m_activeText = describe(top.toVariantMap());
    if (top["profile"].toString() != current())
        apply(top["profile"].toString(), true);
    Q_EMIT changed();
}
QString Profiles::describe(const QVariantMap &r) const
{
    const QString when = r["when"].toString(), v = r["value"].toString();
    DeviceEntry *d = m_backend->device(v);
    const QString dev = d ? d->label() : v;
    QString app = m_store->app(v)["name"].toString();
    if (AppEntry *a = m_backend->apps()->find(v))
        app = a->label();
    if (app.isEmpty())
        app = m_store->app(v)["seenAs"].toString(v.section(u':', -1));
    return when == u"output" ? "Sound plays on " + dev : when == u"connected" ? dev + " is connected" : when == u"headphones" ? QStringLiteral("Headphones are in use")
         : when == u"playing" ? app + " is playing" : app + " is open";
}
void Profiles::addRule(const QString &when, const QString &value, const QString &profile)
{
    QJsonArray l = m_store->list("rules");
    l.append(QJsonObject{{"id", newId()}, {"when", when}, {"value", value}, {"profile", profile}, {"enabled", true}});
    m_store->write("rules", l, "Add rule");
}
void Profiles::setRule(int row, const QString &key, const QVariant &v)
{
    QJsonArray l = m_store->list("rules");
    if (row < 0 || row >= l.size())
        return;
    QJsonObject r = l[row].toObject();
    r[key] = QJsonValue::fromVariant(v);
    r["id"] = newId(); // an edited rule counts as a new situation
    l[row] = r;
    m_store->write("rules", l, "Edit rule");
}
void Profiles::moveRule(int from, int to)
{
    QJsonArray l = m_store->list("rules");
    if (from < 0 || to < 0 || from >= l.size() || to >= l.size() || from == to)
        return;
    const QJsonValue v = l.takeAt(from);
    l.insert(to, v);
    m_store->write("rules", l, "Reorder rules");
}
void Profiles::removeRule(int row)
{
    QJsonArray l = m_store->list("rules");
    if (row < 0 || row >= l.size())
        return;
    l.removeAt(row);
    m_store->write("rules", l, "Delete rule");
}
