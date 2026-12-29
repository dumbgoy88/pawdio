import QtQuick
import QtQuick.Templates as T

T.ScrollBar {
    id: rail
    implicitWidth: 14
    implicitHeight: 14
    padding: 1
    minimumSize: Math.min(1, 16 / Math.max(1, vertical ? height : width))
    hoverEnabled: true
    visible: policy === T.ScrollBar.AlwaysOn || (policy !== T.ScrollBar.AlwaysOff && size < 1)
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.ScrollBar
    Accessible.name: vertical ? qsTr("Scroll vertically") : qsTr("Scroll horizontally")
    Accessible.onIncreaseAction: increase()
    Accessible.onDecreaseAction: decrease()
    background: Bevel { inset: true; depth: 1 }
    contentItem: Bevel {
        inset: rail.pressed
        focused: rail.visualFocus
        color: rail.pressed ? Style.accent : rail.hovered ? Style.hover : Style.raised
        PawSeparator {
            anchors.centerIn: parent
            vertical: !rail.vertical
            width: vertical ? 2 : 6
            height: vertical ? 6 : 2
        }
    }
}
