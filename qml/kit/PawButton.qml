import QtQuick
import QtQuick.Templates as T

T.Button {
    id: button
    property string iconName: ""
    property bool compact: false
    property string tip: ""
    readonly property bool depressed: down || checked
    readonly property color ink: depressed ? Style.accentText : Style.text
    implicitWidth: Math.max(implicitHeight, contentItem.implicitWidth + padding * 2)
    implicitHeight: Math.max(compact ? 20 : Style.row, contentItem.implicitHeight + 6)
    padding: compact ? 4 : 8
    verticalPadding: 2
    opacity: enabled ? 1 : 0.5
    hoverEnabled: true
    Accessible.role: Accessible.Button
    Accessible.name: text || tip || iconName
    Accessible.description: tip
    background: Bevel {
        inset: button.depressed
        focused: button.visualFocus
        color: button.depressed ? Style.accent : button.hovered ? Style.hover : Style.raised
    }
    contentItem: Item {
        implicitWidth: caption.implicitWidth + (button.iconName ? (button.compact ? 12 : 16) + (button.text ? Style.gap : 0) : 0)
        implicitHeight: row.implicitHeight
        Row {
            id: row
            anchors.centerIn: parent
            anchors.horizontalCenterOffset: button.depressed ? 1 : 0
            anchors.verticalCenterOffset: button.depressed ? 1 : 0
            spacing: Style.gap
            PawIcon {
                anchors.verticalCenter: parent.verticalCenter
                name: button.iconName
                visible: name !== ""
                size: button.compact ? 12 : 16
                color: button.ink
                Accessible.ignored: true
            }
            PawLabel {
                id: caption
                anchors.verticalCenter: parent.verticalCenter
                text: button.text
                visible: text !== ""
                width: Math.min(implicitWidth, Math.max(0, button.availableWidth - (button.iconName ? (button.compact ? 16 : 20) : 0)))
                color: button.ink
                small: button.compact
                Accessible.ignored: true
            }
        }
    }
    PawTip { text: button.tip; visible: text && (button.hovered || button.visualFocus) && !button.down }
}
