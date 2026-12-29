import QtQuick
import QtQuick.Layouts
import Pawdio
import "kit"

// Device picker, large volume slider, mute, percentage and level.
ColumnLayout {
    id: strip
    required property var device
    property bool input: false
    property bool metering: visible
    property alias meter: meter
    spacing: 4
    LevelMeter { id: meter; source: strip.device; running: strip.metering && Settings.showMeters && strip.device !== null && (strip.input || Audio.playing); perChannel: !strip.input }

    RowLayout {
        spacing: 4
        PawCombo {
            Layout.fillWidth: true
            placeholder: strip.input ? qsTr("No microphone") : qsTr("No output device")
            tip: strip.input ? qsTr("Recording device") : qsTr("Playback device")
            model: (strip.input ? Audio.inputs : Audio.outputs).map(d => ({text: d.label, value: d.name, icon: d.kind}))
            value: strip.device ? strip.device.name : ""
            onActivated: v => Audio.device(v).makeDefault()
        }
        PawLabel { visible: strip.device !== null; text: strip.device ? strip.device.layout : ""; small: true; dim: true }
    }
    RowLayout {
        spacing: 6
        enabled: strip.device !== null
        PawButton {
            iconName: strip.input ? (checked ? "mic-mute" : "mic") : (checked ? "speaker-mute" : "speaker")
            checked: strip.device ? strip.device.muted : false
            tip: checked ? qsTr("Unmute") : qsTr("Mute")
            onClicked: strip.device.muted = !strip.device.muted
        }
        PawSlider {
            Layout.fillWidth: true
            implicitHeight: 28
            handleSize: 18
            from: 0
            to: strip.device ? Math.min(strip.device.limit, Math.max(1, Settings.maxVolume / 100)) : 1
            stepSize: Settings.scrollStep / 100
            defaultValue: strip.device ? strip.device.volume : 0  // no surprise jump on a stray double click
            markAt: to > 1 ? 1 : NaN
            value: strip.device ? strip.device.volume : 0
            muted: strip.device ? strip.device.muted : false
            onMoved: v => strip.device.volume = v
            Accessible.name: strip.input ? qsTr("Microphone volume") : qsTr("Master volume")
        }
        PawFrame {
            sunken: true
            padding: 5
            Layout.preferredWidth: 52
            PawLabel {
                width: parent.width
                text: strip.device ? Math.round(strip.device.volume * 100) + "%" : "–"
                mono: true
                horizontalAlignment: Text.AlignRight
                color: !strip.device || strip.device.muted ? Style.textDim : strip.device.volume > 1 ? Style.bad : Style.gold
            }
        }
    }
    PawMeter {
        Layout.fillWidth: true
        implicitHeight: 9
        visible: Settings.showMeters
        segments: 40
        level: meter.level; peak: meter.peak; clip: meter.clip
    }
}
