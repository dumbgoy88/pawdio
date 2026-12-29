import QtQuick
import QtQuick.Shapes

Item {
    id: glyph
    property string name: ""
    property int size: 16
    property color color: Style.text
    implicitHeight: size
    implicitWidth: size
    Accessible.role: Accessible.Graphic
    Accessible.name: name
    readonly property bool solid: ["play","stop","paw","star","more","up","down"].includes(name)
    // The software Shape renderer can paint outside an ancestor's scroll clip.
    layer.enabled: GraphicsInfo.api === GraphicsInfo.Software
    Shape {
        anchors.centerIn: parent
        width: 16; height: 16
        scale: Math.min(glyph.width, glyph.height) / 16
        ShapePath {
            strokeColor: glyph.solid ? "transparent" : glyph.color
            fillColor: glyph.solid ? glyph.color : "transparent"
            strokeWidth: 1.6
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: Style.paths[glyph.name] || "" }
        }
    }
}
