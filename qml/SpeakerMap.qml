import QtQuick
import Pawdio
import "kit"

// The room from above, with Pip in the listener's seat.
Item {
    id: room
    required property var device
    required property SpeakerTest tester
    property string selected: ""
    signal picked(string channel)
    implicitHeight: 300
    implicitWidth: 380
    readonly property var angles: ({FL: -34, FR: 34, FC: 0, SL: -94, SR: 94, RL: -142, RR: 142, LFE: 64, MONO: 0})
    readonly property var speakers: device ? device.channels : []
    LevelMeter { id: meter; source: room.device; perChannel: true; running: room.visible && Settings.showMeters }

    function spot(ch) {
        const a = angles[ch] * Math.PI / 180, rx = width / 2 - 46, ry = height / 2 - 34
        // The subwoofer stands on the floor beside the right front speaker.
        return Qt.point(width / 2 + Math.sin(a) * rx * (ch === "LFE" ? 1.02 : 1), height / 2 - Math.cos(a) * ry)
    }
    PawFrame { anchors.fill: parent; sunken: true }
    // Floor tiles give the room a sense of place without drawing attention.
    Grid {
        anchors.centerIn: parent
        columns: Math.floor((room.width - 10) / 32)
        Repeater { model: parent.columns * Math.floor((room.height - 10) / 32)
            Rectangle { required property int index; width: 32; height: 32; color: Style.window; opacity: (index + Math.floor(index / Math.max(1, parent.columns)) * (parent.columns % 2 ? 0 : 1)) % 2 ? 0.16 : 0 } }
    }
    PawLabel { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 } small: true; dim: true
        text: room.tester.channel ? Audio.channelName(room.tester.channel) : qsTr("Click a speaker to test it") }

    Mascot {
        anchors.centerIn: parent
        size: 128
        visible: Settings.showMascot
        animated: room.visible
        mood: room.tester.channel ? "listening" : Processing.active && Processing.upmixMode !== "off" ? "excited" : "idle"
        lookAngle: room.tester.channel ? room.angles[room.tester.channel] : NaN
    }
    Repeater {
        model: room.speakers
        Item {
            id: spk
            required property string modelData
            required property int index
            readonly property var cfg: Processing.speakers[modelData] || ({})
            readonly property bool testing: room.tester.channel === modelData
            readonly property real loud: meter.levels[index] || 0
            readonly property point at: room.spot(modelData)
            width: 60; height: 56
            x: at.x - width / 2; y: at.y - height / 2
            PawButton {
                id: box
                anchors.horizontalCenter: parent.horizontalCenter
                width: spk.modelData === "LFE" ? 40 : 34; height: 40
                padding: 2
                checked: spk.testing || room.selected === spk.modelData
                tip: qsTr("%1: test and adjust").arg(Audio.channelName(spk.modelData))
                Accessible.name: Audio.channelName(spk.modelData)
                onClicked: { room.picked(spk.modelData); room.tester.play(spk.modelData) }
                contentItem: Item {
                    // Tweeter and woofer, or one large cone for the subwoofer.
                    Rectangle { visible: spk.modelData !== "LFE"; width: 8; height: 8; radius: 4; x: (parent.width - 8) / 2; y: 3; color: Style.outline; border.color: Style.bevelLight }
                    Rectangle {
                        readonly property int d: spk.modelData === "LFE" ? 26 : 18
                        width: d; height: d; radius: d / 2
                        x: Math.round((parent.width - d) / 2); y: spk.modelData === "LFE" ? 4 : 14
                        color: Style.outline; border.color: Style.bevelLight
                        Rectangle { anchors.centerIn: parent; width: 4 + Math.round((parent.d - 8) * (spk.testing ? 1 : spk.loud)); height: width; radius: width / 2
                            color: spk.cfg.mute ? Style.textDim : spk.testing ? Style.gold : spk.loud > 0.05 ? Style.good : Style.raised }
                    }
                }
            }
            PawLabel { anchors { top: box.bottom; horizontalCenter: parent.horizontalCenter } small: true
                text: spk.modelData + (spk.cfg.mute ? " " + qsTr("off") : spk.cfg.gain ? " " + (spk.cfg.gain > 0 ? "+" : "") + Number(spk.cfg.gain).toFixed(0) : "") }
        }
    }
}
