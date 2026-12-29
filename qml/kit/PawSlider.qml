import QtQuick

RangeInput {
    id: slider
    implicitWidth: vertical ? Style.row : 160
    implicitHeight: vertical ? 160 : Style.row
    property bool centered: false
    readonly property real offset: Math.round(position * travel)
    readonly property real tick: Math.round(mark * travel + handleSize / 2)

    Bevel {
        id: groove
        anchors.centerIn: parent
        width: slider.vertical ? 10 : slider.travel + 4
        height: slider.vertical ? slider.travel + 4 : 10
        inset: true
        Rectangle {
            readonly property int origin: slider.centered ? Math.round(slider.travel / 2) : 0
            readonly property int start: Math.min(origin, slider.offset)
            readonly property int length: Math.abs(slider.offset - origin)
            x: slider.vertical ? 2 : 2 + start
            y: slider.vertical ? parent.height - 2 - height - start : 2
            width: slider.vertical ? 6 : length
            height: slider.vertical ? length : 6
            color: slider.muted ? Style.bevelDark : Style.accent
        }
        Rectangle {
            visible: slider.level >= 0
            readonly property int length: Math.round(slider.travel * Math.max(0, Math.min(1, slider.level)))
            x: slider.vertical ? 4 : 2; y: slider.vertical ? parent.height - 2 - height : 4
            width: slider.vertical ? 2 : length
            height: slider.vertical ? length : 2
            color: slider.muted ? Style.textDim : slider.level > 0.96 ? Style.bad : Style.good
        }
    }
    Rectangle {
        visible: isFinite(slider.markAt) && (slider.markAt - slider.from) * (slider.markAt - slider.to) <= 0
        x: slider.vertical ? 0 : slider.tick
        y: slider.vertical ? slider.height - slider.tick : 0
        width: slider.vertical ? 5 : 1
        height: slider.vertical ? 1 : 5
        color: Style.gold
    }
    Bevel {
        width: slider.vertical ? Math.min(22, slider.width) : slider.handleSize
        height: slider.vertical ? slider.handleSize : Math.min(22, slider.height)
        x: slider.vertical ? Math.round((slider.width - width) / 2) : slider.offset
        y: slider.vertical ? slider.travel - slider.offset : Math.round((slider.height - height) / 2)
        color: slider.pressed ? Style.accent : slider.hovered ? Style.hover : Style.raised
        inset: slider.pressed
        focused: slider.activeFocus
        Rectangle {
            anchors.centerIn: parent
            width: slider.vertical ? parent.width - 10 : 2
            height: slider.vertical ? 2 : parent.height - 10
            color: slider.muted ? Style.textDim : Style.gold
        }
    }
}
