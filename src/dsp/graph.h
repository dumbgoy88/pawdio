// Turns Pawdio's processing settings (plain JSON) into PipeWire filter-chain graphs.
// Pure functions: no PipeWire dependency, so everything here is unit-testable.
#pragma once
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QVector>

namespace dsp {

// Which optional plugin packs are installed.
struct Caps {
    bool lsp = false;     // lsp-plugins-lv2: dynamics, loudness
    bool calf = false;    // calf: reverb, de-esser, harmonic bass
    bool rnnoise = false; // Pawdio's own LADSPA wrapper around librnnoise
    static Caps detect();
};

struct Node {
    QString name, type, plugin, label;
    QMap<QString, double> control;
    QString config; // SPA-JSON body, structural
};

struct Graph {
    QVector<Node> nodes;
    QVector<QPair<QString, QString>> links;
    QStringList inputs, outputs;       // graph ports
    QStringList inPos, outPos;         // channel positions
    QStringList skipped;               // effects left out because a plugin is missing
    double latencyMs = 0;              // added by look-ahead

    bool isEmpty() const { return nodes.isEmpty(); }
    // Everything except live control values. Equal signatures can be updated in place.
    QString signature() const;
    QString toSpa() const;
    QMap<QString, double> controls() const; // "node:port" -> value
};

struct ParamSpec {
    QString key, name, suffix;
    double min, max, def;
    int decimals = 1;
    bool log = false;
    QStringList options = {}; // when set, the value is an index into this list
};
struct EffectSpec {
    QString type, name, blurb, needs; // needs: "", "lsp", "calf", "rnnoise"
    QVector<ParamSpec> params = {};
    bool mic = false, speaker = true;
};
const QVector<EffectSpec> &effects();
const EffectSpec *effect(const QString &type);
QJsonObject defaultParams(const QString &type);
QJsonObject makeEffect(const QString &type);

// Upmix modes. "off" leaves stereo on the front pair, which is PipeWire's own default.
QJsonObject upmixPreset(const QString &mode);
QStringList upmixModes();
// Per-output [left, right] gains the settings amount to, for the graph and the matrix editor.
QMap<QString, QPair<double, double>> upmixMatrix(const QJsonObject &upmix, const QStringList &out);

Graph buildUpmix(const QJsonObject &upmix, const QStringList &outPos);
Graph buildDownmix(const QJsonObject &downmix, const QStringList &outPos);
// Effects chain, speaker calibration and the safety limiter.
Graph buildMain(const QJsonObject &output, const QStringList &pos, const Caps &caps);
Graph buildMic(const QJsonObject &input, const QStringList &pos, const Caps &caps);
bool speakersAreDefault(const QJsonObject &output);

bool impulseUsable(const QString &file);
double dbToGain(double db);
double gainToDb(double gain);
} // namespace dsp
