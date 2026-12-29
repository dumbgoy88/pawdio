import QtQuick
import QtQuick.Templates as T

T.ToolTip {
    id: tip
    x: parent ? Math.round((parent.width - implicitWidth) / 2) : 0
    y: -implicitHeight - 4
    implicitWidth: Math.min(320, implicitContentWidth + 2 * padding)
    implicitHeight: implicitContentHeight + 2 * padding
    margins: 3
    padding: 6
    delay: 550
    timeout: 6000
    contentItem: PawLabel {
        text: tip.text
        wrapMode: Text.Wrap
        elide: Text.ElideNone
        Accessible.role: Accessible.ToolTip
    }
    background: Bevel { depth: 1; color: Style.sunken }
}
