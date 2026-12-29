import QtQuick
import QtQuick.Layouts
import "kit"

Page {
    id: page
    PawFrame {
        title: qsTr("Microphone")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            MasterStrip { Layout.fillWidth: true; input: true; device: Audio.input; metering: page.visible }
            RowLayout {
                PawCheck { text: qsTr("Hear myself"); checked: Processing.monitor; enabled: Audio.input !== null; tip: qsTr("Plays the unprocessed microphone on the output. Use headphones: speakers can howl."); onToggled: Processing.monitor = !Processing.monitor }
                PawIcon { name: "warning"; size: 16; visible: Processing.monitor && Audio.output !== null && !Audio.output.headphones; color: Style.warn }
                PawLabel { visible: Processing.monitor && Audio.output !== null && !Audio.output.headphones; text: qsTr("Speakers near the microphone can cause feedback"); small: true; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Recording now")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            PawLabel { visible: Audio.recorders.count === 0; text: qsTr("No application is using a microphone"); dim: true }
            Repeater {
                model: Audio.recorders
                RowLayout {
                    id: rec
                    required property var model
                    spacing: 6
                    PawLed { on: rec.model.app.active; color: Style.bad; tip: on ? qsTr("Recording") : qsTr("Paused") }
                    Image { source: Shell.iconSource(rec.model.app.icon); sourceSize: Qt.size(22, 22) }
                    PawLabel { text: rec.model.app.label; Layout.fillWidth: true; elide: Text.ElideRight }
                    PawCombo { Layout.preferredWidth: 220; tip: qsTr("Which microphone it hears"); model: [{text: qsTr("Default microphone"), value: ""}].concat(Audio.inputs.map(d => ({text: d.label, value: d.name, icon: "mic"}))); value: rec.model.app.output; onActivated: v => rec.model.app.output = v }
                    PawButton { compact: true; iconName: rec.model.app.muted ? "mic-mute" : "mic"; checked: rec.model.app.muted; tip: qsTr("Mute the microphone for this application only"); onClicked: rec.model.app.muted = !rec.model.app.muted }
                }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Microphone effects")
        Layout.fillWidth: true
        enabled: Audio.input !== null
        ColumnLayout {
            width: parent.width
            PawLabel { text: qsTr("Applications hear the processed microphone while any effect is on."); small: true; dim: true }
            Rack { Layout.fillWidth: true; chain: Processing.micChain; device: Audio.input }
        }
    }
}
