// Equalizer maths and preset import/export.
#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

namespace dsp {
// Response of one band at a frequency in dB (same RBJ formulas PipeWire uses).
double bandResponse(const QJsonObject &band, double freq, double rate = 48000);
// Response of all bands heard by `side` ("left", "right" or "all"), without preamp.
double eqResponse(const QJsonArray &bands, double freq, const QString &side = "all", double rate = 48000);
// Preamp that keeps the loudest point of the curve at 0 dB.
double suggestedPreamp(const QJsonArray &bands);
// Bands for a graphic EQ: 5, 10, 15 or 31.
QJsonArray graphicBands(int count);

struct ImportResult {
    QJsonObject params;    // equalizer parameters; empty bands when nothing usable was found
    QJsonArray extra;      // further effects (EasyEffects presets)
    QStringList warnings;  // what could not be carried over, in plain words
    QString error;
    bool ok() const { return error.isEmpty(); }
};
// AutoEQ "ParametricEQ.txt", Equalizer APO config and EasyEffects JSON.
ImportResult importPreset(const QByteArray &data);
QByteArray exportApo(const QJsonObject &eqParams);
} // namespace dsp
