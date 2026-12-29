import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import "kit"
import "."

Page {
    id: page
    property string sel: Profiles.current
    property string message: ""
    readonly property var info: Profiles.list, Profiles.details(sel)
    Banner { Layout.fillWidth: true; text: page.message; action: qsTr("OK"); onTriggered: page.message = "" }
    RowLayout {
        Layout.fillWidth: true
        spacing: 8
        PawFrame {
            title: qsTr("Profiles")
            Layout.preferredWidth: Math.min(222, page.availableWidth * 0.32)
            Layout.maximumWidth: Layout.preferredWidth
            Layout.alignment: Qt.AlignTop
            ColumnLayout {
                width: parent.width
                spacing: 6
                PawFrame {
                    sunken: true
                    padding: 4
                    Layout.fillWidth: true
                    Accessible.role: Accessible.List
                    Accessible.name: qsTr("Profiles")
                    Column {
                        width: parent.width
                        Repeater {
                            model: Profiles.list
                            PawButton {
                                id: line
                                required property var modelData
                                width: parent.width
                                listRow: true
                                leftPadding: 28
                                text: modelData.text
                                checked: page.sel === modelData.value
                                Accessible.role: Accessible.ListItem
                                Accessible.selected: checked
                                onClicked: page.sel = modelData.value
                                onDoubleClicked: Profiles.select(modelData.value)
                                PawLed {
                                    x: 9
                                    anchors.verticalCenter: parent.verticalCenter
                                    on: line.modelData.value === Profiles.current
                                    color: Style.good
                                    tip: on ? qsTr("In use") : ""
                                }
                            }
                        }
                    }
                }
                RowLayout {
                    PawField { id: newName; placeholder: qsTr("New profile"); Layout.fillWidth: true; onAccepted: add.clicked() }
                    PawButton { id: add; compact: true; iconName: "plus"; tip: qsTr("Create from the current settings"); onClicked: { page.sel = Profiles.create(newName.text); newName.text = "" } }
                    PawButton { compact: true; iconName: "import"; tip: qsTr("Import a profile"); onClicked: openFile.open() }
                }
            }
        }
        PawFrame {
            secondary: true
            title: page.info.name || ""
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            ColumnLayout {
                width: parent.width
                spacing: 6
                PawLabel { text: page.info.about || ""; visible: text !== ""; wrapMode: Text.WordWrap; Layout.fillWidth: true }
                PawLabel { Layout.fillWidth: true; wrapMode: Text.WordWrap; small: true; dim: true
                    text: qsTr("Effects: %1\nSurround: %2").arg((page.info.effects || []).join(", ") || qsTr("none")).arg(SurroundModes.name(page.info.upmix)) }
                Flow {
                    Layout.fillWidth: true
                    spacing: 4
                    PawButton { text: page.sel === Profiles.current && Profiles.modified ? qsTr("Go back to saved") : qsTr("Use this profile"); iconName: "check"; enabled: page.sel !== Profiles.current || Profiles.modified; onClicked: Profiles.select(page.sel) }
                    PawButton { text: qsTr("Save current sound here"); iconName: "save"; enabled: Profiles.modified || page.sel !== Profiles.current; onClicked: Profiles.update(page.sel) }
                }
                PawLabel { text: qsTr("Also store"); bold: true }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    Repeater {
                        model: [{k: "output", t: qsTr("Output device")}, {k: "input", t: qsTr("Microphone")}, {k: "volume", t: qsTr("Volume")}, {k: "apps", t: qsTr("Application rules")}, {k: "mic", t: qsTr("Microphone effects")}, {k: "speakers", t: qsTr("Speaker adjustments")}]
                        PawCheck { required property var modelData; text: modelData.t; checked: page.info.parts ? page.info.parts[modelData.k] === true : false; onToggled: Profiles.include(page.sel, modelData.k, !(page.info.parts[modelData.k] === true)) }
                    }
                }
                PawSeparator { Layout.fillWidth: true }
                RowLayout {
                    PawField { id: nameEdit; text: page.info.name || ""; Layout.fillWidth: true; onAccepted: Profiles.rename(page.sel, text) }
                    PawButton { compact: true; text: qsTr("Rename"); onClicked: Profiles.rename(page.sel, nameEdit.text) }
                    PawButton { compact: true; text: qsTr("Duplicate"); onClicked: page.sel = Profiles.duplicate(page.sel) }
                    PawButton { compact: true; iconName: "export"; tip: qsTr("Export to a file"); onClicked: saveFile.open() }
                    PawButton { compact: true; iconName: "reset"; visible: page.info.builtin === true; enabled: page.info.edited === true; tip: qsTr("Restore the original"); onClicked: Profiles.resetBuiltin(page.sel) }
                    PawButton { compact: true; iconName: "trash"; visible: page.info.builtin !== true; tip: qsTr("Delete"); onClicked: { const id = page.sel; page.sel = Profiles.current === id ? "unprocessed" : Profiles.current; Profiles.remove(id) } }
                }
            }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Switch automatically")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            spacing: 4
            PawCheck { text: qsTr("Follow these rules"); checked: Settings.autoRules; onToggled: Settings.autoRules = !Settings.autoRules }
            PawLabel { text: qsTr("First match wins. Your choice lasts until a new rule matches. When none match, the previous profile returns."); small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Repeater {
                model: Profiles.rules
                RowLayout {
                    id: rule
                    required property var modelData
                    required property int index
                    readonly property bool now: Profiles.activeRule === Profiles.describe(modelData) && Profiles.activeRule !== ""
                    PawCheck { checked: rule.modelData.enabled !== false; Accessible.name: qsTr("Rule enabled"); onToggled: Profiles.setRule(rule.index, "enabled", rule.modelData.enabled === false) }
                    PawLed { on: rule.now; color: Style.good; tip: on ? qsTr("Active now") : "" }
                    PawLabel { text: Profiles.describe(rule.modelData); elide: Text.ElideRight; Layout.fillWidth: true }
                    PawCombo { model: Profiles.list; value: rule.modelData.profile; onActivated: v => Profiles.setRule(rule.index, "profile", v) }
                    PawButton { compact: true; iconName: "up"; enabled: rule.index > 0; tip: qsTr("Higher priority"); onClicked: Profiles.moveRule(rule.index, rule.index - 1) }
                    PawButton { compact: true; iconName: "down"; enabled: rule.index < Profiles.rules.length - 1; tip: qsTr("Lower priority"); onClicked: Profiles.moveRule(rule.index, rule.index + 1) }
                    PawButton { compact: true; iconName: "trash"; tip: qsTr("Delete rule"); onClicked: Profiles.removeRule(rule.index) }
                }
            }
            PawSeparator { Layout.fillWidth: true }
            GridLayout {
                columns: what.visible && page.availableWidth < 680 ? 1 : 2
                Layout.fillWidth: true
                RowLayout {
                    Layout.fillWidth: true
                    PawLabel { text: qsTr("When") }
                    PawCombo { id: when; value: "headphones"; Layout.preferredWidth: 198; onActivated: v => { value = v; what.value = undefined }
                        model: [{text: qsTr("headphones are in use"), value: "headphones"}, {text: qsTr("sound plays on"), value: "output"}, {text: qsTr("this is connected:"), value: "connected"}, {text: qsTr("this is playing:"), value: "playing"}, {text: qsTr("this is open:"), value: "running"}] }
                    PawCombo {
                        id: what
                        visible: when.value !== "headphones"
                        Layout.fillWidth: true
                        onActivated: v => value = v
                        model: {
                            if (when.value === "output") return Audio.outputs.map(d => ({text: d.label, value: d.name, icon: d.kind}))
                            if (when.value === "connected") return Audio.outputs.concat(Audio.inputs).map(d => ({text: d.label, value: d.name, icon: d.kind}))
                            const l = []
                            for (let i = 0; i < Audio.apps.count; ++i) { const a = Audio.apps.data(Audio.apps.index(i, 0), Qt.UserRole); if (a && !a.event) l.push({text: a.label, value: a.key, icon: "app"}) }
                            return l
                        }
                    }
                    Item { Layout.fillWidth: when.value === "headphones" }
                }
                RowLayout {
                    Layout.alignment: Qt.AlignRight
                    PawLabel { text: qsTr("use") }
                    PawCombo { id: which; model: Profiles.list; value: "headphones"; onActivated: v => value = v }
                    PawButton { iconName: "plus"; text: qsTr("Add"); enabled: when.value === "headphones" || what.value !== undefined; onClicked: Profiles.addRule(when.value, when.value === "headphones" ? "" : what.value, which.value) }
                }
            }
        }
    }
    FileDialog { id: openFile; title: qsTr("Import profile"); nameFilters: [qsTr("Pawdio profiles (*.pawdio *.json)"), qsTr("All files (*)")]; onAccepted: { const r = Profiles.importFrom(selectedFile); page.message = r.message; if (r.ok) page.sel = r.id } }
    FileDialog { id: saveFile; title: qsTr("Export profile"); fileMode: FileDialog.SaveFile; defaultSuffix: "pawdio"; nameFilters: [qsTr("Pawdio profiles (*.pawdio)")]; onAccepted: page.message = Profiles.exportTo(page.sel, selectedFile) || qsTr("Saved.") }
}
