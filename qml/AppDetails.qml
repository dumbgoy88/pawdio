import QtQuick
import QtQuick.Layouts
import "kit"

ColumnLayout {
    id: box
    required property var app
    signal done()
    property bool renaming: false
    property bool merging: false
    spacing: 4

    function outputs() {
        const l = [{text: qsTr("Default output"), value: "", icon: "speaker"}]
        for (const d of Audio.outputs) l.push({text: d.label, value: d.name, icon: d.kind})
        if (box.app.output && !l.some(x => x.value === box.app.output))
            l.push({text: qsTr("(not connected)"), value: box.app.output, icon: "unlink", enabled: false})
        return l
    }

    Repeater {
        model: box.app.streams.length > 1 ? box.app.streams : []
        RowLayout {
            required property var modelData
            spacing: 6
            PawLed { on: modelData.active; color: Style.good; tip: modelData.active ? qsTr("Playing") : qsTr("Paused") }
            PawLabel { text: modelData.title || modelData.label; small: true; elide: Text.ElideRight; Layout.preferredWidth: 90; Layout.maximumWidth: 160; Layout.fillWidth: true }
            PawSlider {
                Layout.fillWidth: true; Layout.preferredWidth: 90
                from: 0; to: Math.max(1, Settings.maxVolume / 100); defaultValue: 1; stepSize: 0.05
                value: modelData.volume; muted: modelData.muted
                onMoved: v => modelData.volume = v
                Accessible.name: qsTr("Volume of %1").arg(modelData.title)
            }
            PawButton { compact: true; iconName: modelData.muted ? "speaker-mute" : "speaker"; checked: modelData.muted; onClicked: modelData.muted = !modelData.muted; tip: qsTr("Mute this stream") }
        }
    }
    RowLayout {
        visible: !box.app.event
        spacing: 4
        PawCombo { Layout.fillWidth: true; Layout.minimumWidth: 80; model: box.outputs(); value: box.app.output; tip: qsTr("Where %1 plays").arg(box.app.label); onActivated: v => box.app.output = v }
        PawCombo {
            Layout.fillWidth: true; Layout.minimumWidth: 80
            tip: qsTr("How Pawdio processes %1").arg(box.app.label)
            model: [{text: qsTr("All processing"), value: ""}, {text: qsTr("No surround fill"), value: "noupmix"}, {text: qsTr("Unprocessed"), value: "direct"}]
            value: box.app.processing
            onActivated: v => box.app.processing = v
        }
    }
    RowLayout {
        visible: !box.app.event && !box.renaming && !box.merging
        spacing: 4
        PawButton { compact: true; iconName: "star"; checked: box.app.pinned; tip: box.app.pinned ? qsTr("Stop keeping this in the list") : qsTr("Always keep this in the list"); onClicked: box.app.pinned = !box.app.pinned }
        PawButton { compact: true; text: box.app.hidden ? qsTr("Show") : qsTr("Hide"); tip: qsTr("Hidden applications appear under “Hidden” in the control center"); onClicked: box.app.hidden = !box.app.hidden }
        PawButton { compact: true; text: qsTr("Rename"); onClicked: box.renaming = true }
        PawButton { compact: true; text: qsTr("Same as…"); tip: qsTr("Group with another application when Pawdio guessed wrong"); onClicked: box.merging = true }
        Item { Layout.fillWidth: true }
        PawButton { compact: true; iconName: "reset"; enabled: box.app.remembered; tip: qsTr("Forget everything remembered about %1").arg(box.app.label); onClicked: box.app.resetRules() }
    }
    RowLayout {
        visible: box.renaming
        spacing: 4
        PawField { id: nameField; Layout.fillWidth: true; text: box.app.label; onAccepted: { box.app.rename(text); box.renaming = false } }
        PawButton { compact: true; iconName: "check"; tip: qsTr("Save name"); onClicked: { box.app.rename(nameField.text); box.renaming = false } }
        PawButton { compact: true; iconName: "close"; tip: qsTr("Cancel"); onClicked: box.renaming = false }
    }
    RowLayout {
        visible: box.merging
        spacing: 4
        PawCombo {
            Layout.fillWidth: true
            placeholder: qsTr("This is really…")
            model: {
                const l = []
                for (let i = 0; i < Audio.apps.count; ++i) {
                    const a = Audio.apps.data(Audio.apps.index(i, 0), Qt.UserRole)
                    if (a && a.key !== box.app.key && !a.event) l.push({text: a.label, value: a.key})
                }
                return l
            }
            onActivated: v => box.app.mergeInto(v)
        }
        PawButton { compact: true; iconName: "close"; tip: qsTr("Cancel"); onClicked: box.merging = false }
    }
}
