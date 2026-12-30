import QtQuick
import QtQuick.Dialogs
import QtQuick.Layouts
import "kit"

Page {
    id: page
    property string find: ""
    property string report: ""
    RowLayout {
        PawIcon { name: "search"; size: 16 }
        PawField { placeholder: qsTr("Find a setting"); Layout.fillWidth: true; onEdited: t => page.find = t.toLowerCase() }
    }
    component Row: RowLayout {
        id: r
        property string label
        property string help: ""
        default property alias control: slot.data
        readonly property bool wanted: page.find === "" || (label + " " + help).toLowerCase().includes(page.find)
        visible: wanted
        spacing: 10
        ColumnLayout {
            spacing: 0
            Layout.fillWidth: true
            PawLabel { text: r.label; Layout.fillWidth: true }
            PawLabel { text: r.help; visible: text !== ""; small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        }
        Item { id: slot; implicitWidth: childrenRect.width; implicitHeight: childrenRect.height }
    }
    component Toggle: Row { id: t; property string key; PawCheck { checked: Settings[t.key]; Accessible.name: t.label; onToggled: Settings[t.key] = !Settings[t.key] } }
    component Group: PawFrame {
        default property alias rows: col.data
        Layout.fillWidth: true
        // Not visibleChildren: those are hidden along with the group, which then never returns.
        visible: Array.from(col.children).some(r => r.wanted)
        ColumnLayout { id: col; width: parent.width; spacing: 6 }
    }
    Group {
        title: qsTr("Volume")
        Row { label: qsTr("Step"); help: qsTr("For the scroll wheel and shortcuts. Hold Shift on a slider for fine steps."); PawNumber { from: 1; to: 20; suffix: "%"; value: Settings.scrollStep; onMoved: v => Settings.scrollStep = v } }
        Row { label: qsTr("Highest volume"); help: qsTr("Above 100% is software boost and can distort."); PawNumber { from: 50; to: 150; stepSize: 5; suffix: "%"; value: Settings.maxVolume; onMoved: v => Settings.maxVolume = v } }
        Toggle { key: "rememberVolumes"; label: qsTr("Remember each application's volume"); help: qsTr("Restored when the application plays again") }
        Toggle { key: "osd"; label: qsTr("Show Plasma's volume display when scrolling on the tray icon") }
    }
    Group {
        secondary: true
        title: qsTr("Mixer")
        Toggle { key: "popupPinned"; label: qsTr("Keep the mixer open"); help: qsTr("Otherwise it closes when you click elsewhere") }
        Toggle { key: "showInactive"; label: qsTr("Show recently active applications") }
        Toggle { key: "showMeters"; label: qsTr("Show level meters"); help: qsTr("Meters only run while they are on screen") }
        Row { label: qsTr("Visualizer button"); help: Visualizer.choices.length > 2 ? qsTr("Starts MilkDrop, projectM or a similar program from the mixer") : qsTr("Install MilkDrop or projectM with a menu entry, and the mixer gets a button for it")
            PawCombo { width: 190; enabled: Visualizer.choices.length > 2; tip: qsTr("Visualizer button"); model: Visualizer.choices; value: Settings.visualizer; onActivated: v => Settings.visualizer = v } }
        Toggle { key: "micInTray"; label: qsTr("Microphone status in the tray tooltip") }
    }
    Group {
        secondary: true
        title: qsTr("Pip")
        Toggle { key: "showMascot"; label: qsTr("Show Pip"); help: qsTr("He will be very quiet if you hide him") }
        Toggle { key: "animations"; label: qsTr("Animations"); help: qsTr("Blinks, ear twitches and tail wags") }
    }
    Group {
        secondary: true
        title: qsTr("System")
        Row { label: qsTr("Start with Plasma"); help: qsTr("Needed for saved effects and automatic profiles to apply after login"); PawCheck { id: auto; checked: Shell.autostart(); Accessible.name: qsTr("Start with Plasma"); onToggled: { Shell.setAutostart(!Shell.autostart()); checked = Shell.autostart() } } }
        Toggle { key: "notifyDevices"; label: qsTr("Notify when devices come and go") }
        Row { label: qsTr("Keyboard shortcuts"); help: qsTr("Pawdio's actions start without keys, so Plasma's own media keys keep working. Push to talk is there too."); PawButton { text: qsTr("Open…"); onClicked: Shell.openShortcutSettings() } }
    }
    PawFrame {
        secondary: true
        title: qsTr("Diagnostics")
        Layout.fillWidth: true
        ColumnLayout {
            width: parent.width
            RowLayout {
                PawButton { text: page.report ? qsTr("Refresh") : qsTr("Show report"); iconName: "info"; onClicked: page.report = Shell.diagnostics() }
                PawButton { text: qsTr("Copy"); enabled: page.report !== ""; onClicked: Shell.copyText(page.report) }
                PawButton { text: qsTr("Save…"); iconName: "save"; enabled: page.report !== ""; onClicked: saveFile.open() }
                Item { Layout.fillWidth: true }
                PawButton { text: qsTr("Restart audio engine"); iconName: "reset"; tip: qsTr("Sound keeps playing, briefly without processing"); onClicked: Processing.restartEngine() }
            }
            PawFrame { visible: page.report !== ""; sunken: true; Layout.fillWidth: true; PawLabel { width: parent.width; text: page.report; mono: true; small: true; wrapMode: Text.WrapAnywhere } }
            PawLabel { text: qsTr("If sound ever breaks, run “pawdioctl recover” in a terminal. It stops all processing and restores plain audio."); small: true; dim: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            PawLabel { text: qsTr("Pawdio %1 · GPL-3.0-or-later").arg(Shell.version); small: true; dim: true }
        }
    }
    FileDialog { id: saveFile; title: qsTr("Save report"); fileMode: FileDialog.SaveFile; defaultSuffix: "txt"; onAccepted: Shell.saveText(page.report, selectedFile) }
}
