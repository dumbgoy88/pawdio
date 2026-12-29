// Pure logic: preset import, EQ maths, graph building, identity, placement, settings.
#include "app/store.h"
#include "core/appid.h"
#include "core/placement.h"
#include "dsp/eq.h"
#include "dsp/graph.h"
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QTest>

using namespace dsp;

class Unit : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void autoEq()
    {
        const auto r = importPreset("Preamp: -6.8 dB\nFilter 1: ON PK Fc 21 Hz Gain 6.7 dB Q 1.100\nFilter 2: ON LSC Fc 105 Hz Gain -2.6 dB Q 0.70\nFilter 3: OFF HSC Fc 10000 Hz Gain 2 dB Q 0.7\n");
        QVERIFY(r.ok());
        const auto b = r.params["bands"].toArray();
        QCOMPARE(b.size(), 3);
        QCOMPARE(r.params["preamp"].toDouble(), -6.8);
        QCOMPARE(b[0].toObject()["type"].toString(), "peak");
        QCOMPARE(b[1].toObject()["type"].toString(), "lowshelf");
        QCOMPARE(b[2].toObject()["on"].toBool(), false);
        QVERIFY(r.warnings.isEmpty());
    }
    void apoWarnings()
    {
        const auto r = importPreset("Preamp: -3,5 dB\r\nChannel: L\r\nFilter: ON PK Fc 1000 Hz Gain 3 dB BW Oct 1\r\nInclude: other.txt\r\nFilter: ON IIR Order 2\r\n");
        QVERIFY(r.ok());
        QCOMPARE(r.params["preamp"].toDouble(), -3.5);
        const auto b = r.params["bands"].toArray()[0].toObject();
        QCOMPARE(b["ch"].toString(), "left");
        QVERIFY(qAbs(b["q"].toDouble() - 1.414) < 0.01);
        QCOMPARE(r.warnings.size(), 2);
    }
    void graphicEq()
    {
        const auto r = importPreset("GraphicEQ: 20 -6; 1000 0; 20000 6");
        QVERIFY(r.ok());
        QCOMPARE(r.params["bands"].toArray().size(), 31);
        QVERIFY(!r.warnings.isEmpty());
    }
    void easyEffects()
    {
        const auto r = importPreset("{\"output\":{\"plugins_order\":[\"equalizer#0\",\"limiter#0\",\"crystalizer#0\"],\"limiter#0\":{\"threshold\":-2},\"equalizer#0\":{\"input-gain\":-4,\"output-gain\":0,\"mode\":\"IIR\",\"split-channels\":false,\"left\":{\"band0\":{\"type\":\"Bell\",\"frequency\":100,\"gain\":4,\"q\":1.5,\"slope\":\"x1\",\"mute\":false},\"band1\":{\"type\":\"Resonance\",\"frequency\":100,\"gain\":4,\"q\":1.5}}}}}");
        QVERIFY(r.ok());
        QCOMPARE(r.params["bands"].toArray().size(), 1);
        QCOMPARE(r.extra.size(), 1);
        QCOMPARE(r.warnings.size(), 2);
    }
    void rejectsGarbage()
    {
        QVERIFY(!importPreset("").ok());
        QVERIFY(!importPreset("{}").ok());
        QVERIFY(!importPreset("hello world").ok());
        QVERIFY(!importPreset(QByteArray(1000, '\xff')).ok());
        QVERIFY(!importPreset("Filter 1: ON PK Fc -5 Hz Gain x").ok());
    }
    void exportRoundTrip()
    {
        const auto a = importPreset("Preamp: -4.0 dB\nFilter 1: ON PK Fc 100 Hz Gain 3 dB Q 2\nChannel: R\nFilter 2: ON HSC Fc 8000 Hz Gain -2 dB Q 0.7\n");
        const auto b = importPreset(exportApo(a.params));
        QCOMPARE(b.params, a.params);
        QVERIFY(b.warnings.isEmpty());
    }
    void headroom()
    {
        QCOMPARE(suggestedPreamp(graphicBands(10)), 0.0);
        const QJsonArray up{QJsonObject{{"type", "peak"}, {"freq", 1000}, {"gain", 6}, {"q", 1}}};
        QVERIFY(qAbs(suggestedPreamp(up) + 6) < 0.15);
        const QJsonArray right{QJsonObject{{"type", "peak"}, {"freq", 1000}, {"gain", 6}, {"q", 1}, {"ch", "right"}}};
        QVERIFY(qAbs(suggestedPreamp(right) + 6) < 0.15);
        const QJsonArray down{QJsonObject{{"type", "peak"}, {"freq", 1000}, {"gain", -6}, {"q", 1}}};
        QCOMPARE(suggestedPreamp(down), 0.0);
    }
    void modeSwitchIsLive()
    {
        // Every surround mode shares one topology, so changing mode never rebuilds the chain.
        const QStringList out{"FL", "FR", "FC", "LFE", "RL", "RR"};
        QString sig;
        for (const QString &m : upmixModes()) {
            const QString s = buildUpmix(upmixPreset(m), out).signature();
            if (sig.isEmpty()) sig = s;
            QCOMPARE(s, sig);
        }
    }
    void upmixHeadroom()
    {
        // Full-scale mono input must not overload any single speaker by more than 3 dB.
        for (const QString &m : upmixModes())
            for (const auto &g : upmixMatrix(upmixPreset(m), {"FL", "FR", "FC", "LFE", "RL", "RR"}))
                QVERIFY2(qAbs(g.first + g.second) <= 1.42, qPrintable(m));
    }
    void missingPlugins()
    {
        const Caps none;
        const QJsonObject o{{"chain", QJsonArray{makeEffect("compressor"), makeEffect("reverb"), makeEffect("preamp"), makeEffect("unknown")}}};
        const Graph g = buildMain(o, {"FL", "FR"}, none);
        QCOMPARE(g.skipped, (QStringList{"compressor", "reverb"}));
        for (const auto &n : g.nodes)
            QCOMPARE(n.type, QStringLiteral("builtin")); // protection falls back to a clamp
        QCOMPARE(g.outputs.size(), 2);
    }
    void graphsAreWellFormed()
    {
        Caps all{true, true, true};
        for (const QStringList &pos : {QStringList{"MONO"}, {"FL", "FR"}, {"FL", "FR", "LFE"}, {"FL", "FR", "RL", "RR"}, {"FL", "FR", "FC", "LFE", "RL", "RR", "SL", "SR"}})
            for (const auto &e : effects()) {
                const Graph g = buildMain({{"chain", QJsonArray{makeEffect(e.type)}}, {"bassRedirect", true}, {"speakers", QJsonObject{{pos[0], QJsonObject{{"gain", -3}}}}}}, pos, all);
                QCOMPARE(g.inputs.size(), pos.size());
                QCOMPARE(g.outputs.size(), pos.size());
                QCOMPARE(QSet<QString>(g.outputs.begin(), g.outputs.end()).size(), pos.size());
                QSet<QString> names, fed;
                for (const auto &n : g.nodes) { QVERIFY(!names.contains(n.name)); names.insert(n.name); }
                for (const auto &l : g.links) {
                    QVERIFY(names.contains(l.first.section(':', 0, 0)) && names.contains(l.second.section(':', 0, 0)));
                    QVERIFY2(!fed.contains(l.second), "an input is fed twice");
                    fed.insert(l.second);
                    QVERIFY2(!g.outputs.contains(l.first), "a graph output also feeds a filter");
                }
            }
    }
    void hostileParameters()
    {
        const QJsonObject fx{{"type", "preamp"}, {"enabled", true}, {"params", QJsonObject{{"gain", 9999}}}};
        for (const auto &v : buildMain({{"chain", QJsonArray{fx}}}, {"FL", "FR"}, {}).controls())
            QVERIFY(v <= dbToGain(18) + 1e-9);
        const QJsonObject inj{{"type", "convolver"}, {"params", QJsonObject{{"file", "/x\" } evil = {"}}}};
        QCOMPARE(buildMain({{"chain", QJsonArray{inj}}}, {"FL"}, {}).skipped, QStringList{"convolver"});
    }
    void identity_data()
    {
        QTest::addColumn<QVariantMap>("props");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("name");
        using M = QVariantMap;
        QTest::newRow("firefox") << M{{"application.name", "Firefox"}, {"application.process.binary", "firefox-bin"}} << "firefox" << "Firefox";
        QTest::newRow("alsa") << M{{"application.name", "PipeWire ALSA [fooyin]"}, {"application.process.binary", "fooyin"}} << "fooyin" << "Fooyin";
        QTest::newRow("proton") << M{{"application.name", "Hades.exe"}, {"application.process.binary", "wine64-preloader"}} << "wine:hades.exe" << "Hades";
        QTest::newRow("electron") << M{{"application.name", "Cool App"}, {"application.process.binary", "electron"}} << "cool-app" << "Cool App";
        QTest::newRow("discord") << M{{"application.name", "WEBRTC VoiceEngine"}, {"application.process.binary", "Discord"}} << "discord" << "Discord";
        QTest::newRow("flatpak") << M{{"application.name", "mpv"}, {"application.id", "io.mpv.Mpv"}} << "io.mpv.mpv" << "Mpv";
        QTest::newRow("empty") << M{} << "unknown" << "Unknown application";
    }
    void identity()
    {
        QFETCH(QVariantMap, props);
        const AppIdentity id = identifyApp(props);
        QTEST(id.key, "key");
        QTEST(id.name, "name");
    }
    void eventSounds()
    {
        QVERIFY(identifyApp({{"media.role", "event"}, {"application.name", "Plasma"}}).event);
        QVERIFY(!identifyApp({{"media.role", "Music"}, {"application.name", "x"}}).event);
    }
    void placement_data()
    {
        QTest::addColumn<QRect>("screen");
        QTest::addColumn<QPoint>("icon");
        QTest::addColumn<Qt::Edge>("edge");
        QTest::newRow("bottom") << QRect(0, 0, 2560, 1440) << QPoint(1800, 1420) << Qt::BottomEdge;
        QTest::newRow("top") << QRect(0, 0, 1920, 1080) << QPoint(1700, 12) << Qt::TopEdge;
        QTest::newRow("left") << QRect(0, 0, 1920, 1080) << QPoint(20, 700) << Qt::LeftEdge;
        QTest::newRow("right") << QRect(0, 0, 1920, 1080) << QPoint(1900, 700) << Qt::RightEdge;
        QTest::newRow("corner") << QRect(0, 0, 1920, 1080) << QPoint(1905, 1065) << Qt::BottomEdge;
        QTest::newRow("second monitor") << QRect(2560, 0, 1920, 1080) << QPoint(3900, 1060) << Qt::BottomEdge;
        QTest::newRow("negative origin") << QRect(-1920, 200, 1920, 1080) << QPoint(-40, 1265) << Qt::BottomEdge;
        QTest::newRow("small") << QRect(0, 0, 640, 480) << QPoint(630, 470) << Qt::BottomEdge;
    }
    void placement()
    {
        QFETCH(QRect, screen);
        QFETCH(QPoint, icon);
        for (double scale : {1.0, 1.25, 1.5, 2.0}) { // logical sizes shrink as scaling grows
            const QRect s(screen.topLeft(), screen.size() / (scale > 1.5 && screen.width() < 1000 ? 1 : scale));
            const QPoint p(s.left() + (icon.x() - screen.left()) * s.width() / screen.width(), s.top() + (icon.y() - screen.top()) * s.height() / screen.height());
            const QSize size(372, std::min(440, s.height() - 80)); // the shell caps the height the same way
            const Placement at = placePopup(s, p, size);
            QTEST(at.edge, "edge");
            QVERIFY(at.pos.x() >= 0 && at.pos.y() >= 0);
            QVERIFY(at.pos.x() + size.width() <= s.width() && at.pos.y() + size.height() <= s.height());
        }
    }
    void iconPosition()
    {
        // A real desk: 1440p at 100%, and a 4K TV at 200% to its right with the panel.
        const QList<ScreenInfo> desk{{QRect(0, 0, 2560, 1440), 1}, {QRect(2560, 0, 1920, 1080), 2}};
        const IconSpot tv = locateIcon(desk, {5396, 2110}); // as sent by Plasma 6.8
        QCOMPARE(tv.screen, 1);
        QCOMPARE(tv.pos, QPoint(3978, 1055));
        QCOMPARE(locateIcon(desk, {3978, 1055}).pos, QPoint(3978, 1055)); // logical, from other trays
        QCOMPARE(locateIcon(desk, {2300, 1420}).screen, 0);
        QCOMPARE(locateIcon(desk, {9000, 9000}).screen, -1);
        // The scaled screen on the left: its physical range overlaps its neighbour.
        const QList<ScreenInfo> swapped{{QRect(0, 0, 1920, 1080), 2}, {QRect(1920, 0, 2560, 1440), 1}};
        QCOMPARE(locateIcon(swapped, {3000, 2110}).screen, 0);
        QCOMPARE(locateIcon(swapped, {3000, 1425}).screen, 1);
    }
    void storeUndoAndRepair()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("config.json");
        {
            Store s(path);
            s.write("processing", QJsonObject{{"a", 1}}, "First");
            s.write("processing", QJsonObject{{"a", 2}}, "Drag");
            s.write("processing", QJsonObject{{"a", 3}}, "Drag"); // merged
            QCOMPARE(s.undoText(), "Drag");
            s.undo();
            QCOMPARE(s.section("processing")["a"].toInt(), 1);
            s.settings()->insert("scrollStep", 7);
            s.setApp("firefox", "volume", 0.5);
        }
        {
            Store s(path);
            QCOMPARE(s.section("processing")["a"].toInt(), 1);
            QCOMPARE(s.app("firefox")["volume"].toDouble(), 0.5);
            QVERIFY(s.warning().isEmpty());
        }
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{ broken");
        f.close();
        Store s(path);
        QVERIFY(!s.warning().isEmpty());
        QCOMPARE(s.setting("scrollStep").toInt(), 5);
        QCOMPARE(QDir(dir.path()).entryList({"*.damaged-*"}).size(), 1);
    }
};
QTEST_GUILESS_MAIN(Unit)
#include "unit.moc"
