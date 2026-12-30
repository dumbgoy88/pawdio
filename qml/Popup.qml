import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtQuick.Window
import Pawdio
import "kit"
import "."
import "Mood.js" as Mood

Window {
    id: win
    objectName: "popup"
    width: 372
    height: Math.min(maximumHeight, Math.max(300, layout.implicitHeight + 20))
    flags: Qt.FramelessWindowHint | Qt.Tool
    color: Style.window
    title: "Pawdio"
    readonly property var out: Audio.output
    readonly property bool live: visible && visibility !== Window.Minimized

    Binding { target: Style; property: "showMascot"; value: Settings.showMascot }
    Binding { target: Style; property: "reducedMotion"; value: !Settings.animations }
    Shortcut { sequence: "Escape"; onActivated: Shell.closePopup() }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: Store.undo() }

    PawFrame { anchors.fill: parent; padding: 0 }

    // A calm mood: do not change faces with every drum hit.
    function currentMood() {
        return Mood.pick({clip: master.meter.clip, notice: Shell.notice, device: win.out, mic: Settings.micExpanded,
            muted: win.out && win.out.muted, playing: Audio.playing, surround: Processing.active && Processing.upmixMode !== "off",
            level: Style.reducedMotion ? 0 : master.meter.level})
    }
    readonly property string mood: !live || !Settings.showMascot ? "idle"
        : Style.reducedMotion ? currentMood() : sample.mood
    Timer {
        id: sample
        property string mood: "idle"
        interval: 900; repeat: true; triggeredOnStart: true
        running: win.live && Settings.showMascot && !Style.reducedMotion
        onTriggered: mood = win.currentMood()
    }

    readonly property bool empty: list.contentHeight < 4
    Component {
        id: seat
        ListeningSeat {
            size: 64
            mood: win.mood
            animated: win.live
            HoverHandler { id: pet }
            PawTip { visible: pet.hovered; text: ({sleepy: qsTr("Pip is napping. Nothing is playing."), worried: qsTr("Too loud! The sound is clipping."), tilt: qsTr("Hm? Something was unplugged."),
                excited: qsTr("Surround sound!"), muted: qsTr("Pip can't hear a thing."), headset: qsTr("Pip is ready to talk."), bliss: qsTr("This is Pip's favorite part.")})[win.mood] || qsTr("Pip is listening.") }
        }
    }

    ColumnLayout {
        id: layout
        anchors { fill: parent; margins: 10 }
        spacing: 6

        Rectangle {
            Layout.fillWidth: true
            Layout.leftMargin: -6; Layout.rightMargin: -6; Layout.topMargin: -6
            implicitHeight: tools.implicitHeight + 6
            color: Style.accent
            RowLayout {
                id: tools
                anchors { fill: parent; leftMargin: 6; rightMargin: 3 }
                spacing: 4
                PawIcon { name: "paw"; color: Style.accentText; Accessible.ignored: true }
                PawLabel { text: "Pawdio"; bold: true; color: Style.accentText; Layout.fillWidth: true }
                PawButton { compact: true; iconName: "undo"; visible: Store.canUndo; tip: qsTr("Undo: %1").arg(Store.undoText); onClicked: Store.undo() }
                PawButton { compact: true; iconName: "bypass"; checked: Processing.bypass; tip: Processing.bypass ? qsTr("Processing is bypassed. Click to turn it back on") : qsTr("Bypass all processing to compare"); onClicked: Processing.bypass = !Processing.bypass }
                PawButton { compact: true; iconName: Settings.popupPinned ? "unpin" : "pin"; checked: Settings.popupPinned; tip: Settings.popupPinned ? qsTr("Close when clicking elsewhere") : qsTr("Keep the mixer open"); onClicked: Settings.popupPinned = !Settings.popupPinned }
                PawButton { compact: true; iconName: "window"; tip: qsTr("Open the control center"); onClicked: Shell.openCenter("") }
                PawButton { compact: true; iconName: "close"; visible: Settings.popupPinned; tip: qsTr("Close"); onClicked: Shell.closePopup() }
            }
        }
        Banner { Layout.fillWidth: true; text: Audio.ready ? (Processing.error || Shell.notice) : Audio.serverText; iconName: Processing.error ? "warning" : "info" }

        RowLayout {
            spacing: 8
            Loader { active: !win.empty && Settings.showMascot; visible: active; sourceComponent: seat }
            MasterStrip { id: master; device: win.out; metering: win.live; Layout.fillWidth: true }
        }

        PawCombo {
            Layout.fillWidth: true
            tip: Profiles.activeRule ? qsTr("Profile, chosen because: %1").arg(Profiles.activeRule) : qsTr("Profile")
            model: Profiles.list.map(p => ({text: p.value === Profiles.current && Profiles.modified ? p.text + " *" : p.text, value: p.value, icon: "profile"}))
            value: Profiles.current
            enabled: Processing.canProcess
            onActivated: v => Profiles.select(v)
        }
        RowLayout {
            spacing: 4
            visible: Processing.canProcess
            PawCombo {
                Layout.fillWidth: true; Layout.preferredWidth: 112
                visible: win.out && win.out.channels.length > 2
                tip: qsTr("What stereo sound does on surround speakers")
                model: SurroundModes.list
                value: Processing.upmixMode
                onActivated: v => Processing.upmixMode = v
            }
            PawCombo {
                Layout.fillWidth: true; Layout.preferredWidth: 100
                tip: qsTr("Equalizer preset")
                placeholder: qsTr("Equalizer: custom")
                readonly property int eqRow: Processing.chain.count >= 0 ? Processing.chain.find("eq") : -1
                model: [{text: qsTr("No equalizer"), value: "", icon: "eq"}].concat(Processing.eqPresets().map(p => ({text: qsTr("EQ: %1").arg(p.name), value: p.name, icon: "eq"})))
                value: {
                    Processing.upmix  // re-evaluate when the configuration changes
                    if (eqRow < 0) return ""
                    const mine = Processing.chain.params(eqRow)
                    const hit = Processing.eqPresets().find(p => JSON.stringify(p.eq.bands.map(b => [b.freq, b.gain])) === JSON.stringify(mine.bands.map(b => [b.freq, b.gain])))
                    return hit ? hit.name : null
                }
                onActivated: v => {
                    if (v === "") { if (eqRow >= 0) Processing.chain.removeAt(eqRow); return }
                    const eq = Processing.eqPresets().find(p => p.name === v).eq
                    const row = Processing.chain.ensure("eq")
                    Processing.chain.setParam(row, "bands", eq.bands)
                    Processing.chain.setParam(row, "preamp", eq.preamp)
                }
            }
        }

        RowLayout {
            spacing: 8
            PawLabel { text: qsTr("Applications"); bold: true }
            PawSeparator { Layout.fillWidth: true }
            PawButton { compact: true; visible: Visualizer.available; iconName: "swirl"; text: Visualizer.label; tip: qsTr("Start %1").arg(Visualizer.name); onClicked: Visualizer.launch() }
        }
        PawFrame {
            sunken: true
            padding: 6
            Layout.fillWidth: true
            Layout.fillHeight: true
            implicitHeight: Math.max(win.empty && Settings.showMascot ? 92 : 52, Math.min(Math.max(200, win.maximumHeight - 420), list.contentHeight + 14))
            ListView {
                id: list
                anchors.fill: parent
                anchors.rightMargin: contentHeight > height ? 14 : 0
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: ScrollRail { parent: list.parent; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } }
                model: Audio.apps
                delegate: AppRow {
                    required property var model
                    app: model.app
                    readonly property bool wanted: !app.hidden && (app.present && !app.event || app.pinned || (Settings.showInactive && !app.event) || (app.event && app.streams.length > 0))
                    visible: wanted
                    height: wanted ? implicitHeight : 0
                    width: ListView.view.width
                    metering: win.live && wanted
                }
            }
            Row {
                anchors.centerIn: parent
                visible: win.empty
                spacing: 12
                Loader { active: win.empty && Settings.showMascot; sourceComponent: seat }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 4
                    PawLabel { text: qsTr("Nothing is playing"); bold: true }
                    PawLabel { text: qsTr("Pip is napping."); visible: Settings.showMascot && win.mood === "sleepy"; dim: true; small: true }
                }
            }
        }

        RowLayout {
            spacing: 6
            PawButton { compact: true; iconName: Settings.micExpanded ? "down" : "up"; tip: qsTr("Microphone controls"); onClicked: Settings.micExpanded = !Settings.micExpanded }
            PawLabel { bold: true; text: qsTr("Microphone"); MouseArea { anchors.fill: parent; onClicked: Settings.micExpanded = !Settings.micExpanded } }
            PawSeparator { Layout.fillWidth: true }
            PawLed { on: Audio.recording; color: Style.bad; tip: Audio.recording ? qsTr("An application is recording") : qsTr("Nothing is recording") }
            PawLabel { text: Audio.recording ? qsTr("in use") : !Audio.input ? qsTr("disconnected") : Audio.input.muted ? qsTr("muted") : qsTr("idle")
                small: true; color: Audio.recording ? Style.bad : Style.textDim }
            PawButton { compact: true; visible: Audio.input !== null; iconName: checked ? "mic-mute" : "mic"; checked: Audio.input !== null && Audio.input.muted; tip: checked ? qsTr("Unmute microphone") : qsTr("Mute microphone"); onClicked: Audio.input.muted = !Audio.input.muted }
        }
        MasterStrip { visible: Settings.micExpanded; input: true; device: Audio.input; metering: win.live && Settings.micExpanded; Layout.fillWidth: true }
        Repeater {
            model: Settings.micExpanded ? Audio.recorders : null
            RowLayout {
                required property var model
                spacing: 6
                Image { source: Shell.iconSource(model.app.icon); sourceSize: Qt.size(16, 16) }
                PawLabel { text: model.app.active ? qsTr("%1 is recording").arg(model.app.label) : qsTr("%1 is connected").arg(model.app.label); small: true; Layout.fillWidth: true; elide: Text.ElideRight }
            }
        }
    }
}
