pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import "."

Window {
    id: gallery
    title: "Pawdio · Control gallery"
    visible: true
    width: 1032
    height: 764
    minimumWidth: 1032
    minimumHeight: 764
    color: Style.window
    readonly property var outputs: [
        { text: "Studio headphones", value: "studio", icon: "headphones" },
        { text: "Display · unplugged", value: "display", icon: "hdmi", enabled: false },
        { text: "Room speakers", value: "room", icon: "speaker" },
        { text: "USB interface", value: "usb", icon: "usb" }
    ]
    readonly property var pages: [
        { text: "Output", icon: "speaker" }, { text: "Input", icon: "mic" },
        { text: "Effects", icon: "eq" }
    ]
    component Rule: PawSeparator { Layout.fillWidth: true }
    component Stretch: Item { Layout.fillWidth: true }
    component Caption: PawLabel { small: true; bold: true; color: Style.gold }
    component Well: Bevel { inset: true; depth: 1 }
    component Section: PawFrame {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 320
        padding: 10
    }
    Rectangle { anchors.fill: parent; color: Style.window }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Style.pad
        spacing: Style.pad
        Well {
            Layout.fillWidth: true
            Layout.preferredHeight: 38
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12; anchors.rightMargin: 12
                spacing: 10
                PawIcon { name: "paw"; size: 22; color: Style.gold }
                PawLabel { text: "PAWDIO"; mono: true; bold: true }
                PawSeparator { vertical: true; implicitHeight: 18 }
                PawLabel { text: "Control gallery" }
                Stretch {}
                PawLed { on: true; tip: "Connected" }
                PawLabel { text: "48 kHz"; mono: true }
                PawLabel { text: "STEREO"; dim: true; small: true }
                PawSeparator { vertical: true; implicitHeight: 18 }
                PawButton {
                    id: stateSwitch
                    checked: Qt.application.arguments.includes("--states")
                    text: checked ? "Overview" : "States"
                    iconName: checked ? "app" : "check"
                    compact: true
                    checkable: true
                    onToggled: if (checked) sampleFocus.forceActiveFocus(Qt.TabFocusReason)
                }
                PawCheck { text: "Motion"; checked: !Style.reducedMotion; onToggled: Style.reducedMotion = !checked }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            visible: !stateSwitch.checked
            Layout.preferredHeight: 380
            Layout.maximumHeight: 380
            spacing: Style.pad
            Section {
                title: "Controls"
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6
                    PawTabs { model: gallery.pages }
                    Rule {}
                    RowLayout {
                        spacing: 5
                        PawButton { text: "Play"; iconName: "play"; tip: "Play sound"; checkable: true }
                        PawButton { text: "Monitor"; iconName: "headphones"; checkable: true; checked: true }
                        PawButton { text: "Stop"; iconName: "stop"; enabled: false }
                        Stretch {}
                        PawButton { compact: true; iconName: "pin"; tip: "Pin to desktop"; checkable: true }
                    }
                    RowLayout {
                        PawCheck { text: "Linked"; checked: true }
                        PawCheck { text: "Mute" }
                        PawCheck { text: "Bypass"; enabled: false; checked: true }
                    }
                    Rule {}
                    RowLayout {
                        PawCombo { Layout.fillWidth: true; model: gallery.outputs; value: "studio"; tip: "Playback device" }
                        PawNumber { value: 82; suffix: "%" }
                    }
                    RowLayout {
                        PawCombo { Layout.fillWidth: true; model: gallery.outputs; placeholder: "Select a device…" }
                        PawNumber { from: -12; to: 12; value: -3.5; decimals: 1; suffix: " dB"; stepSize: 0.5 }
                    }
                    RowLayout {
                        PawField { Layout.fillWidth: true; placeholder: "Filter streams…" }
                        PawButton { iconName: "search"; tip: "Search" }
                        PawField { Layout.preferredWidth: 102; text: "Studio A" }
                    }
                    RowLayout {
                        enabled: false
                        PawCombo { Layout.fillWidth: true; model: gallery.outputs; value: "display" }
                        PawNumber { value: 0; suffix: "%" }
                    }
                    Rule {}
                    RowLayout {
                        spacing: 9
                        Repeater {
                            model: [Style.good, Style.warn, Style.bad, Style.gold]
                            RowLayout {
                                id: lamp
                                required property color modelData
                                required property int index
                                PawLed { color: lamp.modelData; on: lamp.index !== 3; tip: ["Active","High","Clip","Off"][lamp.index] }
                                PawLabel { text: ["Active","High","Clip","Off"][lamp.index]; small: true }
                            }
                        }
                        Stretch {}
                        PawIcon { name: "info"; color: Style.gold }
                        PawLabel { text: "Hover"; dim: true; small: true }
                    }
                }
            }
            Section {
                title: "Faders & meters"
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 6
                    RowLayout {
                        Caption { text: "OUTPUT" }
                        Stretch {}
                        PawLabel { text: Math.round(main.value) + " %"; mono: true }
                        PawButton { iconName: "reset"; compact: true; tip: "Reset level"; onClicked: main.value = main.defaultValue }
                    }
                    PawSlider { id: main; Layout.fillWidth: true; to: 150; value: 82; stepSize: 1; defaultValue: 100; markAt: 100; level: 0.48; tip: "Double-click to reset" }
                    RowLayout {
                        PawLabel { text: "L"; mono: true }
                        PawMeter { Layout.fillWidth: true; segments: 40; level: main.value/105; peak: main.value/95 }
                    }
                    RowLayout {
                        PawLabel { text: "R"; mono: true }
                        PawMeter { Layout.fillWidth: true; segments: 40; level: main.value/102; peak: main.value/90; clip: true }
                    }
                    Rule {}
                    RowLayout {
                        PawLabel { text: "Muted"; Layout.preferredWidth: 54; dim: true }
                        PawSlider { Layout.fillWidth: true; value: 0.62; muted: true; level: 0.38 }
                    }
                    RowLayout {
                        PawLabel { text: "Offline"; Layout.preferredWidth: 54; dim: true }
                        PawSlider { Layout.fillWidth: true; value: 0.3; enabled: false }
                    }
                    Rule {}
                    RowLayout {
                        spacing: 0
                        Repeater {
                            model: ["Bass", "Mid", "Treble", "Gain"]
                            PawKnob {
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true
                                label: modelData
                                from: -12; to: 12; defaultValue: 0; markAt: 0; stepSize: 0.5
                                value: [4, -2, 1.5, 0][index]
                                decimals: 1; suffix: " dB"
                                muted: index === 2
                                enabled: index !== 3
                            }
                        }
                    }
                }
            }
            Section {
                title: "Channel strips"
                ColumnLayout {
                    anchors.fill: parent
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 6
                        Repeater {
                            model: ["FL", "FR", "C", "LFE", "RL", "RR"]
                            ColumnLayout {
                                id: channel
                                required property int index
                                required property string modelData
                                Layout.fillWidth: true
                                Layout.preferredWidth: 48
                                spacing: 4
                                PawLabel { Layout.alignment: Qt.AlignHCenter; text: channel.modelData; mono: true; color: Style.gold }
                                Row {
                                    Layout.alignment: Qt.AlignHCenter
                                    spacing: 3
                                    PawSlider {
                                        id: fader
                                        height: 108; vertical: true
                                        value: [0.83, 0.84, 0.5, 0.4, 0.63, 0.62][channel.index]
                                        defaultValue: 0.75; markAt: 0.75; muted: mute.checked
                                    }
                                    PawMeter {
                                        vertical: true; width: 10; height: 108; segments: 18
                                        level: mute.checked ? 0 : fader.value * 0.93
                                        peak: mute.checked ? -1 : fader.value
                                    }
                                }
                                PawButton {
                                    id: mute
                                    Layout.alignment: Qt.AlignHCenter
                                    iconName: checked ? "speaker-mute" : "speaker"
                                    compact: true; checkable: true; checked: channel.index === 3
                                    tip: "Mute " + channel.modelData
                                }
                            }
                        }
                    }
                    Rule {}
                    RowLayout {
                        Layout.fillHeight: true
                        PawTabs { vertical: true; model: gallery.pages; currentIndex: 2; Layout.preferredWidth: 100 }
                        Well {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            PawScroll {
                                anchors.fill: parent
                                anchors.margins: 4
                                Column {
                                    width: parent.width
                                    Repeater {
                                        model: ["Equalizer","Stereo width","Compressor","Reverb","Delay","Limiter","Bass boost","High pass"]
                                        PawCheck {
                                            required property int index
                                            required property string modelData
                                            text: modelData; checked: index === 0 || index === 2
                                            width: parent.width
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        PawFrame {
            visible: stateSwitch.checked
            Layout.fillWidth: true
            Layout.preferredHeight: 380
            Layout.maximumHeight: 380
            title: "Control states"
            ColumnLayout {
                anchors.fill: parent
                RowLayout {
                    PawButton { id: sampleFocus; text: "Keyboard focus"; tip: "Use Tab to move focus" }
                    PawButton { text: "Pressed"; down: true; iconName: "pin" }
                    PawCheck { text: "Pressed"; down: true }
                    PawButton { text: "Hover for tip"; iconName: "info"; tip: "Hold to see the pressed state" }
                    PawField { text: "Read only"; readOnly: true }
                    PawSeparator { vertical: true }
                    PawLabel { text: "Hold controls to inspect their pressed state."; dim: true }
                }
                Rule {}
                RowLayout {
                    Layout.fillHeight: true
                    Repeater {
                        model: ["Normal", "Selected", "Muted", "Disabled"]
                        PawFrame {
                            id: variant
                            required property int index
                            required property string modelData
                            Layout.fillWidth: true
                            Layout.preferredWidth: 240
                            Layout.fillHeight: true
                            title: modelData
                            flat: index === 0
                            sunken: index === 1
                            enabled: index !== 3
                            ColumnLayout {
                                anchors.fill: parent
                                RowLayout {
                                    PawButton { text: "Play"; iconName: "play"; checkable: true; checked: variant.index === 1 }
                                    PawCheck { text: "Listen"; checked: variant.index === 1 }
                                    Stretch {}
                                    PawLed { on: variant.index !== 2; tip: "Monitor" }
                                }
                                PawTabs { model: [{text:"A"}, {text:"B"}, {text:"C", enabled:false}]; currentIndex: variant.index % 2 }
                                RowLayout {
                                    PawField { Layout.fillWidth: true; placeholder: "Name"; text: variant.index ? "Studio" : "" }
                                    PawNumber { value: 45; suffix: "%" }
                                }
                                PawCombo { Layout.fillWidth: true; model: gallery.outputs; value: variant.index ? "room" : "" }
                                RowLayout {
                                    PawKnob { to: 100; value: 40; suffix: "%"; muted: variant.index === 2 }
                                    ColumnLayout {
                                        PawSlider { Layout.fillWidth: true; value: 0.75; muted: variant.index === 2 }
                                        PawMeter { Layout.fillWidth: true; level: [0, 1, 0.4, 0.5][variant.index]; clip: variant.index === 1 }
                                    }
                                }
                                PawScroll {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 40
                                    contentWidth: 380
                                    PawLabel { text: "FL      FR      C      LFE      RL      RR      SL      SR"; mono: true }
                                }
                            }
                        }
                    }
                }
            }
        }
        PawFrame {
            Layout.fillWidth: true
            Layout.preferredHeight: 152
            title: "Pip  /  expressions"
            RowLayout {
                anchors.fill: parent
                Repeater {
                    model: ["idle","listening","bliss","muted","sleepy","excited","tilt","worried","headset"]
                    ColumnLayout {
                        id: expression
                        required property string modelData
                        Layout.fillWidth: true
                        Layout.preferredWidth: 108
                        spacing: 7
                        Mascot { Layout.alignment: Qt.AlignHCenter; mood: expression.modelData }
                        PawLabel { Layout.alignment: Qt.AlignHCenter; text: expression.modelData; mono: true }
                    }
                }
            }
        }
        PawFrame {
            title: "Symbols"
            Layout.fillWidth: true
            Layout.fillHeight: true
            GridLayout {
                anchors.fill: parent
                columns: 22
                rowSpacing: 3
                Repeater {
                    model: Object.keys(Style.paths)
                    Item {
                        id: sample
                        required property string modelData
                        Layout.fillHeight: true
                        Layout.fillWidth: true
                        PawIcon {
                            anchors.centerIn: parent
                            name: sample.modelData
                            color: hover.hovered ? Style.gold : Style.text
                        }
                        HoverHandler { id: hover }
                        PawTip { text: sample.modelData; visible: hover.hovered }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            PawLabel { text: "Tab to focus   ·   Shift for fine adjustment   ·   Double-click to reset"; small: true; dim: true }
            Stretch {}
            PawLabel { text: "Pawdio.Kit"; mono: true; color: Style.gold }
        }
    }
}
