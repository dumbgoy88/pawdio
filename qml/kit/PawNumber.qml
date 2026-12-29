pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

FocusScope {
    id: number
    property real value: 0
    property real from: 0
    property real to: 100
    property int decimals: 0
    property string suffix: ""
    property real stepSize: Math.pow(10, -decimals)
    property string tip: ""
    signal moved(real value)

    implicitWidth: Math.max(86, suffixLabel.implicitWidth + 72)
    implicitHeight: Style.row
    activeFocusOnTab: true
    Accessible.role: Accessible.SpinBox
    Accessible.name: tip || qsTr("Number") + " " + suffix
    Accessible.description: formatted + suffix
    Accessible.onIncreaseAction: step(1)
    Accessible.onDecreaseAction: step(-1)
    readonly property string formatted: value.toLocaleString(Qt.locale(), "f", decimals)
    WriteValue { id: write; target: number }
    function change(v) {
        if (!isFinite(v)) return
        const clamped = Math.max(Math.min(from,to), Math.min(Math.max(from,to), v))
        const rounded = Number(clamped.toFixed(decimals))
        if (rounded === value) return
        write.apply(rounded)
        moved(rounded)
    }
    function step(direction) {
        change(value + Math.sign(to - from) * direction * stepSize)
        editor.text = formatted
    }
    onFormattedChanged: if (!editor.activeFocus || !editor.dirty) editor.text = formatted
    PawField {
        id: editor
        property bool dirty: false
        focus: true
        width: number.width - 16
        height: number.height
        rightPadding: suffixLabel.width + 6
        horizontalAlignment: TextInput.AlignRight
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        font: Style.fontMono
        Accessible.name: number.Accessible.name
        Component.onCompleted: text = number.formatted
        onEdited: dirty = true
        onEditingFinished: {
            if (!dirty) return
            dirty = false
            try {
                number.change(Number.fromLocaleString(Qt.locale(), text.trim()))
            } catch (error) {
                // Discard partial or invalid input on focus loss.
            }
            text = number.formatted
        }
        Keys.onUpPressed: number.step(1)
        Keys.onDownPressed: number.step(-1)
        Keys.onEscapePressed: { text = number.formatted; dirty = false }
        PawLabel {
            id: suffixLabel
            text: number.suffix
            anchors.right: parent.right
            anchors.rightMargin: 4
            anchors.verticalCenter: parent.verticalCenter
            small: true
            dim: true
        }
    }
    component StepButton: T.Button {
        id: button
        required property int direction
        x: number.width - width
        width: 16
        height: number.height / 2
        focusPolicy: Qt.NoFocus
        hoverEnabled: true
        autoRepeat: true
        opacity: enabled ? 1 : 0.5
        Accessible.name: direction === 1 ? qsTr("Increase") : qsTr("Decrease")
        Accessible.role: Accessible.Button
        onClicked: number.step(direction)
        background: Bevel {
            depth: 1
            inset: button.down
            color: button.down ? Style.accent : button.hovered ? Style.hover : Style.raised
            PawIcon {
                anchors.centerIn: parent
                name: button.direction === 1 ? "up" : "down"
                size: 10
                Accessible.ignored: true
            }
        }
    }
    StepButton { direction: 1 }
    StepButton { direction: -1; y: height }
    WheelHandler {
        target: null
        onWheel: event => {
            if (event.angleDelta.y) number.step(Math.sign(event.angleDelta.y))
        }
    }
    PawTip { text: number.tip; visible: text && editor.hovered }
}
