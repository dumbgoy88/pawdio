pragma ComponentBehavior: Bound
import QtQuick

Item {
    id: pup
    property string mood: "idle"
    property real lookAngle: NaN
    property bool animated: true
    property int size: 64
    implicitWidth: size
    implicitHeight: size
    visible: Style.showMascot
    Accessible.role: Accessible.Graphic
    Accessible.name: qsTr("Pip, %1").arg(pose)

    readonly property string pose: ["listening", "bliss", "muted", "sleepy", "excited",
                                    "tilt", "worried", "headset"].includes(mood) ? mood : "idle"
    readonly property bool moving: animated && !Style.reducedMotion && visible && opacity > 0
                                   && Window.window !== null && Window.window.visible
                                   && Window.window.visibility !== Window.Minimized
    readonly property bool targeting: isFinite(lookAngle)
    readonly property real dx: targeting ? Math.sin(lookAngle * Math.PI / 180) : 0
    readonly property real dy: targeting ? -Math.cos(lookAngle * Math.PI / 180) : 0
    readonly property bool canBlink: !["bliss", "sleepy", "excited"].includes(pose)

    // Discrete frames keep every resting pixel snapped to the native grid.
    Timer {
        id: clock
        property int frame: 0
        property int cycle: 0
        running: pup.moving
        repeat: true
        interval: frame ? 105 : 2500 + (cycle * 997 % 2200)
        onTriggered: {
            if (++frame > 5) {
                frame = 0
                ++cycle
            }
        }
        onRunningChanged: if (!running) frame = 0
    }
    component Sprite: Image {
        width: stage.width
        height: stage.height
        smooth: false
    }
    Item {
        id: stage
        layer.enabled: pup.pose === "tilt" || pup.targeting
        layer.textureSize: Qt.size(64, 64)
        layer.smooth: false
        anchors.centerIn: parent
        width: Math.min(pup.width, pup.height)
        height: width
        readonly property real unit: width / 64
        readonly property bool flick: clock.frame === 1 || clock.frame === 4
        Sprite {
            source: "../../assets/mascot/tail.png"
            y: stage.flick && pup.pose !== "sleepy" ? -Math.round(2 * stage.unit) : 0
        }
        Sprite { source: "../../assets/mascot/body.png" }
        Item {
            width: stage.width
            height: stage.height
            x: Math.round(pup.dx * stage.unit)
            y: Math.round((pup.dy - (clock.frame === 3 && clock.cycle % 2 ? 1 : 0)) * stage.unit)
            rotation: (pup.pose === "tilt" ? -12 : 0) + pup.dx * 6
            Sprite {
                y: clock.frame === 2 && clock.cycle % 3 === 0 ? -Math.round(2 * stage.unit) : 0
                source: "../../assets/mascot/ears.png"
            }
            Sprite { source: "../../assets/mascot/head.png" }
            Sprite {
                x: Math.round(2 * pup.dx * stage.unit)
                y: Math.round(2 * pup.dy * stage.unit)
                source: "../../assets/mascot/" + pup.pose
                        + (pup.canBlink && clock.frame === 1 ? "-blink" : "") + ".png"
            }
        }
    }
}
