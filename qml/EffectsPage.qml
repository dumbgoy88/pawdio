import QtQuick
import QtQuick.Layouts
import "kit"

Page {
    id: page
    Banner {
        Layout.fillWidth: true; iconName: "warning"
        text: Audio.foreignProcessor === "EasyEffects" ? qsTr("EasyEffects is running. Using both processes the sound twice.") : Audio.output && !Processing.canProcess ? qsTr("The default output is “%1”, a virtual device. Choose a hardware output to use effects.").arg(Audio.output.label) : ""
    }
    PawFrame {
        title: Audio.output ? qsTr("Effects on %1").arg(Audio.output.label) : qsTr("Effects")
        enabled: Processing.canProcess
        Layout.fillWidth: true
        Rack { width: parent.width; chain: Processing.chain; device: Audio.output; openRow: Processing.chain.find("eq") }
    }
    RowLayout {
        enabled: Processing.canProcess
        PawCombo {
            Layout.preferredWidth: 260
            placeholder: qsTr("Copy these effects to…")
            model: Audio.outputs.filter(d => !d.isDefault && !d.isVirtual).map(d => ({text: d.label, value: d.name, icon: d.kind}))
            onActivated: v => Processing.copyTo(v)
        }
        Item { Layout.fillWidth: true }
        PawButton { text: qsTr("Back to flat"); iconName: "reset"; tip: qsTr("Remove all effects, surround and speaker settings of this output. Undo brings them back."); onClicked: Processing.flat() }
    }
}
