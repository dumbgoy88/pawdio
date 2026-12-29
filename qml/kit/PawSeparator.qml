import QtQuick

Bevel {
    property bool vertical: false
    implicitWidth: vertical ? 2 : Style.row
    implicitHeight: vertical ? Style.row : 2
    depth: 1
    inset: true
    Accessible.role: Accessible.Separator
    Accessible.name: qsTr("Separator")
}
