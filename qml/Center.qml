import QtQuick
import QtQuick.Layouts
import QtQuick.Window
import Pawdio
import "kit"

Window {
    id: win
    objectName: "center"
    width: 900
    height: 640
    minimumWidth: 720
    minimumHeight: 480
    color: Style.window
    title: qsTr("Pawdio")
    readonly property var pages: ["mixer", "devices", "surround", "effects", "profiles", "microphone", "settings"]
    property int page: Math.max(0, Math.min(pages.length - 1, Settings.lastPage))
    onPageChanged: Settings.lastPage = page
    function show(name) { const i = pages.indexOf(name); if (i >= 0) page = i }
    Component.onCompleted: show(Shell.pendingPage())
    Connections { target: Shell; function onPageRequested(name) { win.show(name) } }
    Binding { target: Style; property: "showMascot"; value: Settings.showMascot }
    Binding { target: Style; property: "reducedMotion"; value: !Settings.animations }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: Store.undo() }
    Shortcut { sequences: [StandardKey.Close]; onActivated: win.close() }
    Repeater { model: win.pages.length; Item { required property int index; Shortcut { sequence: "Ctrl+" + (parent.index + 1); onActivated: win.page = parent.index } } }

    ColumnLayout {
        anchors { fill: parent; margins: 8 }
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 8
            ColumnLayout {
                Layout.fillHeight: true
                Layout.preferredWidth: 132
                Layout.maximumWidth: 132
                spacing: 8
                PawTabs {
                    Layout.fillWidth: true
                    vertical: true
                    currentIndex: win.page
                    onActivated: i => win.page = i
                    model: [{text: qsTr("Mixer"), icon: "speaker"}, {text: qsTr("Devices"), icon: "route"}, {text: qsTr("Surround"), icon: "surround"}, {text: qsTr("Effects"), icon: "eq"},
                            {text: qsTr("Profiles"), icon: "profile"}, {text: qsTr("Microphone"), icon: "mic"}, {text: qsTr("Settings"), icon: "settings"}]
                }
                Item { Layout.fillHeight: true }
                ColumnLayout {
                    visible: Settings.showMascot && win.pages[win.page] !== "surround"
                    Layout.fillWidth: true
                    spacing: 6
                    ListeningSeat {
                        id: seat
                        Layout.alignment: Qt.AlignHCenter
                        size: win.height < 520 ? 64 : 128
                        mood: win.pages[win.page] === "microphone" ? "headset" : Audio.output && Audio.output.muted ? "muted" : !Audio.playing ? "sleepy"
                              : Processing.active && Processing.upmixMode !== "off" ? "excited" : "listening"
                    }
                    PawFrame {
                        sunken: true; padding: 4
                        Layout.fillWidth: true
                        Row {
                            anchors.centerIn: parent
                            spacing: 5
                            PawIcon { name: "paw"; size: 14; color: Style.gold; Accessible.ignored: true }
                            PawLabel {
                                small: true
                                text: seat.mood === "sleepy" ? qsTr("Pip is napping")
                                    : seat.mood === "headset" ? qsTr("Ready to talk")
                                    : seat.mood === "muted" ? qsTr("Sound is muted")
                                    : seat.mood === "excited" ? qsTr("Surround sound!")
                                    : qsTr("Pip is listening")
                            }
                        }
                    }
                }
            }
            Loader {
                visible: win.visible && win.visibility !== Window.Minimized
                Layout.fillWidth: true
                Layout.fillHeight: true
                source: ["MixerPage.qml", "DevicesPage.qml", "SurroundPage.qml", "EffectsPage.qml", "ProfilesPage.qml", "MicPage.qml", "SettingsPage.qml"][win.page]
            }
        }
        PawFrame {
            Layout.fillWidth: true
            sunken: true
            padding: 4
            RowLayout {
                width: parent.width
                spacing: 8
                PawLed { on: Processing.active; color: Processing.error ? Style.bad : Style.good }
                PawLabel {
                    small: true; Layout.fillWidth: true; elide: Text.ElideRight
                    text: Store.warning || Processing.error || (Processing.bypass ? qsTr("Processing is bypassed") : Processing.active
                        ? qsTr("Processing on · %1 · adds %2 ms").arg(Profiles.currentName).arg(Processing.latency.toFixed(0)) : qsTr("No processing · sound goes straight to the device"))
                }
                PawButton { compact: true; iconName: "undo"; text: qsTr("Undo"); enabled: Store.canUndo; tip: Store.undoText; onClicked: Store.undo() }
                PawButton { compact: true; iconName: "bypass"; text: qsTr("Bypass"); checked: Processing.bypass; tip: qsTr("Compare with unprocessed sound"); onClicked: Processing.bypass = !Processing.bypass }
            }
        }
    }
}
