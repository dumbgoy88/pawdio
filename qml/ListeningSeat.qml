import QtQuick
import "kit"

// The cushion shares Pip's pixel grid. Keep his paws behind the front seam.
Item {
    id: seat
    property alias mood: pip.mood
    property alias animated: pip.animated
    property alias size: pip.size
    implicitWidth: size
    implicitHeight: size + size / 8
    visible: Style.showMascot
    Image {
        anchors.bottom: parent.bottom
        width: seat.size
        height: 17 * seat.size / 64
        source: "../assets/mascot/cushion.png"
        smooth: false
    }
    Mascot { id: pip }
}
