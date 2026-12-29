import QtQuick

Item {
    id: frame
    property string title: ""
    property bool sunken: false
    property bool flat: false
    property int padding: Style.pad
    default property alias content: inner.data
    readonly property alias contentItem: inner
    readonly property int caption: title ? Style.row : 0
    implicitWidth: Math.max(heading.implicitWidth, inner.implicitWidth) + padding * 2
    implicitHeight: inner.implicitHeight + padding * 2 + caption
    Accessible.role: Accessible.Grouping
    Accessible.name: title

    Bevel {
        anchors.fill: parent
        visible: !frame.flat
        inset: frame.sunken
        color: frame.sunken ? Style.sunken : Style.window
    }
    Rectangle {
        x: 3; y: 3
        width: parent.width - 6; height: frame.caption - 2
        visible: frame.caption > 0
        color: Style.accent
        PawLabel {
            id: heading
            anchors.fill: parent
            anchors.leftMargin: Style.pad
            anchors.rightMargin: Style.pad
            text: frame.title
            bold: true
            color: Style.accentText
        }
    }
    Item {
        id: inner
        implicitWidth: children.reduce((size, item) => Math.max(size, item.implicitWidth), 0)
        implicitHeight: children.reduce((size, item) => Math.max(size, item.implicitHeight), 0)
        x: frame.padding
        y: frame.padding + frame.caption
        width: Math.max(0, frame.width - 2 * x)
        height: Math.max(0, frame.height - y - x)
    }
}
