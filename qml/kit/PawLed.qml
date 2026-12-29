import QtQuick

Bevel {
    id: lamp
    property bool on: false
    property string tip: ""
    implicitWidth: 12; implicitHeight: 12
    inset: true
    depth: 1
    color: Style.good
    Accessible.role: Accessible.Indicator
    Accessible.name: tip || (on ? qsTr("On") : qsTr("Off"))
    Rectangle {
        anchors.fill: parent
        anchors.margins: 1
        color: lamp.on && lamp.enabled ? lamp.color : Style.sunken
        border.color: Style.outline
        Rectangle {
            visible: lamp.on && lamp.enabled
            x: 2; y: 2; width: 3; height: 2
            color: "#c0ffffff"
        }
    }
    HoverHandler { id: hover }
    PawTip { text: lamp.tip; visible: text && hover.hovered }
}
