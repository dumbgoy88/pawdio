import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import Pawdio
import "kit"

// Response graph with draggable bands. `params` is {bands, preamp}.
ColumnLayout {
    id: ed
    property var params: ({bands: [], preamp: 0})
    property var device: null
    property bool presets: true
    signal changed(string key, var value)
    property int sel: 0
    property string side: "all"
    property bool analyzer: false
    property string message: ""
    readonly property var bands: params.bands || []
    readonly property var band: bands[sel] || null
    readonly property real range: 18
    spacing: 6

    function xOf(f) { return Math.log10(f / 20) / 3 * plot.width }
    function fOf(x) { return 20 * Math.pow(1000, Math.max(0, Math.min(1, x / plot.width))) }
    function yOf(db) { return plot.height / 2 - db / range * plot.height / 2 }
    function hasGain(b) { return ["peak", "lowshelf", "highshelf"].includes(b.type) }
    function handleY(b) {
        // Drag in band gain space. The curve includes the other filters too.
        return Math.max(8, Math.min(plot.height - 8, yOf(hasGain(b) ? b.gain + (params.preamp || 0) : 0)))
    }
    function setBand(i, change) {
        const l = bands.map(b => Object.assign({}, b))
        Object.assign(l[i], change)
        ed.changed("bands", l)
    }
    function pathFor(side) {
        const r = Processing.response(params, side, 160), out = []
        for (let i = 0; i < r.length; ++i) out.push(Qt.point(i / (r.length - 1) * plot.width, Math.max(-4, Math.min(plot.height + 4, yOf(r[i])))))
        return out
    }
    readonly property bool splitSides: bands.some(b => b.ch && b.ch !== "all")
    readonly property real suggestion: Processing.suggestedPreamp(params)
    SpectrumTap { id: tap; device: ed.device; running: ed.analyzer && ed.visible }

    PawFrame {
        sunken: true; padding: 3
        Layout.fillWidth: true
        Layout.preferredHeight: 210
        Item {
            id: plot
            anchors.fill: parent
            clip: true
            Repeater { model: [-12, -6, 0, 6, 12]
                Item { required property int modelData; y: Math.round(ed.yOf(modelData)); width: plot.width
                    Rectangle { width: parent.width; height: 1; color: Style.textDim; opacity: modelData ? 0.15 : 0.45 }
                    PawLabel { text: (modelData > 0 ? "+" : "") + modelData; small: true; dim: true; x: 2; y: 1 } } }
            Repeater { model: [50, 100, 200, 500, 1000, 2000, 5000, 10000]
                Item { required property int modelData; x: Math.round(ed.xOf(modelData)); height: plot.height
                    Rectangle { width: 1; height: parent.height; color: Style.textDim; opacity: 0.15 }
                    PawLabel { text: modelData >= 1000 ? modelData / 1000 + "k" : modelData; small: true; dim: true; x: 2; y: plot.height - height } } }
            // Spectrum: thin segmented bars, like the display on a rack unit.
            Repeater { model: ed.analyzer ? 80 : 0
                Rectangle { required property int index; x: index * plot.width / 80; width: Math.max(1, plot.width / 80 - 1); color: Style.good; opacity: 0.35
                    height: Math.max(0, ((tap.bins[index] ?? -100) + 90) / 90 * plot.height); y: plot.height - height } }
            Canvas {
                id: curve
                anchors.fill: parent
                readonly property var p: ed.params
                onPChanged: requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const c = getContext("2d"); c.reset()
                    const draw = (side, color) => {
                        const pts = ed.pathFor(side)
                        c.strokeStyle = color
                        c.lineWidth = 2
                        c.beginPath()
                        pts.forEach((q, i) => i ? c.lineTo(q.x, q.y) : c.moveTo(q.x, q.y))
                        c.stroke()
                        // Join each handle to the same frequency on the displayed polyline.
                        if (pts.length < 2 || !plot.width) return
                        c.lineWidth = 1
                        c.beginPath()
                        for (const band of ed.bands) {
                            if (band.on === false || (band.ch && band.ch !== "all" && band.ch !== side)) continue
                            const x = ed.xOf(band.freq)
                            const t = Math.max(0, Math.min(pts.length - 1, x * (pts.length - 1) / plot.width))
                            const i = Math.min(Math.floor(t), pts.length - 2)
                            const y = pts[i].y + (t - i) * (pts[i + 1].y - pts[i].y)
                            c.moveTo(Math.round(x) + 0.5, ed.handleY(band))
                            c.lineTo(Math.round(x) + 0.5, y)
                        }
                        c.stroke()
                    }
                    if (ed.splitSides) { draw("right", Style.bad); draw("left", Style.gold) } else draw("all", Style.gold)
                }
            }
            MouseArea { anchors.fill: parent; onDoubleClicked: m => {
                if (ed.bands.length >= 64) return
                ed.changed("bands", ed.bands.concat([{type: "peak", freq: Math.round(ed.fOf(m.x)), gain: Math.round((plot.height / 2 - m.y) / (plot.height / 2) * ed.range * 2) / 2, q: 1.4, on: true, ch: "all"}])); ed.sel = ed.bands.length - 1 } }
            Repeater {
                model: ed.bands.length
                Rectangle {
                    id: dot
                    required property int index
                    readonly property var b: ed.bands[index] || ({freq: 1000, gain: 0, on: true, type: "peak"})
                    readonly property bool hasGain: ed.hasGain(b)
                    width: ed.bands.length <= 16 ? 16 : 10
                    height: width
                    x: Math.round(Math.max(0, Math.min(plot.width - width, ed.xOf(b.freq) - width / 2)))
                    y: Math.round(ed.handleY(b) - height / 2)
                    color: ed.sel === index ? Style.accent : Style.raised
                    border.color: ed.sel === index ? Style.gold : Style.dark ? Style.bevelLight : Style.bevelDark
                    opacity: b.on === false ? 0.45 : 1
                    PawLabel { anchors.centerIn: parent; text: dot.index + 1; small: true; color: ed.sel === dot.index ? Style.accentText : Style.text; visible: ed.bands.length <= 16 }
                    MouseArea {
                        anchors { fill: parent; margins: -4 }
                        cursorShape: Qt.SizeAllCursor
                        preventStealing: true
                        onPressed: ed.sel = dot.index
                        onDoubleClicked: ed.setBand(dot.index, {gain: 0})
                        onPositionChanged: m => {
                            const p = mapToItem(plot, m.x, m.y), ch = {}
                            if (!(m.modifiers & Qt.ShiftModifier)) ch.freq = Math.round(ed.fOf(p.x))
                            if (dot.hasGain) ch.gain = Math.max(-ed.range, Math.min(ed.range, Math.round(((plot.height / 2 - p.y) / (plot.height / 2) * ed.range - (ed.params.preamp || 0)) * 10) / 10))
                            ed.setBand(dot.index, ch)
                        }
                        onWheel: w => ed.setBand(dot.index, {q: Math.max(0.1, Math.min(20, Math.round(dot.b.q * (w.angleDelta.y > 0 ? 1.12 : 0.89) * 100) / 100))})
                    }
                }
            }
        }
    }
    GridLayout {
        columns: ed.width >= 668 ? 2 : 1
        rowSpacing: 4; columnSpacing: 6
        RowLayout {
            spacing: 4
            PawButton { compact: true; iconName: "minus"; tip: qsTr("Remove band %1").arg(ed.sel + 1); enabled: ed.band !== null; onClicked: { ed.changed("bands", ed.bands.filter((b, i) => i !== ed.sel)); ed.sel = Math.max(0, ed.sel - 1) } }
            PawLabel { text: ed.band ? qsTr("Band %1").arg(ed.sel + 1) : qsTr("No band"); Layout.preferredWidth: 56 }
            PawButton { compact: true; iconName: "plus"; tip: qsTr("Add a band. You can also double-click the graph."); enabled: ed.bands.length < 64; onClicked: { ed.changed("bands", ed.bands.concat([{type: "peak", freq: 1000, gain: 0, q: 1.4, on: true, ch: "all"}])); ed.sel = ed.bands.length - 1 } }
            PawCheck { text: qsTr("On"); enabled: ed.band !== null; checked: ed.band !== null && ed.band.on !== false; onToggled: ed.setBand(ed.sel, {on: ed.band.on === false}) }
            PawCombo {
                Layout.preferredWidth: 116; enabled: ed.band !== null; tip: qsTr("Filter type")
                model: [{text: qsTr("Peak"), value: "peak"}, {text: qsTr("Low shelf"), value: "lowshelf"}, {text: qsTr("High shelf"), value: "highshelf"}, {text: qsTr("Low-pass"), value: "lowpass"}, {text: qsTr("High-pass"), value: "highpass"}, {text: qsTr("Notch"), value: "notch"}, {text: qsTr("Band-pass"), value: "bandpass"}]
                value: ed.band ? ed.band.type : ""; onActivated: v => ed.setBand(ed.sel, {type: v})
            }
        }
        RowLayout {
            spacing: 4
            Layout.fillWidth: true
            PawNumber { enabled: ed.band !== null; from: 20; to: 20000; suffix: " Hz"; stepSize: Math.max(1, Math.round(value * 0.02)); value: ed.band ? ed.band.freq : 1000; tip: qsTr("Frequency"); onMoved: v => ed.setBand(ed.sel, {freq: v}) }
            PawNumber { enabled: ed.band !== null; from: -30; to: 30; decimals: 1; stepSize: 0.5; suffix: " dB"; value: ed.band ? ed.band.gain : 0; tip: qsTr("Gain"); onMoved: v => ed.setBand(ed.sel, {gain: v}) }
            PawNumber { enabled: ed.band !== null; from: 0.1; to: 30; decimals: 2; stepSize: 0.1; value: ed.band ? ed.band.q : 1; tip: qsTr("Q: higher is narrower"); onMoved: v => ed.setBand(ed.sel, {q: v}) }
            PawCombo {
                Layout.preferredWidth: 100; Layout.fillWidth: true; enabled: ed.band !== null; tip: qsTr("Which channels hear this band")
                model: [{text: qsTr("Linked"), value: "all", icon: "link"}, {text: qsTr("Left"), value: "left"}, {text: qsTr("Right"), value: "right"}]
                value: ed.band ? (ed.band.ch || "all") : "all"; onActivated: v => ed.setBand(ed.sel, {ch: v})
            }
        }
    }
    RowLayout {
        spacing: 6
        PawLabel { text: qsTr("Preamp") }
        PawNumber { from: -24; to: 12; decimals: 1; stepSize: 0.5; suffix: " dB"; value: ed.params.preamp || 0; onMoved: v => ed.changed("preamp", v) }
        PawButton {
            compact: true
            readonly property bool risky: (ed.params.preamp || 0) > ed.suggestion + 0.05
            iconName: risky ? "warning" : "check"
            text: risky ? qsTr("Use %1 dB").arg(ed.suggestion.toFixed(1)) : qsTr("Headroom is fine")
            tip: qsTr("With %1 dB of preamp the loudest boost stays below full scale").arg(ed.suggestion.toFixed(1))
            onClicked: ed.changed("preamp", ed.suggestion)
        }
        Item { Layout.fillWidth: true }
        PawCheck { text: qsTr("Analyzer"); checked: ed.analyzer; onToggled: ed.analyzer = !ed.analyzer }
        PawCombo { implicitWidth: 104; placeholder: qsTr("Layout…"); tip: qsTr("Replace all bands with a flat graphic layout"); model: [5, 10, 15, 31].map(n => ({text: qsTr("%1 bands").arg(n), value: n})); onActivated: v => { ed.sel = 0; ed.changed("bands", Processing.graphicBands(v)) } }
    }
    RowLayout {
        visible: ed.presets
        spacing: 4
        PawCombo {
            id: pick
            Layout.fillWidth: true
            placeholder: qsTr("Load a preset…")
            model: Processing.upmix, Processing.eqPresets().map(p => ({text: p.name, value: p.name, icon: p.builtin ? "eq" : "star"}))
            onActivated: v => { const p = Processing.eqPresets().find(x => x.name === v); ed.sel = 0; ed.changed("bands", p.eq.bands); ed.changed("preamp", p.eq.preamp); nameField.text = p.builtin ? "" : v }
        }
        PawField { id: nameField; placeholder: qsTr("Preset name"); implicitWidth: ed.width < 600 ? 100 : 120 }
        PawButton { compact: true; iconName: "save"; tip: qsTr("Save these bands as a preset"); enabled: nameField.text.trim() !== ""; onClicked: Processing.saveEqPreset(nameField.text, ed.params) }
        PawButton { compact: true; iconName: "trash"; tip: qsTr("Delete this saved preset"); enabled: Processing.eqPresets().some(p => !p.builtin && p.name === nameField.text); onClicked: { Processing.deleteEqPreset(nameField.text); nameField.text = "" } }
        PawButton { compact: true; iconName: "import"; text: qsTr("Import"); tip: qsTr("AutoEQ, Equalizer APO or EasyEffects preset"); onClicked: openFile.open() }
        PawButton { compact: true; iconName: "export"; text: qsTr("Export"); tip: qsTr("Save as an Equalizer APO file"); onClicked: saveFile.open() }
    }
    Banner { Layout.fillWidth: true; text: ed.message; action: qsTr("OK"); onTriggered: ed.message = "" }
    FileDialog { id: openFile; title: qsTr("Import equalizer preset"); nameFilters: [qsTr("Presets (*.txt *.json)"), qsTr("All files (*)")]; onAccepted: ed.message = Processing.importEq(selectedFile).message }
    FileDialog { id: saveFile; title: qsTr("Export equalizer"); fileMode: FileDialog.SaveFile; defaultSuffix: "txt"; nameFilters: [qsTr("Equalizer APO (*.txt)")]; onAccepted: ed.message = Processing.exportEq(ed.params, selectedFile) || qsTr("Saved.") }
}
