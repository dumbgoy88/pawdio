import QtQuick

Item {
    id: control
    property real from: 0
    property real to: 1
    property real value: from
    property real stepSize: Math.abs(to - from) / 100
    property real defaultValue: from
    property bool vertical: false
    property bool muted: false
    property real markAt: NaN
    property real level: -1
    property string tip: ""
    property bool relativeDrag: false
    property real handleSize: 14
    signal moved(real value)

    readonly property bool pressed: mouse.pressed
    readonly property bool hovered: mouse.containsMouse
    readonly property real displayValue: pressed ? mouse.dragValue : value
    readonly property real position: fraction(displayValue)
    readonly property real mark: fraction(markAt)
    readonly property real span: to - from
    readonly property real step: stepSize > 0 ? stepSize : Math.abs(span) / 100
    readonly property real travel: Math.max(1, (vertical ? height : width) - handleSize)
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.Slider
    Accessible.name: tip || qsTr("Level")
    Accessible.description: String(displayValue)
    Accessible.focusable: true
    Accessible.onIncreaseAction: nudge(1, false)
    Accessible.onDecreaseAction: nudge(-1, false)

    WriteValue { id: write; target: control }
    onValueChanged: if (pressed && value !== mouse.dragValue) {
        mouse.contested = true
        write.apply(mouse.dragValue)
    }

    function fraction(v) {
        return isFinite(v) && span ? Math.max(0, Math.min(1, (v - from) / span)) : 0
    }
    function change(v, quantum) {
        if (!isFinite(v)) return
        if (quantum && fraction(v) > 0 && fraction(v) < 1)
            v = from + Math.round((v - from) / quantum) * quantum
        const next = Number((from + fraction(v) * span).toPrecision(12))
        if (next === displayValue) return
        mouse.dragValue = next
        write.apply(next)
        moved(next)
    }
    function nudge(count, fine) {
        const quantum = step * (fine ? 0.1 : 1)
        change(displayValue + Math.sign(span) * count * quantum, 0)
    }
    Keys.onPressed: event => {
        const fine = event.modifiers & Qt.ShiftModifier
        switch (event.key) {
        case Qt.Key_Right: case Qt.Key_Up: nudge(1, fine); break
        case Qt.Key_Left: case Qt.Key_Down: nudge(-1, fine); break
        case Qt.Key_PageUp: nudge(10, fine); break
        case Qt.Key_PageDown: nudge(-10, fine); break
        case Qt.Key_Home: change(from, 0); break
        case Qt.Key_End: change(to, 0); break
        case Qt.Key_Return: case Qt.Key_Enter: change(defaultValue, 0); break
        default: return
        }
        event.accepted = true
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        property real dragValue: 0
        property real startValue: 0
        property real startPos: 0
        property bool fine: false
        // Something else changed the value during the drag. The hand on the slider wins,
        // so its value is sent once more on release and both sides agree again.
        property bool contested: false
        property real wheelRemainder: 0
        function along(event) {
            return control.relativeDrag ? event.x - event.y : control.vertical ? height - event.y : event.x
        }
        function dragTo(event) {
            const pos = along(event)
            const precise = !!(event.modifiers & Qt.ShiftModifier)
            if (fine !== precise) {
                fine = precise
                startPos = pos
                startValue = dragValue
            }
            const delta = (pos - startPos) * control.span / (control.relativeDrag ? 140 : control.travel)
            control.change(startValue + delta * (fine ? 0.1 : 1), control.stepSize * (fine ? 0.1 : 1))
        }
        onPressed: event => {
            control.forceActiveFocus(Qt.MouseFocusReason)
            fine = !!(event.modifiers & Qt.ShiftModifier)
            startPos = along(event)
            dragValue = control.value
            const offset = startPos - control.handleSize / 2
            if (!control.relativeDrag && !fine && Math.abs(offset - control.position * control.travel) > control.handleSize / 2)
                control.change(control.from + offset / control.travel * control.span, control.stepSize)
            startValue = dragValue
        }
        onPositionChanged: event => { if (pressed) dragTo(event) }
        onDoubleClicked: event => {
            control.change(control.defaultValue, 0)
            startValue = dragValue
            startPos = along(event)
        }
        onReleased: {
            if (control.value !== dragValue) write.apply(dragValue)
            if (contested) control.moved(dragValue)
            contested = false
        }
        onWheel: wheel => {
            wheelRemainder += (wheel.angleDelta.y || wheel.angleDelta.x) / 120
            const steps = Math.trunc(wheelRemainder)
            if (steps) control.nudge(steps, wheel.modifiers & Qt.ShiftModifier)
            wheelRemainder -= steps
            wheel.accepted = true
        }
    }
    PawTip { text: control.tip; visible: text && control.hovered && !control.pressed }
}
