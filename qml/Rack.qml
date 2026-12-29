import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import "kit"

// The effects chain as a stack of rack units, played from top to bottom.
ColumnLayout {
    id: rack
    required property var chain
    property var device: null
    property int openRow: -1
    spacing: 4
    RowLayout {
        PawCombo {
            Layout.preferredWidth: 230
            placeholder: qsTr("Add an effect…")
            model: rack.chain.available()
            onActivated: v => { rack.chain.add(v); rack.openRow = rack.chain.find(v) }
        }
        PawLabel { text: rack.chain.count ? qsTr("Sound flows from top to bottom") : qsTr("No effects yet"); small: true; dim: true; Layout.fillWidth: true }
    }
    Repeater {
        model: rack.chain
        PawFrame {
            id: unit
            required property int index
            required property var model
            readonly property bool open: rack.openRow === index
            padding: 5
            Layout.fillWidth: true
            opacity: model.available ? 1 : 0.7
            ColumnLayout {
                width: parent.width
                spacing: 6
                RowLayout {
                    spacing: 6
                    PawButton { compact: true; iconName: "bypass"; checked: unit.model.on; tip: unit.model.on ? qsTr("Turn off") : qsTr("Turn on"); Accessible.name: qsTr("%1 on or off").arg(unit.model.name); onClicked: rack.chain.setEnabled(unit.index, !unit.model.on) }
                    PawLed { on: unit.model.on && unit.model.available && !Processing.bypass; color: Style.good }
                    PawLabel { text: unit.model.name; bold: true; MouseArea { anchors.fill: parent; onClicked: rack.openRow = unit.open ? -1 : unit.index } }
                    PawLabel { text: unit.model.available ? unit.model.blurb : qsTr("Install “%1” to use this effect").arg(unit.model.needs); small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                    PawButton { compact: true; iconName: "up"; enabled: unit.index > 0; tip: qsTr("Move earlier"); onClicked: { rack.chain.moveRow(unit.index, unit.index - 1); rack.openRow = -1 } }
                    PawButton { compact: true; iconName: "down"; enabled: unit.index < rack.chain.count - 1; tip: qsTr("Move later"); onClicked: { rack.chain.moveRow(unit.index, unit.index + 1); rack.openRow = -1 } }
                    PawButton { compact: true; iconName: "reset"; tip: qsTr("Reset to defaults"); onClicked: rack.chain.resetRow(unit.index) }
                    PawButton { compact: true; iconName: "trash"; tip: qsTr("Remove"); onClicked: { rack.openRow = -1; rack.chain.removeAt(unit.index) } }
                    PawButton { compact: true; iconName: unit.open ? "collapse" : "expand"; tip: unit.open ? qsTr("Close") : qsTr("Adjust"); onClicked: rack.openRow = unit.open ? -1 : unit.index }
                }
                Loader {
                    Layout.fillWidth: true
                    active: unit.open
                    visible: active
                    sourceComponent: unit.model.type === "eq" ? eq : knobs
                }
            }
            Component {
                id: eq
                EqEditor { params: unit.model.params; device: rack.device; presets: !rack.device || !rack.device.input; onChanged: (k, v) => rack.chain.setParam(unit.index, k, v) }
            }
            Component {
                id: knobs
                ColumnLayout {
                    Flow {
                        Layout.fillWidth: true
                        spacing: 8
                        Repeater {
                            model: unit.model.specs
                            Item {
                                id: par
                                required property var modelData
                                readonly property var val: unit.model.params[modelData.key]
                                readonly property bool list: modelData.options.length > 0
                                width: list ? 120 : 92; height: knob.implicitHeight
                                PawKnob {
                                    id: knob
                                    anchors.fill: parent
                                    visible: !par.list
                                    label: par.modelData.name; suffix: par.modelData.log ? "" : par.modelData.suffix === ":1" ? ":1" : par.modelData.suffix ? " " + par.modelData.suffix : ""
                                    decimals: par.modelData.log ? 2 : par.modelData.decimals
                                    // Frequencies and times turn on a logarithmic scale.
                                    from: par.modelData.log ? 0 : par.modelData.min; to: par.modelData.log ? 1 : par.modelData.max
                                    readonly property real ratio: par.modelData.log ? par.modelData.max / par.modelData.min : 1
                                    value: par.modelData.log ? Math.log(par.val / par.modelData.min) / Math.log(ratio) : par.val
                                    defaultValue: par.modelData.log ? Math.log(par.modelData.def / par.modelData.min) / Math.log(ratio) : par.modelData.def
                                    onMoved: v => { const x = par.modelData.log ? par.modelData.min * Math.pow(ratio, v) : v, m = Math.pow(10, par.modelData.decimals); rack.chain.setParam(unit.index, par.modelData.key, Math.round(x * m) / m) }
                                    opacity: par.modelData.log ? 1 : 1
                                }
                                PawLabel { visible: par.modelData.log; anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } mono: true; text: Number(par.val).toFixed(par.modelData.decimals) + " " + par.modelData.suffix
                                    Rectangle { anchors { fill: parent; leftMargin: -14; rightMargin: -14 } color: Style.window; z: -1 } }
                                ColumnLayout {
                                    visible: par.list
                                    anchors.verticalCenter: parent.verticalCenter
                                    width: parent.width
                                    PawLabel { text: par.modelData.name }
                                    PawCombo { Layout.fillWidth: true; model: par.modelData.options.map((o, i) => ({text: o, value: i})); value: Math.round(par.val); onActivated: v => rack.chain.setParam(unit.index, par.modelData.key, v) }
                                }
                            }
                        }
                    }
                    RowLayout {
                        visible: unit.model.type === "convolver"
                        PawButton { iconName: "import"; text: qsTr("Choose impulse response…"); onClicked: irDialog.open() }
                        PawLabel { id: irText; Layout.fillWidth: true; elide: Text.ElideMiddle; small: true; text: { const f = unit.model.params.file; return f ? Processing.inspectImpulse("file://" + encodeURI(f)).text : qsTr("No file chosen: this effect does nothing yet") } }
                    }
                    FileDialog { id: irDialog; title: qsTr("Impulse response"); nameFilters: [qsTr("Audio files (*.wav *.flac *.aif *.aiff *.irs)"), qsTr("All files (*)")]
                        onAccepted: { const r = Processing.inspectImpulse(selectedFile); if (r.ok) rack.chain.setParam(unit.index, "file", r.path); else irText.text = r.text } }
                }
            }
        }
    }
}
