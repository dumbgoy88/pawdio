import QtQuick
import QtQuick.Templates as T

T.ScrollView {
    id: view
    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: implicitContentHeight + topPadding + bottomPadding
    clip: true
    contentWidth: availableWidth
    rightPadding: 16
    bottomPadding: contentWidth > availableWidth ? 16 : 0
    focusPolicy: Qt.StrongFocus
    Accessible.role: Accessible.Pane
    Accessible.name: qsTr("Scroll area")
    background: Bevel { flat: true; focused: view.visualFocus; color: "transparent" }
    T.ScrollBar.vertical: ScrollRail {
        id: vbar
        parent: view
        x: view.width - width
        height: view.availableHeight
    }
    T.ScrollBar.horizontal: ScrollRail {
        id: hbar
        parent: view
        y: view.height - height
        width: view.availableWidth
    }
}
