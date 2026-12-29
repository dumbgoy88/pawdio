import QtQuick

Text {
    property bool dim: false
    property bool mono: false
    property bool small: false
    property bool bold: false
    color: dim || !enabled ? Style.textDim : Style.text
    font.family: mono ? Style.fontMono.family : small ? Style.fontSmall.family : Style.font.family
    font.pixelSize: small ? Style.fontSmall.pixelSize : mono ? Style.fontMono.pixelSize : Style.font.pixelSize
    font.bold: bold
    textFormat: Text.PlainText
    renderType: Text.NativeRendering
    verticalAlignment: Text.AlignVCenter
    elide: Text.ElideRight
    Accessible.role: Accessible.StaticText
    Accessible.name: text
}
