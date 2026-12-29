import QtQuick
import QtQuick.Layouts
import Pawdio
import "kit"
import "."

Page {
    id: page
    readonly property var dev: Audio.output
    readonly property bool multi: dev !== null && dev.channels.length > 2
    readonly property var up: Processing.upmix
    property string chosen: dev && dev.channels.length ? dev.channels[0] : ""
    SpeakerTest { id: tester; device: page.dev }
    onVisibleChanged: if (!visible) tester.stop()

    Banner {
        Layout.fillWidth: true; iconName: "warning"
        text: page.dev && !Processing.canProcess ? qsTr("The default output is “%1”, a virtual device. Choose a hardware output to use these settings.").arg(page.dev.label) : ""
        action: qsTr("Choose output"); onTriggered: Shell.openCenter("devices")
    }
    PawFrame {
        title: qsTr("Stereo sound on surround speakers")
        visible: page.multi
        enabled: Processing.canProcess
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            spacing: 6
            Flow {
                Layout.fillWidth: true
                spacing: page.availableWidth < 600 ? 2 : 4
                Repeater { model: SurroundModes.list
                    PawButton { required property var modelData; compact: page.availableWidth < 720; padding: compact ? 2 : 8; text: modelData.text; checked: Processing.upmixMode === modelData.value; onClicked: Processing.upmixMode = modelData.value } }
            }
            PawLabel { text: SurroundModes.about(Processing.upmixMode); small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        }
    }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: 6
            SpeakerMap {
                id: map
                Layout.fillWidth: true
                device: page.dev
                tester: tester
                selected: page.chosen
                onPicked: c => page.chosen = c
                inView: {
                    // Read the scroll position so the mapped coordinates update.
                    page.contentItem.contentY
                    const top = mapToItem(page, 0, 0).y
                    return top < page.height && top + height > 0
                }
            }
            RowLayout {
                PawButton { compact: map.width < 400; iconName: "play"; text: qsTr("Test all, one by one"); enabled: page.dev !== null; onClicked: tester.playAll() }
                PawButton { compact: map.width < 400; iconName: "stop"; text: qsTr("Stop"); enabled: tester.channel !== ""; onClicked: tester.stop() }
                PawLabel { text: qsTr("Quiet noise, under −18 dBFS"); small: true; dim: true; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            }
        }
        PawFrame {
            id: one
            readonly property var cfg: Processing.speakers[page.chosen] || ({})
            secondary: true
            title: Audio.channelName(page.chosen) || qsTr("Speaker")
            enabled: Processing.canProcess && page.chosen !== ""
            Layout.preferredWidth: 220
            Layout.maximumWidth: 220
            Layout.alignment: Qt.AlignTop
            ColumnLayout {
                width: parent.width
                spacing: 6
                RowLayout {
                    PawKnob { label: qsTr("Level"); suffix: " dB"; decimals: 1; from: -20; to: 12; stepSize: 0.5; defaultValue: 0; value: one.cfg.gain || 0; onMoved: v => Processing.setSpeaker(page.chosen, "gain", v); Layout.fillWidth: true }
                    PawKnob { label: qsTr("Delay"); suffix: " ms"; decimals: 1; from: 0; to: 50; stepSize: 0.5; defaultValue: 0; value: one.cfg.delay || 0; onMoved: v => Processing.setSpeaker(page.chosen, "delay", v); Layout.fillWidth: true }
                }
                PawLabel { text: qsTr("%1 ms is about %2 m closer").arg((one.cfg.delay || 0).toFixed(1)).arg(((one.cfg.delay || 0) * 0.343).toFixed(2)); visible: (one.cfg.delay || 0) > 0; small: true; dim: true }
                PawCheck { text: qsTr("Mute this speaker"); checked: one.cfg.mute === true; onToggled: Processing.setSpeaker(page.chosen, "mute", !one.cfg.mute) }
                PawCheck { text: qsTr("Invert polarity"); checked: one.cfg.invert === true; onToggled: Processing.setSpeaker(page.chosen, "invert", !one.cfg.invert) }
                PawLabel { text: qsTr("Heard it somewhere else?"); small: true }
                PawCombo {
                    Layout.fillWidth: true
                    placeholder: qsTr("Swap with…")
                    tip: qsTr("Pick the speaker that actually made the noise")
                    model: page.dev ? page.dev.channels.filter(c => c !== page.chosen).map(c => ({text: Audio.channelName(c), value: c})) : []
                    onActivated: v => Processing.swapSpeakers(page.chosen, v)
                }
                PawButton { text: qsTr("Reset all speakers"); iconName: "reset"; enabled: Processing.speakersModified; onClicked: Processing.resetSpeakers(); Layout.fillWidth: true }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("%1: fine tuning").arg(SurroundModes.name(Processing.upmixMode))
        visible: page.multi && Processing.upmixMode !== "off" && Processing.upmixMode !== "matrix"
        enabled: Processing.canProcess
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            Flow {
                Layout.fillWidth: true
                spacing: 6
                component Up: PawKnob { property string key; width: parent.width >= 696 ? 72 : 88; value: page.up[key]; onMoved: v => Processing.setUpmixParam(key, v) }
                component Level: Up { suffix: " dB"; from: -30; to: 6; stepSize: 0.5; decimals: 1; defaultValue: -3; value: Math.max(-30, page.up[key]); onMoved: v => Processing.setUpmixParam(key, v <= -29.9 ? -90 : v) }
                Level { key: "front"; label: qsTr("Front") }
                Level { key: "center"; label: qsTr("Center") }
                Up { key: "centerExtract"; label: qsTr("Voice focus"); from: 0; to: 1; stepSize: 0.05; decimals: 2; tip: qsTr("How much of the sound shared by left and right leaves the front pair for the center") }
                Level { key: "rear"; label: qsTr("Rear") }
                Up { key: "separation"; label: qsTr("Ambience"); from: 0; to: 1; stepSize: 0.05; decimals: 2; tip: qsTr("0: rears repeat their front speaker. 1: rears play only what differs between left and right") }
                Up { key: "rearDelay"; label: qsTr("Rear delay"); suffix: " ms"; from: 0; to: 50; stepSize: 1; decimals: 0; defaultValue: 12 }
                Up { key: "rearCutoff"; label: qsTr("Rear treble"); suffix: " Hz"; from: 2000; to: 20000; stepSize: 500; decimals: 0; defaultValue: 7000 }
                Level { key: "lfe"; label: qsTr("Subwoofer"); visible: page.dev && page.dev.channels.includes("LFE") }
                Up { key: "crossover"; label: qsTr("Sub below"); suffix: " Hz"; from: 40; to: 200; stepSize: 5; decimals: 0; defaultValue: 80; visible: page.dev && page.dev.channels.includes("LFE") }
            }
            RowLayout {
                PawCheck { text: qsTr("Invert the right rear"); tip: qsTr("Opposite polarity widens the ambience on some setups"); checked: page.up.rearInvert === true; onToggled: Processing.setUpmixParam("rearInvert", !page.up.rearInvert) }
                Item { Layout.fillWidth: true }
                PawButton { text: qsTr("Reset this mode"); iconName: "reset"; enabled: Processing.upmixModified; onClicked: Processing.resetUpmix() }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Channel matrix")
        visible: page.multi && Processing.upmixMode !== "off"
        enabled: Processing.canProcess
        Layout.fillWidth: true
        GridLayout {
            id: grid
            readonly property bool editable: Processing.upmixMode === "matrix"
            // A hidden frame takes its width from this grid. Measure the viewport to avoid a layout cycle.
            readonly property bool stacked: page.multi && page.dev.channels.length * 92 + 42 > page.availableWidth - 2 * Style.pad
            rows: stacked ? -1 : 3
            columns: stacked ? 3 : -1
            flow: stacked ? GridLayout.LeftToRight : GridLayout.TopToBottom
            columnSpacing: 6
            PawLabel { text: "" }
            PawLabel { text: qsTr("Left") }
            PawLabel { text: qsTr("Right") }
            Repeater {
                model: page.dev ? page.dev.channels.length * 3 : 0
                Item {
                    id: cell
                    required property int index
                    readonly property string ch: page.dev.channels[Math.floor(index / 3)] || ""
                    readonly property int part: index % 3
                    readonly property real gain: part && Processing.matrix[ch] ? Processing.matrix[ch][part - 1] : 0
                    implicitWidth: 86; implicitHeight: 24
                    PawLabel { anchors.centerIn: parent; visible: cell.part === 0; text: cell.ch; bold: true }
                    PawLabel { anchors.centerIn: parent; visible: cell.part > 0 && !grid.editable; text: cell.gain.toFixed(2); mono: true; dim: Math.abs(cell.gain) < 0.005 }
                    PawNumber { anchors.fill: parent; visible: cell.part > 0 && grid.editable; from: -2; to: 2; decimals: 2; stepSize: 0.05; value: cell.gain; tip: qsTr("Gain into %1. Negative values invert.").arg(Audio.channelName(cell.ch)); onMoved: v => Processing.setMatrixCell(cell.ch, cell.part - 1, v) }
                }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Bass management")
        visible: page.dev !== null && page.dev.channels.includes("LFE")
        enabled: Processing.canProcess
        Layout.fillWidth: true
        RowLayout {
            width: parent.width
            PawCheck { text: qsTr("Small speakers: send their bass to the subwoofer"); checked: Processing.bassRedirect; onToggled: Processing.setBass(!Processing.bassRedirect, Processing.bassCrossover); tip: qsTr("Applies to all sound. Leave this off if your receiver already does it.") }
            Item { Layout.fillWidth: true }
            PawNumber { enabled: Processing.bassRedirect; from: 40; to: 200; suffix: " Hz"; value: Processing.bassCrossover; onMoved: v => Processing.setBass(true, v) }
        }
    }
    PawFrame {
        title: qsTr("Surround recordings on this stereo output")
        visible: page.dev !== null && !page.multi
        enabled: Processing.canProcess
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            readonly property var down: Processing.downmix
            id: downBox
            PawCheck { text: qsTr("Use my own mix"); checked: downBox.down.enabled; tip: qsTr("Off: PipeWire's standard downmix"); onToggled: Processing.setDownmixParam("enabled", !downBox.down.enabled) }
            RowLayout {
                enabled: downBox.down.enabled
                PawKnob { label: qsTr("Center (voices)"); suffix: " dB"; from: -20; to: 6; decimals: 1; stepSize: 0.5; defaultValue: -3; value: downBox.down.center; onMoved: v => Processing.setDownmixParam("center", v) }
                PawKnob { label: qsTr("Surrounds"); suffix: " dB"; from: -30; to: 6; decimals: 1; stepSize: 0.5; defaultValue: -3; value: downBox.down.surround; onMoved: v => Processing.setDownmixParam("surround", v) }
                PawKnob { label: qsTr("Subwoofer"); suffix: " dB"; from: -30; to: 6; decimals: 1; stepSize: 0.5; defaultValue: -30; value: Math.max(-30, downBox.down.lfe); onMoved: v => Processing.setDownmixParam("lfe", v <= -29.9 ? -90 : v) }
                ColumnLayout {
                    PawCheck { text: qsTr("Prevent clipping"); checked: downBox.down.normalize; tip: qsTr("Lowers the whole mix so it can never overload"); onToggled: Processing.setDownmixParam("normalize", !downBox.down.normalize) }
                    PawCheck { text: qsTr("Mono"); checked: downBox.down.mono; onToggled: Processing.setDownmixParam("mono", !downBox.down.mono) }
                }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Protection")
        enabled: Processing.canProcess
        Layout.fillWidth: true
        PawCheck { text: qsTr("Keep processed sound below clipping"); checked: Processing.protect; tip: qsTr("A look-ahead limiter at −0.3 dBFS after everything else. Adds 3 ms."); onToggled: Processing.protect = !Processing.protect }
    }
}
