import QtQuick
import QtQuick.Templates as T

T.CheckBox {
    id: check
    property string tip: ""
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: Math.max(Style.row, implicitContentHeight + 4)
    leftPadding: 22
    rightPadding: 3
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    indicator: Bevel {
        width: 16; height: 16
        x: 2; y: Math.round((check.height - height) / 2)
        inset: true
        color: check.down ? Style.hover : check.checked ? Style.accent : Style.sunken
        PawIcon {
            anchors.centerIn: parent
            size: 12; name: "check"; visible: check.checked
            color: Style.accentText
            Accessible.ignored: true
        }
    }
    background: Bevel { flat: true; focused: check.visualFocus; color: check.hovered ? Style.hover : "transparent" }
    contentItem: PawLabel { text: check.text; Accessible.ignored: true }
    PawTip { text: check.tip; visible: text && (check.hovered || check.visualFocus) }
}
