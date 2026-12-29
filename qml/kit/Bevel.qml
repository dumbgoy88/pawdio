import QtQuick

Rectangle {
    id: slab
    property bool inset: false
    property bool focused: false
    property bool flat: false
    property int depth: 2
    readonly property color topEdge: inset ? Style.bevelDark : Style.bevelLight
    readonly property color bottomEdge: inset ? Style.bevelLight : Style.bevelDark
    color: inset ? Style.sunken : Style.raised

    Rectangle {
        anchors.fill: parent
        visible: !slab.flat
        color: "transparent"
        border.width: slab.depth
        border.color: slab.bottomEdge
    }
    Rectangle {
        visible: !slab.flat
        width: parent.width - slab.depth
        height: slab.depth
        color: slab.topEdge
    }
    Rectangle {
        visible: !slab.flat
        width: slab.depth
        height: parent.height - slab.depth
        color: slab.topEdge
    }
    Rectangle {
        visible: slab.focused
        anchors.fill: parent
        anchors.margins: slab.flat ? 0 : slab.depth + 1
        color: "transparent"
        border.color: Style.gold
    }
}
