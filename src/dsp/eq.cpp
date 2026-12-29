#include "eq.h"
#include "graph.h"
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>
#include <complex>

namespace dsp {

double bandResponse(const QJsonObject &b, double freq, double rate)
{
    if (!b["on"].toBool(true))
        return 0;
    const QString type = b["type"].toString("peak");
    const double f0 = std::clamp(b["freq"].toDouble(1000), 10.0, rate * 0.49), q = std::max(0.05, b["q"].toDouble(1)), g = b["gain"].toDouble();
    const double A = std::pow(10, g / 40), w0 = 2 * M_PI * f0 / rate, cw = std::cos(w0), al = std::sin(w0) / (2 * q), sa = 2 * std::sqrt(A) * al;
    double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;
    if (type == u"peak") {
        b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A;
    } else if (type == u"lowshelf") {
        b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
        a0 = (A + 1) + (A - 1) * cw + sa; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sa;
    } else if (type == u"highshelf") {
        b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
        a0 = (A + 1) - (A - 1) * cw + sa; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sa;
    } else if (type == u"lowpass") {
        b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
    } else if (type == u"highpass") {
        b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
    } else if (type == u"notch") {
        b0 = 1; b1 = -2 * cw; b2 = 1; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
    } else if (type == u"bandpass") {
        b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al;
    } else {
        return 0; // all-pass changes phase only
    }
    const std::complex<double> z = std::polar(1.0, -2 * M_PI * freq / rate), z2 = z * z;
    return 20 * std::log10(std::max(1e-6, std::abs((b0 + b1 * z + b2 * z2) / (a0 + a1 * z + a2 * z2))));
}

double eqResponse(const QJsonArray &bands, double freq, const QString &side, double rate)
{
    double sum = 0;
    for (const auto &v : bands) {
        const QJsonObject b = v.toObject();
        const QString ch = b["ch"].toString("all");
        if (side == u"all" || ch == u"all" || ch == side)
            sum += bandResponse(b, freq, rate);
    }
    return sum;
}

double suggestedPreamp(const QJsonArray &bands)
{
    double peak = 0;
    for (const char *side : {"left", "right"})
        for (int i = 0; i <= 400; ++i)
            peak = std::max(peak, eqResponse(bands, 20 * std::pow(1000.0, i / 400.0), QLatin1String(side)));
    return peak < 0.05 ? 0 : -std::ceil(peak * 10) / 10;
}

QJsonArray graphicBands(int count)
{
    QVector<double> f;
    double q = 1.41;
    if (count <= 5) { f = {60, 230, 910, 3600, 14000}; q = 0.75; }
    else if (count <= 10) f = {31, 62, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    else if (count <= 15) { f = {25, 40, 63, 100, 160, 250, 400, 630, 1000, 1600, 2500, 4000, 6300, 10000, 16000}; q = 2.15; }
    else { f = {20, 25, 31.5, 40, 50, 63, 80, 100, 125, 160, 200, 250, 315, 400, 500, 630, 800, 1000, 1250, 1600, 2000, 2500, 3150, 4000, 5000, 6300, 8000, 10000, 12500, 16000, 20000}; q = 4.32; }
    QJsonArray a;
    for (double x : f)
        a.append(QJsonObject{{"type", "peak"}, {"freq", x}, {"gain", 0.0}, {"q", q}, {"on", true}, {"ch", "all"}});
    return a;
}

static ImportResult importEasyEffects(const QJsonObject &root)
{
    ImportResult r;
    const QJsonObject out = root.contains("output") ? root["output"].toObject() : root["input"].toObject();
    if (out.isEmpty()) {
        r.error = "This JSON file is not an EasyEffects preset.";
        return r;
    }
    static const QHash<QString, QString> types = {{"Bell", "peak"}, {"Lo-shelf", "lowshelf"}, {"Hi-shelf", "highshelf"}, {"Lo-pass", "lowpass"}, {"Hi-pass", "highpass"}, {"Notch", "notch"}, {"Bandpass", "bandpass"}, {"Allpass", "allpass"}};
    bool haveEq = false;
    for (const auto &pv : out["plugins_order"].toArray()) {
        const QString id = pv.toString(), kind = id.section(u'#', 0, 0);
        const QJsonObject p = out[id].toObject();
        if (kind == u"equalizer" && !haveEq) {
            haveEq = true;
            QJsonArray bands;
            const bool split = p["split-channels"].toBool();
            for (const char *side : {"left", "right"}) {
                const QJsonObject sb = p[QLatin1String(side)].toObject();
                for (int i = 0; i < 64; ++i) {
                    const QJsonObject b = sb["band" + QString::number(i)].toObject();
                    if (b.isEmpty() || b["type"].toString() == u"Off")
                        continue;
                    const QString t = types.value(b["type"].toString());
                    if (t.isEmpty()) {
                        r.warnings << QStringLiteral("Band %1 uses filter type “%2”, which Pawdio does not have.").arg(i + 1).arg(b["type"].toString());
                        continue;
                    }
                    if (b["slope"].toString("x1") != u"x1")
                        r.warnings << QStringLiteral("Band %1 used a steeper slope (%2); it was imported as a single filter.").arg(i + 1).arg(b["slope"].toString());
                    bands.append(QJsonObject{{"type", t}, {"freq", b["frequency"].toDouble()}, {"gain", b["gain"].toDouble()}, {"q", b["q"].toDouble(1)}, {"on", !b["mute"].toBool()}, {"ch", split ? side : "all"}});
                }
                if (!split)
                    break;
            }
            r.params = {{"bands", bands}, {"preamp", p["input-gain"].toDouble() + p["output-gain"].toDouble()}};
            if (p["mode"].toString("IIR") != u"IIR")
                r.warnings << "The preset used a linear-phase or FFT equalizer; Pawdio uses minimum-phase IIR filters.";
        } else if (kind == u"limiter") {
            QJsonObject fx = makeEffect("limiter"), q = fx["params"].toObject();
            q["ceiling"] = p["threshold"].toDouble(-1);
            fx["params"] = q;
            r.extra.append(fx);
        } else if (kind == u"compressor") {
            QJsonObject fx = makeEffect("compressor"), q = fx["params"].toObject();
            q["threshold"] = p["threshold"].toDouble(-18); q["ratio"] = p["ratio"].toDouble(3); q["attack"] = p["attack"].toDouble(15);
            q["release"] = p["release"].toDouble(150); q["makeup"] = p["makeup"].toDouble(0);
            fx["params"] = q;
            r.extra.append(fx);
            if (p["mode"].toString("Downward") != u"Downward")
                r.warnings << "The compressor used an upward mode; it was imported as a normal compressor.";
        } else {
            r.warnings << QStringLiteral("“%1” was not imported.").arg(QString(kind).replace(u'_', u' '));
        }
    }
    if (!haveEq && r.extra.isEmpty())
        r.error = "The preset has no equalizer, compressor or limiter that Pawdio can use.";
    return r;
}

ImportResult importPreset(const QByteArray &data)
{
    ImportResult r;
    if (data.size() > 4 * 1024 * 1024) {
        r.error = "The file is too large to be an equalizer preset.";
        return r;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (doc.isObject())
        return importEasyEffects(doc.object());

    static const QHash<QString, QString> types = {{"PK", "peak"}, {"PEQ", "peak"}, {"MODAL", "peak"}, {"LS", "lowshelf"}, {"LSC", "lowshelf"}, {"LSQ", "lowshelf"},
        {"HS", "highshelf"}, {"HSC", "highshelf"}, {"HSQ", "highshelf"}, {"LP", "lowpass"}, {"LPQ", "lowpass"}, {"HP", "highpass"}, {"HPQ", "highpass"}, {"NO", "notch"}, {"BP", "bandpass"}, {"AP", "allpass"}};
    static const QRegularExpression num("([-+]?\\d+(?:[.,]\\d+)?)");
    const auto field = [](const QString &line, const QString &name, double def) {
        const auto m = QRegularExpression("\\b" + name + "\\s+([-+]?\\d+(?:[.,]\\d+)?)", QRegularExpression::CaseInsensitiveOption).match(line);
        return m.hasMatch() ? m.captured(1).replace(u',', u'.').toDouble() : def;
    };
    QJsonArray bands;
    double preamp = 0;
    QString ch = "all";
    bool graphic = false;
    const auto lines = QString::fromUtf8(data).split(u'\n');
    for (const QString &raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty() || line.startsWith(u'#'))
            continue;
        const QString key = line.section(u':', 0, 0).trimmed().toLower(), rest = line.section(u':', 1).trimmed();
        if (key == u"preamp") {
            const auto m = num.match(rest);
            if (ch == u"all")
                preamp += m.hasMatch() ? m.captured(1).replace(u',', u'.').toDouble() : 0;
            else
                r.warnings << "A preamp for a single channel was ignored.";
        } else if (key.startsWith(u"filter")) {
            const QStringList w = rest.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
            if (w.size() < 2)
                continue;
            const QString code = w[1].toUpper(), t = types.value(code);
            if (code == u"NONE")
                continue;
            if (t.isEmpty()) {
                r.warnings << QStringLiteral("Filter type “%1” is not supported and was skipped.").arg(w[1]);
                continue;
            }
            const double freq = field(rest, "Fc", 0);
            if (freq < 5 || freq > 24000) {
                r.warnings << QStringLiteral("A filter without a usable frequency was skipped: %1").arg(line.left(60));
                continue;
            }
            double q = field(rest, "Q", 0);
            if (q <= 0) {
                const double bw = field(rest, "Oct", 0);
                q = bw > 0 ? std::sqrt(std::pow(2, bw)) / (std::pow(2, bw) - 1) : 0.7071;
            }
            bands.append(QJsonObject{{"type", t}, {"freq", freq}, {"gain", field(rest, "Gain", 0)}, {"q", q}, {"on", w[0].toUpper() != u"OFF"}, {"ch", ch}});
        } else if (key == u"channel") {
            const QString c = rest.toUpper();
            ch = c == u"L" || c == u"1" ? "left" : c == u"R" || c == u"2" ? "right" : "all";
            if (ch == u"all" && c != u"ALL" && !(c.contains(u'L') && c.contains(u'R')))
                r.warnings << QStringLiteral("Channel selection “%1” was applied to all channels.").arg(rest);
        } else if (key == u"graphiceq") {
            // Sample the curve at the 31 ISO bands.
            QVector<QPair<double, double>> pts;
            for (const QString &pt : rest.split(u';', Qt::SkipEmptyParts)) {
                const QStringList w = pt.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                if (w.size() == 2 && w[0].toDouble() > 0)
                    pts.append({w[0].toDouble(), w[1].toDouble()});
            }
            if (pts.size() < 2)
                continue;
            graphic = true;
            for (const auto &v : graphicBands(31)) {
                QJsonObject b = v.toObject();
                const double f = b["freq"].toDouble();
                double g = f <= pts.first().first ? pts.first().second : pts.last().second;
                for (int i = 1; i < pts.size(); ++i)
                    if (f > pts[i - 1].first && f <= pts[i].first)
                        g = std::lerp(pts[i - 1].second, pts[i].second, std::log(f / pts[i - 1].first) / std::log(pts[i].first / pts[i - 1].first));
                b["gain"] = std::round(g * 10) / 10;
                b["ch"] = ch;
                bands.append(b);
            }
        } else if (key == u"device" || key == u"stage") {
            continue;
        } else if (line.contains(u':')) {
            r.warnings << QStringLiteral("“%1” is not supported and was skipped.").arg(line.section(u':', 0, 0).left(40));
        }
    }
    if (graphic)
        r.warnings << "The GraphicEQ curve was approximated with 31 third-octave bands.";
    if (bands.size() > 64) {
        while (bands.size() > 64)
            bands.removeLast();
        r.warnings << "Only the first 64 filters were kept.";
    }
    if (bands.isEmpty()) {
        r.error = "No equalizer filters were found in this file.";
        return r;
    }
    r.warnings.removeDuplicates();
    r.params = {{"bands", bands}, {"preamp", preamp}};
    return r;
}

QByteArray exportApo(const QJsonObject &p)
{
    static const QHash<QString, QString> codes = {{"peak", "PK"}, {"lowshelf", "LSC"}, {"highshelf", "HSC"}, {"lowpass", "LPQ"}, {"highpass", "HPQ"}, {"notch", "NO"}, {"bandpass", "BP"}, {"allpass", "AP"}};
    QString s = QStringLiteral("Preamp: %1 dB\n").arg(p["preamp"].toDouble(), 0, 'f', 1), ch = "all";
    int i = 0;
    for (const auto &v : p["bands"].toArray()) {
        const QJsonObject b = v.toObject();
        const QString c = b["ch"].toString("all");
        if (c != ch) {
            s += "Channel: " + QString(c == u"left" ? "L" : c == u"right" ? "R" : "ALL") + '\n';
            ch = c;
        }
        s += QStringLiteral("Filter %1: %2 %3 Fc %4 Hz Gain %5 dB Q %6\n").arg(++i).arg(b["on"].toBool(true) ? "ON" : "OFF", codes.value(b["type"].toString(), "PK"))
                 .arg(b["freq"].toDouble(), 0, 'f', 1).arg(b["gain"].toDouble(), 0, 'f', 1).arg(b["q"].toDouble(1), 0, 'f', 3);
    }
    return s.toUtf8();
}
} // namespace dsp
