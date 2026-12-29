pragma Singleton
import QtQuick

QtObject {
    readonly property var list: [
        {text: qsTr("Front speakers only"), value: "off", icon: "surround", about: qsTr("Stereo stays on the front pair, exactly as recorded. Surround recordings always play on their own speakers.")},
        {text: qsTr("All speakers"), value: "duplicate", icon: "surround", about: qsTr("Plain copying: every speaker plays the same music. Good for filling a room. This is not surround sound.")},
        {text: qsTr("Surround"), value: "surround", icon: "surround", about: qsTr("Sends what differs between left and right to the rear, delayed 12 ms, and part of the shared sound to the center. A passive matrix, not a decoder.")},
        {text: qsTr("Music"), value: "music", icon: "surround", about: qsTr("Fronts lead. The rears add a quiet, slightly delayed mix of their own side and the ambience.")},
        {text: qsTr("Cinema"), value: "cinema", icon: "surround", about: qsTr("Moves most of the shared sound, usually voices, to the center speaker and ambience to the rear.")},
        {text: qsTr("Rear speakers only"), value: "rear", icon: "surround", about: qsTr("Plays stereo on the rear pair and leaves the others silent.")},
        {text: qsTr("Custom matrix"), value: "matrix", icon: "surround", about: qsTr("You decide how much of left and right each speaker plays.")}
    ]
    function about(mode) { const m = list.find(x => x.value === mode); return m ? m.about : "" }
    function name(mode) { const m = list.find(x => x.value === mode); return m ? m.text : mode }
}
