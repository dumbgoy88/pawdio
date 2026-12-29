import QtQuick
import QtQuick.Layouts
import "kit"

PawFrame {
    id: box
    property string text
    property string iconName: "info"
    property string action: ""
    signal triggered()
    visible: text !== ""
    padding: 5
    sunken: true
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text
    RowLayout {
        width: box.width - box.padding * 2
        spacing: 6
        PawIcon { name: box.iconName; size: 16; color: box.iconName === "warning" ? Style.warn : Style.text }
        PawLabel { text: box.text; small: true; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        PawButton { compact: true; visible: box.action !== ""; text: box.action; onClicked: box.triggered() }
    }
}
