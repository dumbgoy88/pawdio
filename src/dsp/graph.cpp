#include "graph.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <cmath>
#include <sndfile.h>

namespace dsp {

static const QString LSP = QStringLiteral("http://lsp-plug.in/plugins/lv2/");
static const QString CALF = QStringLiteral("http://calf.sourceforge.net/plugins/");

double dbToGain(double db) { return db <= -90 ? 0.0 : std::pow(10.0, db / 20.0); }
double gainToDb(double g) { return g <= 0 ? -200.0 : 20.0 * std::log10(g); }

bool impulseUsable(const QString &file)
{
    SF_INFO info{};
    SNDFILE *f = sf_open(QFile::encodeName(file).constData(), SFM_READ, &info);
    if (!f)
        return false;
    sf_close(f);
    return info.frames > 0 && info.frames < 10LL * 192000 && info.channels > 0;
}

static QStringList searchPath(const char *env, const QStringList &fallback)
{
    const QString v = qEnvironmentVariable(env);
    return v.isEmpty() ? fallback : v.split(u':', Qt::SkipEmptyParts);
}

Caps Caps::detect()
{
    Caps c;
    const auto has = [](const QStringList &dirs, const QString &file) {
        for (const QString &d : dirs)
            if (QFileInfo::exists(d + u'/' + file))
                return true;
        return false;
    };
    const QStringList lv2 = searchPath("LV2_PATH", {QDir::homePath() + "/.lv2", "/usr/local/lib/lv2", "/usr/lib/lv2", "/usr/lib64/lv2"});
    const QStringList ladspa = searchPath("LADSPA_PATH", {"/usr/lib64/ladspa", "/usr/lib/ladspa"});
    c.lsp = has(lv2, "lsp-plugins.lv2/limiter_stereo.ttl");
    c.calf = has(lv2, "calf.lv2/Reverb.ttl");
    c.rnnoise = has(ladspa, "pawdio_rnnoise.so");
    return c;
}

// ---------------------------------------------------------------- effect catalogue

const QVector<EffectSpec> &effects()
{
    static const QVector<EffectSpec> all = {
        {"eq", "Equalizer", "Graphic or parametric, with a response curve", "", {{"preamp", "Preamp", "dB", -24, 12, 0}}, true},
        {"preamp", "Preamp", "Plain gain, before or after other effects", "", {{"gain", "Gain", "dB", -24, 18, 0}}, true},
        {"tone", "Bass & treble", "Two shelving filters", "",
         {{"bass", "Bass", "dB", -12, 12, 0}, {"treble", "Treble", "dB", -12, 12, 0},
          {"bassFreq", "Bass below", "Hz", 40, 400, 110, 0, true}, {"trebleFreq", "Treble above", "Hz", 2000, 14000, 7000, 0, true}}, true},
        {"bass", "Bass enhancer", "Adds harmonics so small speakers seem to reach lower", "calf",
         {{"amount", "Amount", "", 0, 10, 2}, {"freq", "Below", "Hz", 30, 250, 100, 0, true}, {"drive", "Drive", "", 0.1, 10, 6}}},
        {"highpass", "High-pass", "Removes rumble below a frequency", "",
         {{"freq", "Cutoff", "Hz", 15, 1000, 40, 0, true}, {"slope", "Slope", "", 0, 1, 1, 0, false, {"12 dB/oct", "24 dB/oct"}}}, true},
        {"lowpass", "Low-pass", "Removes hiss above a frequency", "",
         {{"freq", "Cutoff", "Hz", 500, 20000, 16000, 0, true}, {"slope", "Slope", "", 0, 1, 0, 0, false, {"12 dB/oct", "24 dB/oct"}}}, true},
        {"compressor", "Compressor", "Evens out loud and quiet passages", "lsp",
         {{"threshold", "Threshold", "dB", -60, 0, -18}, {"ratio", "Ratio", ":1", 1, 20, 3}, {"attack", "Attack", "ms", 0.1, 200, 15, 1, true},
          {"release", "Release", "ms", 10, 2000, 150, 0, true}, {"knee", "Knee", "dB", 0, 24, 6}, {"makeup", "Makeup", "dB", 0, 24, 0}}, true},
        {"limiter", "Limiter", "Stops peaks at a ceiling", "lsp",
         {{"ceiling", "Ceiling", "dB", -24, 0, -1}, {"release", "Release", "ms", 0.25, 20, 8}, {"lookahead", "Look-ahead", "ms", 0.5, 20, 5}}, true},
        {"agc", "Auto gain", "Rides the volume toward a target loudness", "lsp",
         {{"target", "Target", "LUFS", -40, -10, -23, 0}, {"max", "Max boost", "dB", 0, 24, 9, 0}, {"speed", "Reaction", "ms", 200, 5000, 1500, 0, true}}, true},
        {"loudness", "Loudness", "Equal-loudness contour (ISO 226) for quiet listening", "lsp", {{"amount", "Quieter than mix by", "dB", 0, 40, 15, 0}}},
        {"widen", "Stereo width", "Scales the side signal of each speaker pair", "", {{"width", "Width", "%", 0, 200, 130, 0}}},
        {"crossfeed", "Crossfeed", "Feeds a delayed, dulled copy to the other ear for headphones", "",
         {{"level", "Level", "dB", -20, 0, -8}, {"freq", "Cutoff", "Hz", 300, 2000, 700, 0, true}, {"delay", "Delay", "ms", 0.1, 0.8, 0.3, 2}}},
        {"convolver", "Convolver", "Applies an impulse response (WAV/FLAC)", "", {{"gain", "Gain", "dB", -36, 24, 0}, {"mix", "Mix", "%", 0, 100, 100, 0}}},
        {"reverb", "Reverb", "A room around the sound", "calf",
         {{"amount", "Amount", "%", 0, 100, 20, 0}, {"decay", "Decay", "s", 0.4, 15, 1.5, 1, true}, {"predelay", "Pre-delay", "ms", 0, 200, 10, 0},
          {"size", "Room", "", 0, 4, 1, 0, false, {"Small", "Medium", "Large", "Tunnel", "Large, smooth"}}}},
        {"delay", "Delay", "Echo", "", {{"time", "Time", "ms", 1, 1000, 250, 0, true}, {"feedback", "Feedback", "%", 0, 90, 30, 0}, {"mix", "Mix", "%", 0, 100, 25, 0}}},
        {"gate", "Noise gate", "Silences the signal below a level", "lsp",
         {{"threshold", "Threshold", "dB", -90, 0, -45}, {"reduction", "Reduction", "dB", 0, 72, 30, 0}, {"attack", "Attack", "ms", 0.1, 200, 5, 1, true},
          {"release", "Release", "ms", 10, 2000, 200, 0, true}, {"hold", "Hold", "ms", 0, 1000, 80, 0}}, true},
        {"deesser", "De-esser", "Softens sharp S sounds", "calf",
         {{"threshold", "Threshold", "dB", -60, 0, -24}, {"ratio", "Ratio", ":1", 1, 20, 3}, {"freq", "Above", "Hz", 2000, 12000, 6000, 0, true}}, true},
        {"mono", "Mono", "Both sides of each pair play their average", "", {}},
        {"balance", "Balance", "Turns down one side", "", {{"balance", "Balance", "", -100, 100, 0, 0}}},
        {"denoise", "Noise suppression", "RNNoise: removes background noise from speech", "rnnoise", {{"mix", "Strength", "%", 0, 100, 100, 0}}, true, false},
    };
    return all;
}

const EffectSpec *effect(const QString &type)
{
    for (const auto &e : effects())
        if (e.type == type)
            return &e;
    return nullptr;
}

QJsonObject defaultParams(const QString &type)
{
    QJsonObject p;
    if (const auto *e = effect(type))
        for (const auto &s : e->params)
            p[s.key] = s.def;
    if (type == u"eq") {
        QJsonArray bands;
        for (double f : {31.0, 62.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0})
            bands.append(QJsonObject{{"type", "peak"}, {"freq", f}, {"gain", 0.0}, {"q", 1.41}, {"on", true}, {"ch", "all"}});
        p["bands"] = bands;
    }
    return p;
}

QJsonObject makeEffect(const QString &type) { return {{"type", type}, {"enabled", true}, {"params", defaultParams(type)}}; }

// ---------------------------------------------------------------- SPA output

static QString num(double v)
{
    if (!std::isfinite(v))
        v = 0;
    QString s = QString::number(v, 'g', 9);
    if (!s.contains(u'.') && !s.contains(u'e'))
        s += ".0";
    return s;
}
static QString quoted(QString s)
{
    s.replace(u'\\', "\\\\").replace(u'"', "\\\"").replace(u'\n', "\\n");
    return u'"' + s + u'"';
}

QString Graph::toSpa() const
{
    QString s = "{ nodes = [\n";
    for (const Node &n : nodes) {
        s += QStringLiteral("  { type = %1 name = %2 ").arg(n.type, n.name);
        if (!n.plugin.isEmpty())
            s += "plugin = " + quoted(n.plugin) + ' ';
        if (!n.label.isEmpty())
            s += "label = " + quoted(n.label) + ' ';
        if (!n.config.isEmpty())
            s += "config = { " + n.config + " } ";
        if (!n.control.isEmpty()) {
            s += "control = { ";
            for (auto it = n.control.begin(); it != n.control.end(); ++it)
                s += quoted(it.key()) + " = " + num(it.value()) + ' ';
            s += "} ";
        }
        s += "}\n";
    }
    s += "] links = [\n";
    for (const auto &l : links)
        s += "  { output = " + quoted(l.first) + " input = " + quoted(l.second) + " }\n";
    const auto list = [](const QStringList &ports) {
        QStringList q;
        for (const QString &p : ports)
            q << (p.isEmpty() ? QStringLiteral("null") : quoted(p));
        return q.join(u' ');
    };
    return s + "] inputs = [ " + list(inputs) + " ] outputs = [ " + list(outputs) + " ] }";
}

QString Graph::signature() const
{
    Graph g = *this;
    for (Node &n : g.nodes)
        for (double &v : n.control)
            v = 0;
    return g.toSpa() + inPos.join(u',') + u'>' + outPos.join(u',');
}

QMap<QString, double> Graph::controls() const
{
    QMap<QString, double> all;
    for (const Node &n : nodes)
        for (auto it = n.control.begin(); it != n.control.end(); ++it)
            all[n.name + u':' + it.key()] = it.value();
    return all;
}

// ---------------------------------------------------------------- builder

namespace {
using Controls = QMap<QString, double>;

// Tracks, for every channel, which output port currently carries its signal.
struct Builder {
    Graph g;
    QStringList pos;
    QMap<QString, QString> wire;
    int serial = 0;

    explicit Builder(const QStringList &positions) : pos(positions)
    {
        g.inPos = g.outPos = positions;
        for (const QString &p : positions) {
            g.inputs << "in_" + p + ":In";
            node("in_" + p, "copy", {});
            wire[p] = "in_" + p + ":Out";
        }
    }
    QString id(const QString &base) { return base + QString::number(++serial); }
    QString node(const QString &name, const QString &label, const Controls &c, const QString &config = {})
    {
        g.nodes.append({name, "builtin", {}, label, c, config});
        return name;
    }
    void link(const QString &out, const QString &in) { g.links.append({out, in}); }
    // Append a one-in one-out builtin to a channel.
    void insert(const QString &ch, const QString &label, const Controls &c, const QString &config = {})
    {
        wire[ch] = chain(wire[ch], label, c, config);
    }
    QString chain(const QString &from, const QString &label, const Controls &c, const QString &config = {})
    {
        const QString n = node(id(label.section(u'_', -1)), label, c, config);
        link(from, n + ":In");
        return n + ":Out";
    }
    QString mix(const QVector<QPair<QString, double>> &sources)
    {
        const QString n = id("mix");
        Controls c;
        for (int i = 0; i < sources.size(); ++i)
            c["Gain " + QString::number(i + 1)] = sources[i].second;
        node(n, "mixer", c);
        for (int i = 0; i < sources.size(); ++i)
            link(sources[i].first, n + ":In " + QString::number(i + 1));
        return n + ":Out";
    }
    QString gain(const QString &from, double g) { return chain(from, "linear", {{"Mult", g}, {"Add", 0}}); }

    QVector<QPair<QString, QString>> pairs() const
    {
        QVector<QPair<QString, QString>> out;
        for (const auto &p : {QPair<QString, QString>{"FL", "FR"}, {"RL", "RR"}, {"SL", "SR"}})
            if (pos.contains(p.first) && pos.contains(p.second))
                out << p;
        return out;
    }
    QStringList singles() const
    {
        QStringList s = pos;
        for (const auto &p : pairs()) {
            s.removeAll(p.first);
            s.removeAll(p.second);
        }
        return s;
    }
    // One LV2 instance per pair (linked detection) and per remaining channel.
    void lv2(const QString &stereoUri, const QString &monoUri, const Controls &c, bool skipLfe)
    {
        const auto add = [&](const QString &uri) {
            const QString n = id("fx");
            g.nodes.append({n, "lv2", uri, {}, c, {}});
            return n;
        };
        for (const auto &p : pairs()) {
            const QString n = add(stereoUri);
            link(wire[p.first], n + ":in_l");
            link(wire[p.second], n + ":in_r");
            wire[p.first] = n + ":out_l";
            wire[p.second] = n + ":out_r";
        }
        for (const QString &ch : singles()) {
            if (skipLfe && ch == u"LFE")
                continue;
            if (!monoUri.isEmpty()) {
                const QString n = add(monoUri);
                link(wire[ch], n + ":in");
                wire[ch] = n + ":out";
            } else { // stereo-only plugin: feed both sides, use the left
                const QString n = add(stereoUri);
                link(wire[ch], n + ":in_l");
                link(wire[ch], n + ":in_r");
                wire[ch] = n + ":out_l";
            }
        }
    }
    Graph finish()
    {
        for (const QString &p : pos)
            g.outputs << wire[p];
        // An output port may not also feed another filter; give shared ones a copy.
        for (QString &o : g.outputs) {
            bool shared = g.outputs.count(o) > 1;
            for (const auto &l : std::as_const(g.links))
                shared |= l.first == o;
            if (shared)
                o = chain(o, "copy", {});
        }
        return g;
    }
};

double val(const QJsonObject &o, const char *key, double def = 0) { return o.value(QLatin1String(key)).toDouble(def); }
double val(const QJsonObject &p, const QString &type, const char *key)
{
    if (const auto *e = effect(type))
        for (const auto &s : e->params)
            if (s.key == QLatin1String(key))
                return std::clamp(p.value(s.key).toDouble(s.def), s.min, s.max);
    return 0;
}

bool isLeft(const QString &c) { return c == u"FL" || c == u"RL" || c == u"SL"; }
bool isRight(const QString &c) { return c == u"FR" || c == u"RR" || c == u"SR"; }

const QHash<QString, QString> &biquads()
{
    static const QHash<QString, QString> m = {{"peak", "bq_peaking"}, {"lowshelf", "bq_lowshelf"}, {"highshelf", "bq_highshelf"},
        {"lowpass", "bq_lowpass"}, {"highpass", "bq_highpass"}, {"notch", "bq_notch"}, {"bandpass", "bq_bandpass"}, {"allpass", "bq_allpass"}};
    return m;
}

Controls bq(double f, double q, double g = 0) { return {{"Freq", f}, {"Q", q}, {"Gain", g}}; }

// Limiter with everything that adds level or automatic behaviour switched off.
Controls limiterControls(double ceilingDb, double release, double lookahead)
{
    return {{"th", dbToGain(ceilingDb)}, {"boost", 0}, {"alr", 0}, {"rt", release}, {"at", std::min(lookahead, 5.0)}, {"lk", lookahead}, {"slink", 100}};
}

void addEffect(Builder &b, const QJsonObject &fx, const Caps &caps)
{
    const QString type = fx["type"].toString();
    const QJsonObject p = fx["params"].toObject();
    const EffectSpec *spec = effect(type);
    if (!spec)
        return;
    if ((spec->needs == u"lsp" && !caps.lsp) || (spec->needs == u"calf" && !caps.calf) || (spec->needs == u"rnnoise" && !caps.rnnoise)) {
        b.g.skipped << type;
        return;
    }
    const auto v = [&](const char *k) { return val(p, type, k); };

    if (type == u"eq") {
        for (const QString &ch : b.pos)
            b.wire[ch] = b.gain(b.wire[ch], dbToGain(v("preamp")));
        for (const auto &bv : p["bands"].toArray()) {
            const QJsonObject band = bv.toObject();
            if (!band["on"].toBool(true) || !biquads().contains(band["type"].toString()))
                continue;
            const QString target = band["ch"].toString("all");
            for (const QString &ch : b.pos) {
                const bool hit = target == u"all" ? ch != u"LFE" || val(band, "freq") <= 200
                               : target == u"left" ? isLeft(ch) : target == u"right" ? isRight(ch) : target == ch;
                if (hit)
                    b.insert(ch, biquads()[band["type"].toString()],
                             bq(std::clamp(val(band, "freq", 1000), 10.0, 22000.0), std::clamp(val(band, "q", 1), 0.05, 30.0), std::clamp(val(band, "gain"), -30.0, 30.0)));
            }
        }
    } else if (type == u"preamp") {
        for (const QString &ch : b.pos)
            b.wire[ch] = b.gain(b.wire[ch], dbToGain(v("gain")));
    } else if (type == u"tone") {
        for (const QString &ch : b.pos) {
            b.insert(ch, "bq_lowshelf", bq(v("bassFreq"), 0.707, v("bass")));
            if (ch != u"LFE")
                b.insert(ch, "bq_highshelf", bq(v("trebleFreq"), 0.707, v("treble")));
        }
    } else if (type == u"highpass" || type == u"lowpass") {
        const QString label = "bq_" + type;
        const bool steep = v("slope") > 0.5;
        for (const QString &ch : b.pos) {
            if (type == u"highpass" && ch == u"LFE")
                continue; // the subwoofer keeps its bottom end
            b.insert(ch, label, bq(v("freq"), steep ? 0.541 : 0.707));
            if (steep)
                b.insert(ch, label, bq(v("freq"), 1.307));
        }
    } else if (type == u"compressor") {
        b.lv2(LSP + "compressor_stereo", LSP + "compressor_mono",
              {{"al", dbToGain(v("threshold"))}, {"cr", v("ratio")}, {"at", v("attack")}, {"rt", v("release")},
               {"kn", dbToGain(-std::min(v("knee"), 23.9))}, {"mk", dbToGain(v("makeup"))}}, false);
    } else if (type == u"limiter") {
        b.lv2(LSP + "limiter_stereo", LSP + "limiter_mono", limiterControls(v("ceiling"), v("release"), v("lookahead")), false);
        b.g.latencyMs += v("lookahead");
    } else if (type == u"agc") {
        b.lv2(LSP + "autogain_stereo", LSP + "autogain_mono",
              {{"level", v("target")}, {"max_on", 1}, {"max_amp", v("max")}, {"vgrow_l", 4}, {"vfall_l", 4}, {"tgrow_l", v("speed")}, {"tfall_l", v("speed") / 2}}, true);
    } else if (type == u"loudness") {
        // The plugin turns the signal down along the contour; the same input gain
        // leaves 1 kHz unchanged and keeps only the tonal correction.
        b.lv2(LSP + "loud_comp_stereo", LSP + "loud_comp_mono", {{"mode", 1}, {"std", 4}, {"volume", -v("amount")}, {"input", dbToGain(v("amount"))}}, false);
    } else if (type == u"widen") {
        const double w = v("width") / 100;
        for (const auto &pr : b.pairs()) {
            const QString l = b.wire[pr.first], r = b.wire[pr.second];
            b.wire[pr.first] = b.mix({{l, (1 + w) / 2}, {r, (1 - w) / 2}});
            b.wire[pr.second] = b.mix({{r, (1 + w) / 2}, {l, (1 - w) / 2}});
        }
    } else if (type == u"crossfeed") {
        if (b.pos.contains("FL") && b.pos.contains("FR")) {
            const QString l = b.wire["FL"], r = b.wire["FR"];
            const double a = dbToGain(v("level")), norm = 1 / (1 + a);
            const auto cross = [&](const QString &from) {
                return b.chain(b.chain(from, "bq_lowpass", bq(v("freq"), 0.5)), "delay", {{"Delay (s)", v("delay") / 1000}}, "\"max-delay\" = 0.01");
            };
            const QString xl = cross(l), xr = cross(r);
            b.wire["FL"] = b.mix({{l, norm}, {xr, a * norm}});
            b.wire["FR"] = b.mix({{r, norm}, {xl, a * norm}});
        }
    } else if (type == u"convolver") {
        const QString file = p["file"].toString();
        if (file.isEmpty() || !impulseUsable(file)) {
            b.g.skipped << type;
            return;
        }
        const double wet = v("mix") / 100;
        for (const QString &ch : b.pos) {
            if (ch == u"LFE")
                continue;
            const QString dry = b.wire[ch];
            const QString w = b.chain(dry, "convolver", {}, "filename = " + quoted(file) + " channel = " + (isRight(ch) ? "1" : "0"));
            b.wire[ch] = b.mix({{w, wet * dbToGain(v("gain"))}, {dry, 1 - wet}});
        }
    } else if (type == u"reverb") {
        b.lv2(CALF + "Reverb", {}, {{"amount", v("amount") / 100}, {"dry", 1}, {"decay_time", v("decay")}, {"predelay", v("predelay")}, {"room_size", std::round(v("size"))}}, true);
    } else if (type == u"delay") {
        const double wet = v("mix") / 100;
        for (const QString &ch : b.pos) {
            if (ch == u"LFE")
                continue;
            const QString dry = b.wire[ch];
            const QString w = b.chain(dry, "delay", {{"Delay (s)", v("time") / 1000}, {"Feedback", v("feedback") / 100}}, "\"max-delay\" = 1.0");
            b.wire[ch] = b.mix({{dry, 1 - wet}, {w, wet}});
        }
    } else if (type == u"gate") {
        b.lv2(LSP + "gate_stereo", LSP + "gate_mono",
              {{"gt", dbToGain(std::max(v("threshold"), -89.0))}, {"gr", dbToGain(-v("reduction"))}, {"at", v("attack")}, {"rt", v("release")}, {"hold", v("hold")}}, false);
    } else if (type == u"deesser") {
        b.lv2(CALF + "Deesser", {}, {{"threshold", dbToGain(v("threshold"))}, {"ratio", v("ratio")}, {"f1_freq", v("freq")}, {"f2_freq", v("freq")}, {"mode", 1}}, true);
    } else if (type == u"bass") {
        b.lv2(CALF + "BassEnhancer", {}, {{"amount", v("amount")}, {"freq", v("freq")}, {"drive", v("drive")}}, true);
    } else if (type == u"mono") {
        for (const auto &pr : b.pairs()) {
            const QString l = b.wire[pr.first], r = b.wire[pr.second];
            b.wire[pr.first] = b.mix({{l, 0.5}, {r, 0.5}});
            b.wire[pr.second] = b.mix({{l, 0.5}, {r, 0.5}});
        }
    } else if (type == u"balance") {
        const double bal = v("balance") / 100;
        for (const QString &ch : b.pos)
            if (isLeft(ch) || isRight(ch))
                b.wire[ch] = b.gain(b.wire[ch], isLeft(ch) ? std::min(1.0, 1 - bal) : std::min(1.0, 1 + bal));
    } else if (type == u"denoise") {
        for (const QString &ch : b.pos) {
            const QString n = b.id("fx");
            b.g.nodes.append({n, "ladspa", "pawdio_rnnoise", "rnnoise_mono", {{"Mix", v("mix") / 100}}, {}});
            b.link(b.wire[ch], n + ":Input");
            b.wire[ch] = n + ":Output";
        }
        b.g.latencyMs += 10;
    }
}
} // namespace

// ---------------------------------------------------------------- upmix

QStringList upmixModes() { return {"off", "duplicate", "surround", "music", "cinema", "rear", "matrix"}; }

QJsonObject upmixPreset(const QString &mode)
{
    // front/center/rear/lfe in dB. centerExtract 0..1 removes the shared signal from the fronts.
    // separation 0..1: 0 = rears copy their front, 1 = rears carry only what differs.
    QJsonObject o{{"mode", mode}, {"front", 0.0}, {"center", -90.0}, {"centerExtract", 0.0}, {"rear", -90.0}, {"separation", 0.0},
                  {"rearDelay", 0.0}, {"rearCutoff", 20000.0}, {"rearInvert", false}, {"lfe", -90.0}, {"crossover", 80.0}};
    const auto set = [&](std::initializer_list<std::pair<const char *, double>> l) {
        for (const auto &[k, v] : l)
            o[QLatin1String(k)] = v;
    };
    if (mode == u"duplicate")
        set({{"front", -3}, {"center", -6}, {"rear", -3}, {"lfe", -9}, {"crossover", 80}});
    else if (mode == u"surround")
        set({{"front", -1}, {"center", -6}, {"centerExtract", 0.3}, {"rear", -3}, {"separation", 1}, {"rearDelay", 12}, {"rearCutoff", 7000}, {"lfe", -9}});
    else if (mode == u"music")
        set({{"front", -3}, {"center", -9}, {"rear", -9}, {"separation", 0.35}, {"rearDelay", 12}, {"rearCutoff", 14000}, {"lfe", -12}});
    else if (mode == u"cinema")
        set({{"front", -3}, {"center", -3}, {"centerExtract", 0.7}, {"rear", -4}, {"separation", 0.9}, {"rearDelay", 20}, {"rearCutoff", 7000}, {"lfe", -8}, {"crossover", 100}});
    else if (mode == u"rear")
        set({{"front", -90}, {"rear", 0}});
    else if (mode == u"matrix")
        o["matrix"] = QJsonObject{{"FL", QJsonArray{1, 0}}, {"FR", QJsonArray{0, 1}}, {"FC", QJsonArray{0.35, 0.35}}, {"LFE", QJsonArray{0.25, 0.25}},
                                  {"RL", QJsonArray{0.5, 0}}, {"RR", QJsonArray{0, 0.5}}, {"SL", QJsonArray{0.5, 0}}, {"SR", QJsonArray{0, 0.5}}};
    return o;
}

QMap<QString, QPair<double, double>> upmixMatrix(const QJsonObject &u, const QStringList &out)
{
    QMap<QString, QPair<double, double>> m;
    const QString mode = u["mode"].toString("off");
    if (mode == u"matrix") {
        const QJsonObject rows = u["matrix"].toObject();
        for (const QString &c : out) {
            const QJsonArray r = rows[c].toArray();
            m[c] = {std::clamp(r.at(0).toDouble(), -4.0, 4.0), std::clamp(r.at(1).toDouble(), -4.0, 4.0)};
        }
        return m;
    }
    const double front = dbToGain(val(u, "front")), center = dbToGain(val(u, "center", -90)), rear = dbToGain(val(u, "rear", -90)),
                 lfe = dbToGain(val(u, "lfe", -90)), ex = std::clamp(val(u, "centerExtract"), 0.0, 1.0), sep = std::clamp(val(u, "separation"), 0.0, 1.0);
    const double inv = u["rearInvert"].toBool() ? -1 : 1;
    // Without a centre speaker the shared signal stays in the fronts.
    const double e = out.contains("FC") ? ex : 0;
    for (const QString &c : out) {
        if (c == u"FL")
            m[c] = {front * (1 - e / 2), -front * e / 2};
        else if (c == u"FR")
            m[c] = {-front * e / 2, front * (1 - e / 2)};
        else if (c == u"FC")
            m[c] = {center / 2, center / 2};
        else if (c == u"LFE")
            m[c] = {lfe / 2, lfe / 2};
        else if (c == u"MONO")
            m[c] = {0.5, 0.5};
        else if (isLeft(c))
            m[c] = {rear, -rear * sep};
        else if (isRight(c))
            m[c] = {-rear * sep * inv, rear * inv};
        else
            m[c] = {0, 0};
    }
    // 7.1 has two surround pairs; share the level so both together match a 5.1 pair.
    if (out.contains("RL") && out.contains("SL"))
        for (const char *c : {"RL", "RR", "SL", "SR"})
            m[c] = {m[c].first * M_SQRT1_2, m[c].second * M_SQRT1_2};
    return m;
}

Graph buildUpmix(const QJsonObject &u, const QStringList &out)
{
    // The topology never depends on the mode, so switching modes only moves control values.
    Builder b({"FL", "FR"});
    const auto m = upmixMatrix(u, out);
    const QString l = b.wire["FL"], r = b.wire["FR"];
    QMap<QString, QString> wires;
    for (const QString &c : out) {
        QString w = b.mix({{l, m[c].first}, {r, m[c].second}});
        if (c == u"LFE") {
            const double f = std::clamp(val(u, "crossover", 80), 30.0, 250.0);
            w = b.chain(w, "bq_lowpass", bq(f, 0.541));
            w = b.chain(w, "bq_lowpass", bq(f, 1.307));
        } else if (c != u"FL" && c != u"FR" && c != u"FC" && (isLeft(c) || isRight(c))) {
            w = b.chain(w, "bq_lowpass", bq(std::clamp(val(u, "rearCutoff", 20000), 1000.0, 22000.0), 0.707));
            w = b.chain(w, "delay", {{"Delay (s)", std::clamp(val(u, "rearDelay"), 0.0, 100.0) / 1000}}, "\"max-delay\" = 0.1");
        }
        wires[c] = w;
    }
    b.pos = out;
    b.wire = wires;
    b.g.outPos = out;
    return b.finish();
}

Graph buildDownmix(const QJsonObject &d, const QStringList &out)
{
    const QStringList in{"FL", "FR", "FC", "LFE", "RL", "RR"};
    Builder b(in);
    const auto src = b.wire;
    const double center = dbToGain(val(d, "center", -3)), sur = dbToGain(val(d, "surround", -3)), lfe = dbToGain(val(d, "lfe", -90));
    // Normalising guarantees that full-scale input cannot exceed full scale.
    const double n = d["normalize"].toBool(true) ? 1 / (1 + center + sur + lfe) : 1;
    QMap<QString, QString> wires;
    const bool mono = !out.contains("FL") || d["mono"].toBool();
    for (const QString &c : out) {
        if (c == u"LFE") {
            wires[c] = b.chain(src["LFE"], "copy", {});
            continue;
        }
        if (mono)
            wires[c] = b.mix({{src["FL"], n / 2}, {src["FR"], n / 2}, {src["FC"], n * center}, {src["RL"], n * sur / 2}, {src["RR"], n * sur / 2}, {src["LFE"], n * lfe}});
        else
            wires[c] = b.mix({{src[isRight(c) ? "FR" : "FL"], n}, {src["FC"], n * center}, {src[isRight(c) ? "RR" : "RL"], n * sur}, {src["LFE"], n * lfe}});
    }
    b.pos = out;
    b.wire = wires;
    b.g.outPos = out;
    return b.finish();
}

// ---------------------------------------------------------------- main chain

bool speakersAreDefault(const QJsonObject &o)
{
    if (o["bassRedirect"].toBool())
        return false;
    const QJsonObject sp = o["speakers"].toObject();
    for (auto it = sp.begin(); it != sp.end(); ++it) {
        const QJsonObject s = it->toObject();
        if (val(s, "gain") != 0 || val(s, "delay") != 0 || s["mute"].toBool() || s["invert"].toBool() || (!s["source"].toString().isEmpty() && s["source"].toString() != it.key()))
            return false;
    }
    return true;
}

static void addChain(Builder &b, const QJsonArray &chain, const Caps &caps)
{
    for (const auto &fx : chain)
        if (fx.toObject()["enabled"].toBool(true))
            addEffect(b, fx.toObject(), caps);
}

Graph buildMain(const QJsonObject &o, const QStringList &pos, const Caps &caps)
{
    Builder b(pos);
    addChain(b, o["chain"].toArray(), caps);

    if (!speakersAreDefault(o)) {
        const QJsonObject sp = o["speakers"].toObject();
        const auto src = b.wire;
        for (const QString &c : pos) {
            const QString from = sp[c].toObject()["source"].toString(c);
            b.wire[c] = src.contains(from) ? src[from] : src[c];
        }
        if (o["bassRedirect"].toBool() && pos.contains("LFE")) {
            const double f = std::clamp(val(o, "bassCrossover", 80), 30.0, 250.0);
            QVector<QPair<QString, double>> sum{{b.wire["LFE"], 1.0}};
            for (const QString &c : pos) {
                if (c == u"LFE")
                    continue;
                // Linkwitz-Riley 4th order: the two halves add back to a flat response.
                const QString in = b.wire[c];
                sum.append({b.chain(b.chain(in, "bq_lowpass", bq(f, 0.7071)), "bq_lowpass", bq(f, 0.7071)), 1.0});
                b.wire[c] = b.chain(b.chain(in, "bq_highpass", bq(f, 0.7071)), "bq_highpass", bq(f, 0.7071));
            }
            b.wire["LFE"] = b.mix(sum);
        }
        for (const QString &c : pos) {
            const QJsonObject s = sp[c].toObject();
            const double g = s["mute"].toBool() ? 0 : dbToGain(std::clamp(val(s, "gain"), -40.0, 12.0));
            b.wire[c] = b.gain(b.wire[c], s["invert"].toBool() ? -g : g);
            b.insert(c, "delay", {{"Delay (s)", std::clamp(val(s, "delay"), 0.0, 100.0) / 1000}}, "\"max-delay\" = 0.1");
        }
    }
    // Last in line: nothing leaves Pawdio above the ceiling.
    if (o["protect"].toBool(true)) {
        if (caps.lsp) {
            b.lv2(LSP + "limiter_stereo", LSP + "limiter_mono", limiterControls(-0.3, 8, 3), false);
            b.g.latencyMs += 3;
        } else {
            for (const QString &c : pos)
                b.insert(c, "clamp", {{"Min", -0.97}, {"Max", 0.97}});
        }
    }
    return b.finish();
}

Graph buildMic(const QJsonObject &in, const QStringList &pos, const Caps &caps)
{
    Builder b(pos);
    addChain(b, in["chain"].toArray(), caps);
    return b.finish();
}
} // namespace dsp
