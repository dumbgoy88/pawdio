pragma ComponentBehavior: Bound
import QtQuick

Bevel {
    id: meter
    property real level: 0
    property real peak: -1
    // The inherited Item.clip flag also drives the red overload lamp.
    property bool vertical: false
    property int segments: 24
    readonly property int count: Math.max(1, segments)
    readonly property int lit: Math.round(Math.max(0, Math.min(1, level)) * count)
    readonly property int held: peak > 0 ? Math.min(count, Math.ceil(peak * count)) - 1 : -1
    implicitWidth: vertical ? 14 : 160
    implicitHeight: vertical ? 160 : 14
    inset: true
    depth: 1
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.ProgressBar
    Accessible.name: qsTr("Audio level")
    Accessible.description: Math.round(lit * 100 / count) + "%"
    Repeater {
        model: meter.count
        delegate: Rectangle {
            required property int index
            readonly property real stride: ((meter.vertical ? meter.height : meter.width) - 3) / meter.count
            readonly property int start: Math.floor(index * stride)
            readonly property int length: Math.max(1, Math.floor((index + 1) * stride) - start - 1)
            readonly property bool overload: meter.clip && index === meter.count - 1
            readonly property color hue: index >= meter.count * 0.9 ? Style.bad
                                         : index >= meter.count * 0.7 ? Style.warn : Style.good
            x: meter.vertical ? 2 : 2 + start
            y: meter.vertical ? meter.height - 2 - start - length : 2
            width: meter.vertical ? meter.width - 4 : length
            height: meter.vertical ? length : meter.height - 4
            color: overload ? Style.bad : index === meter.held ? Style.text
                   : index < meter.lit ? hue : Style.mix(Style.sunken, hue, 0.16)
        }
    }
}
