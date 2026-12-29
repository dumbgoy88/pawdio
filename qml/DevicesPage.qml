import QtQuick
import QtQuick.Layouts
import "kit"

Page {
    id: page
    property string selected: Audio.output ? Audio.output.name : ""
    property bool advanced: false

    Banner {
        Layout.fillWidth: true
        iconName: "warning"
        text: Audio.foreignProcessor ? qsTr("Sound currently passes through “%1”, which Pawdio does not manage. Pawdio's own processing applies when a hardware output is the default.").arg(Audio.foreignProcessor) : ""
    }

    component DeviceList: PawFrame {
        id: group
        property var devices: []
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            spacing: 4
            Repeater {
                model: group.devices
                ColumnLayout {
                    id: entry
                    required property var modelData
                    readonly property var dev: modelData
                    readonly property bool open: page.selected === dev.name
                    visible: !dev.isVirtual || page.advanced || dev.isDefault
                    Layout.fillWidth: true
                    spacing: 4
                    RowLayout {
                        spacing: 6
                        PawButton { compact: true; iconName: entry.dev.isDefault ? "check" : entry.dev.kind; checked: entry.dev.isDefault
                            tip: entry.dev.isDefault ? qsTr("This is the default") : qsTr("Use %1 by default").arg(entry.dev.label); onClicked: entry.dev.makeDefault() }
                        PawIcon { name: entry.dev.kind; size: 16 }
                        ColumnLayout {
                            spacing: 0
                            Layout.preferredWidth: 220; Layout.maximumWidth: 220
                            PawLabel { text: entry.dev.label; bold: entry.dev.isDefault; elide: Text.ElideRight; Layout.fillWidth: true }
                            PawLabel { text: [entry.dev.layout, entry.dev.format, entry.dev.isVirtual ? qsTr("virtual") : ""].filter(x => x).join(" · "); small: true; dim: true; elide: Text.ElideRight; Layout.fillWidth: true }
                        }
                        PawSlider { Layout.fillWidth: true; from: 0; to: Math.min(entry.dev.limit, Math.max(1, Settings.maxVolume / 100)); value: entry.dev.volume; muted: entry.dev.muted; stepSize: 0.05
                            defaultValue: entry.dev.volume; onMoved: v => entry.dev.volume = v; Accessible.name: qsTr("%1 volume").arg(entry.dev.label) }
                        PawLabel { text: Math.round(entry.dev.volume * 100) + "%"; mono: true; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight }
                        PawButton { compact: true; iconName: entry.dev.muted ? "speaker-mute" : "speaker"; checked: entry.dev.muted; tip: qsTr("Mute"); onClicked: entry.dev.muted = !entry.dev.muted }
                        PawButton { compact: true; iconName: entry.open ? "up" : "down"; tip: qsTr("Device settings"); onClicked: page.selected = entry.open ? "" : entry.dev.name }
                    }
                    Loader {
                        Layout.fillWidth: true
                        Layout.leftMargin: 30
                        active: entry.open
                        visible: active
                        sourceComponent: PawFrame {
                            sunken: true
                            GridLayout {
                                width: parent.width
                                columns: 2
                                columnSpacing: 10; rowSpacing: 6
                                PawLabel { text: qsTr("Name") }
                                RowLayout {
                                    PawField { id: nameField; Layout.fillWidth: true; text: entry.dev.label; onAccepted: entry.dev.rename(text) }
                                    PawButton { compact: true; iconName: "check"; tip: qsTr("Save name"); onClicked: entry.dev.rename(nameField.text) }
                                    PawButton { compact: true; iconName: "reset"; tip: qsTr("Use the original name"); onClicked: { entry.dev.rename(""); nameField.text = entry.dev.label } }
                                    PawButton { compact: true; iconName: entry.dev.favorite ? "star" : "star-off"; checked: entry.dev.favorite; tip: qsTr("Favorite: list first"); onClicked: entry.dev.favorite = !entry.dev.favorite }
                                }
                                PawLabel { text: qsTr("Mode"); visible: modeBox.visible }
                                PawCombo { id: modeBox; Layout.fillWidth: true; visible: model.length > 0; model: entry.dev.profiles; value: entry.dev.profile; tip: qsTr("Speaker layout and connector of this device"); onActivated: v => entry.dev.profile = v }
                                PawLabel { text: qsTr("Connector"); visible: portBox.visible }
                                PawCombo { id: portBox; Layout.fillWidth: true; visible: model.length > 1; model: entry.dev.ports; value: entry.dev.port; onActivated: v => entry.dev.port = v }
                                PawLabel { text: qsTr("Balance"); visible: entry.dev.channels.length > 1 }
                                RowLayout {
                                    visible: entry.dev.channels.length > 1
                                    PawLabel { text: qsTr("L"); small: true }
                                    PawSlider { Layout.fillWidth: true; centered: true; from: -1; to: 1; stepSize: 0.05; defaultValue: 0; markAt: 0; value: entry.dev.balance; onMoved: v => entry.dev.balance = v; Accessible.name: qsTr("Balance") }
                                    PawLabel { text: qsTr("R"); small: true }
                                }
                                PawLabel { text: qsTr("Volume limit") ; visible: !entry.dev.input }
                                PawNumber { visible: !entry.dev.input; from: 5; to: 150; value: entry.dev.limit * 100; suffix: "%"; tip: qsTr("This device never plays louder than this"); onMoved: v => entry.dev.limit = v / 100 }
                                PawLabel { text: qsTr("Channels"); visible: entry.dev.channels.length > 2 }
                                Flow {
                                    Layout.fillWidth: true
                                    visible: entry.dev.channels.length > 2
                                    spacing: 12
                                    Repeater {
                                        model: entry.dev.channels.length > 2 ? entry.dev.channels : []
                                        Column {
                                            id: chan
                                            required property string modelData
                                            required property int index
                                            PawLabel { text: chan.modelData; small: true; anchors.horizontalCenter: parent.horizontalCenter }
                                            PawSlider { vertical: true; height: 90; anchors.horizontalCenter: parent.horizontalCenter; from: 0; to: 1; stepSize: 0.05; defaultValue: entry.dev.volume; value: entry.dev.channelVolumes[chan.index] || 0
                                                onMoved: v => entry.dev.setChannelVolume(chan.index, v); Accessible.name: Audio.channelName(chan.modelData) }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            PawLabel { visible: group.devices.length === 0; text: qsTr("None connected"); dim: true }
        }
    }
    DeviceList { title: qsTr("Playback"); devices: Audio.outputs }
    DeviceList { secondary: true; title: qsTr("Recording"); devices: Audio.inputs }

    PawFrame {
        secondary: true
        title: qsTr("Play on several outputs at once")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            PawLabel { text: qsTr("Tick two or more outputs to create a combined stereo device. Devices with different clocks are kept in step by resampling."); small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Flow {
                Layout.fillWidth: true
                spacing: 10
                Repeater {
                    model: Audio.outputs.filter(d => !d.isVirtual || Processing.combine.includes(d.name))
                    PawCheck {
                        required property var modelData
                        text: modelData.label
                        checked: Processing.combine.includes(modelData.name)
                        onToggled: Processing.combine = Processing.combine.includes(modelData.name) ? Processing.combine.filter(x => x !== modelData.name) : Processing.combine.concat([modelData.name])
                    }
                }
            }
            PawButton { visible: Audio.device("pawdio_everywhere") !== null && Processing.combine.length > 1; text: qsTr("Use the combined output"); iconName: "route"; onClicked: Audio.device("pawdio_everywhere").makeDefault() }
        }
    }
    PawFrame {
        secondary: true
        title: qsTr("Advanced")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            PawCheck { text: qsTr("Show virtual devices and hardware modes"); checked: page.advanced; onToggled: page.advanced = !page.advanced }
            Repeater {
                model: page.advanced ? Audio.cards : []
                RowLayout {
                    required property var modelData
                    PawLabel { text: modelData.label; elide: Text.ElideRight; Layout.preferredWidth: 240 }
                    PawCombo { Layout.fillWidth: true; model: modelData.profiles; value: modelData.profile; onActivated: v => Audio.setCardProfile(modelData.index, v) }
                }
            }
            RoutingView { visible: page.advanced; Layout.fillWidth: true }
        }
    }
}
