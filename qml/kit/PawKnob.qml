pragma ComponentBehavior: Bound
import QtQuick

RangeInput {
    id: knob
    property string label: ""
    property string suffix: ""
    property int decimals: 0
    relativeDrag: true
    implicitWidth: Math.max(64, caption.implicitWidth, readout.implicitWidth)
    implicitHeight: 58 + caption.height + readout.height
    Accessible.name: label || tip || qsTr("Dial")
    Accessible.description: readout.text
    PawLabel {
        id: caption
        width: parent.width
        height: text ? implicitHeight : 0
        text: knob.label
        horizontalAlignment: Text.AlignHCenter
        small: true
    }
    Item {
        id: dial
        width: Math.max(0, Math.min(knob.width, knob.height - caption.height - readout.height))
        height: width
        anchors.horizontalCenter: parent.horizontalCenter
        y: caption.height
        Repeater {
            model: 21
            delegate: Rectangle {
                required property int index
                readonly property real angle: (index * 13.5 - 135) * Math.PI / 180
                readonly property real radiusToTick: (dial.width - 5) / 2
                x: Math.round(dial.width / 2 + radiusToTick * Math.sin(angle) - width / 2)
                y: Math.round(dial.height / 2 - radiusToTick * Math.cos(angle) - height / 2)
                width: index % 5 === 0 ? 3 : 2
                height: width
                color: knob.muted ? Style.bevelDark
                       : isFinite(knob.markAt) && Math.round(knob.mark * 20) === index ? Style.text
                       : knob.level >= 0 && index <= knob.level * 20 ? Style.good
                       : index <= knob.position * 20 ? Style.gold : Style.bevelDark
            }
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 6
            radius: width / 2
            color: Style.bevelDark
            border.color: knob.activeFocus ? Style.gold : Style.outline
            Rectangle {
                x: 1; y: 1; width: parent.width - 4; height: width; radius: width / 2
                color: knob.pressed ? Style.bevelDark : Style.bevelLight
            }
            Rectangle {
                anchors.fill: parent
                anchors.margins: 3
                radius: width / 2
                color: knob.pressed ? Style.accent : knob.hovered ? Style.hover : Style.raised
                rotation: -135 + knob.position * 270
                Rectangle {
                    x: Math.round((parent.width - width) / 2); y: 1
                    width: 3; height: Math.round(parent.height * 0.37)
                    color: knob.muted ? Style.textDim : Style.gold
                }
            }
        }
    }
    PawLabel {
        id: readout
        width: parent.width
        anchors.bottom: parent.bottom
        text: knob.displayValue.toFixed(knob.decimals) + knob.suffix
        horizontalAlignment: Text.AlignHCenter
        mono: true
        dim: knob.muted
    }
}
