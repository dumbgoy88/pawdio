import QtQuick
import QtQuick.Layouts
import "kit"

// What plays where, in words: application, then processing, then device.
ColumnLayout {
    id: view
    spacing: 3
    PawSeparator { Layout.fillWidth: true }
    PawLabel { text: qsTr("Signal path"); bold: true }
    Repeater {
        model: Audio.apps
        ColumnLayout {
            id: item
            required property var model
            Layout.fillWidth: true
            visible: model.app.streams.length > 0
            spacing: 0
            Repeater {
                model: item.model.app.streams
                RowLayout {
                    id: line
                    required property var modelData
                    readonly property bool processed: modelData.device === "" && Processing.status.active === true
                    spacing: 6
                    PawLed { on: line.modelData.active; color: Style.good }
                    PawLabel { text: item.model.app.label; Layout.preferredWidth: 130; elide: Text.ElideRight }
                    PawIcon { name: "play"; size: 10; color: Style.textDim }
                    PawLabel { text: line.processed ? qsTr("Pawdio (%1)").arg(Processing.status.stages.map(s => ({main: qsTr("effects"), stereo: qsTr("surround"), surround: qsTr("downmix")})[s]).reverse().join(" + ")) : qsTr("untouched")
                        dim: !line.processed; Layout.preferredWidth: 190; elide: Text.ElideRight }
                    PawIcon { name: "play"; size: 10; color: Style.textDim }
                    PawLabel { text: { const d = line.processed ? Audio.output : Audio.device(line.modelData.device); return d ? d.label : qsTr("not connected") } Layout.fillWidth: true; elide: Text.ElideRight }
                }
            }
        }
    }
}
