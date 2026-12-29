import QtQuick
import QtQuick.Shapes
import Pawdio
import "kit"

// The room from above, with Pip in the listener's seat.
Item {
    id: room
    required property var device
    required property SpeakerTest tester
    property bool inView: true
    property string selected: ""
    signal picked(string channel)
    implicitHeight: 300
    implicitWidth: 380
    readonly property var speakers: device ? device.channels : []
    LevelMeter { id: meter; source: room.device; perChannel: true; running: room.visible && room.inView && Settings.showMeters }

    // Reserve separate rows for the sub and sides even at the minimum width.
    function spot(ch) {
        const x = width / 2, far = x - 34, near = Math.max(90, far * 0.68)
        switch (ch) {
        case "FL": return Qt.point(x - near, 46)
        case "FR": return Qt.point(x + near, 46)
        case "SL": return Qt.point(x - far, 175)
        case "SR": return Qt.point(x + far, 175)
        case "RL": return Qt.point(x - near, 254)
        case "RR": return Qt.point(x + near, 254)
        case "LFE": return Qt.point(x + far, 110)
        default: return Qt.point(x, 37)
        }
    }
    function direction(ch) {
        const p = spot(ch)
        return Math.atan2(p.x - width / 2, height / 2 - p.y) * 180 / Math.PI
    }

    PawFrame { anchors.fill: parent; sunken: true }
    Rectangle {
        anchors { fill: parent; margins: 2 }
        color: Style.mix(Style.sunken, Style.raised, 0.28)
        Image { anchors.fill: parent; source: "../assets/mascot/floor.png"; fillMode: Image.Tile; smooth: false }
        Image {
            anchors.centerIn: parent
            width: 208; height: 152
            source: "../assets/mascot/rug.png"
            smooth: false
        }
        PawIcon {
            visible: !Settings.showMascot
            anchors.centerIn: parent
            size: 32; name: "headphones"; color: "#ffe3b4"
            Accessible.ignored: true
        }
        Mascot {
            anchors.centerIn: parent
            anchors.verticalCenterOffset: -10
            size: 128
            visible: Settings.showMascot
            animated: room.visible && room.inView
            mood: room.tester.channel ? "listening" : Processing.active && Processing.upmixMode !== "off" ? "excited" : "idle"
            lookAngle: room.tester.channel ? room.direction(room.tester.channel) : NaN
        }
    }
    PawLabel {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 }
        small: true
        color: room.tester.channel ? Style.gold : Style.text
        text: room.tester.channel ? Audio.channelName(room.tester.channel) : qsTr("Click a speaker to test it")
    }
    Repeater {
        model: room.speakers
        PawButton {
            id: spk
            required property string modelData
            required property int index
            readonly property var cfg: Processing.speakers[modelData] || ({})
            readonly property bool testing: room.tester.channel === modelData
            readonly property bool sub: modelData === "LFE"
            readonly property real loud: meter.levels[index] || 0
            readonly property point at: room.spot(modelData)
            width: 58; height: 62
            x: Math.round(at.x - width / 2); y: at.y - height / 2
            padding: 0; verticalPadding: 0
            checked: testing || room.selected === modelData
            tip: qsTr("%1: test and adjust").arg(Audio.channelName(modelData))
            Accessible.name: Audio.channelName(modelData)
            onClicked: { room.picked(modelData); room.tester.play(modelData) }
            background: Rectangle {
                color: spk.hovered ? Style.hover : "transparent"
                border.color: spk.visualFocus || spk.testing ? Style.gold : spk.checked ? (Style.dark ? Style.bevelLight : Style.bevelDark) : "transparent"
            }
            contentItem: Item {
                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 3
                    source: spk.sub ? "../assets/mascot/woofer.png" : "../assets/mascot/monitor.png"
                    smooth: false
                    Rectangle {
                        readonly property real level: spk.testing ? 1 : Math.min(1, spk.loud)
                        width: 4 + 2 * Math.round((spk.sub ? 8 : 4) * level)
                        height: width; radius: width / 2
                        x: (parent.width - width) / 2
                        y: (spk.sub ? 20 : 26) - radius
                        color: spk.cfg.mute ? "#ad9a98" : spk.testing ? "#ffca62" : level > 0.05 ? "#a5d1ad" : "#806673"
                    }
                }
                Rectangle {
                    anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 2 }
                    height: 17; width: parent.width - 4
                    color: spk.depressed ? Style.accent : Style.sunken
                    PawLabel {
                        anchors.fill: parent
                        horizontalAlignment: Text.AlignHCenter
                        color: spk.ink
                        small: true
                        text: spk.modelData + (spk.cfg.mute ? " " + qsTr("off") : spk.cfg.gain ? " " + (spk.cfg.gain > 0 ? "+" : "") + Number(spk.cfg.gain.toFixed(1)) : "")
                    }
                }
            }
            // Leave the space between the center speaker and Pip's ears clear.
            Repeater {
                model: !spk.testing ? [] : spk.modelData === "FC" || spk.modelData === "MONO"
                    ? [-90, 90] : [room.direction(spk.modelData)]
                Item {
                    required property real modelData
                    anchors.centerIn: parent
                    rotation: modelData
                    Shape {
                        // Diagonal waves clear the outside corner of the nameplate.
                        x: -16
                        y: Math.abs(Math.sin(parent.rotation * Math.PI / 90)) > 0.8 ? 43 : 34
                        width: 32; height: 18
                        layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
                        ShapePath {
                            fillColor: "transparent"
                            strokeColor: Style.gold
                            strokeWidth: 2
                            capStyle: ShapePath.SquareCap
                            PathSvg { path: "M11 2 Q16 5 21 2 M7 7 Q16 12 25 7 M3 12 Q16 19 29 12" }
                        }
                    }
                }
            }
        }
    }
}
