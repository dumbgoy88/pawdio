import QtQuick
import QtQuick.Templates as T

T.TextField {
    id: field
    property alias placeholder: field.placeholderText
    signal edited(string text)
    onTextEdited: edited(text)
    implicitWidth: 140
    implicitHeight: Math.max(Style.row, contentHeight + 6)
    padding: 4
    leftPadding: 6; rightPadding: 6
    topPadding: 2; bottomPadding: 2
    verticalAlignment: TextInput.AlignVCenter
    font: Style.font
    color: Style.scheme.text
    selectionColor: Style.accent
    selectedTextColor: Style.accentText
    selectByMouse: true
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.EditableText
    Accessible.name: placeholder || qsTr("Text")
    background: Bevel {
        inset: true
        focused: field.activeFocus
        color: field.hovered ? Style.mix(Style.sunken, Style.text, 0.04) : Style.sunken
    }
    PawLabel {
        x: field.leftPadding
        width: field.width - field.leftPadding - field.rightPadding
        height: field.height
        visible: field.length === 0 && !field.preeditText
        text: field.placeholder
        dim: true
        Accessible.ignored: true
    }
}
