pragma ComponentBehavior: Bound
import QtQuick

FocusScope {
    id: tabs
    property var model: []
    property int currentIndex: 0
    property bool vertical: false
    signal activated(int index)
    implicitWidth: vertical ? 124 : strip.implicitWidth
    implicitHeight: strip.implicitHeight + (vertical ? 8 : 0)
    Bevel {
        anchors.fill: parent
        visible: tabs.vertical
        inset: true
        color: Style.mix(Style.window, Style.sunken, 0.5)
    }
    Accessible.role: Accessible.PageTabList
    Accessible.name: qsTr("Tabs")
    WriteValue { id: write; target: tabs; property: "currentIndex" }
    function select(index) {
        if (index < 0 || index >= buttons.count || !buttons.itemAt(index).enabled) return
        write.apply(index)
        buttons.itemAt(index).forceActiveFocus(Qt.TabFocusReason)
        activated(index)
    }
    function move(direction) {
        for (let n = 1; n <= buttons.count; ++n) {
            const index = (currentIndex + direction * n + buttons.count) % buttons.count
            if (buttons.itemAt(index).enabled) {
                select(index)
                return
            }
        }
    }
    Keys.onRightPressed: move(1)
    Keys.onLeftPressed: move(-1)
    Keys.onUpPressed: move(-1)
    Keys.onDownPressed: move(1)
    Grid {
        id: strip
        columns: tabs.vertical ? 1 : Math.max(1, buttons.count)
        x: tabs.vertical ? 4 : 0
        y: x
        spacing: tabs.vertical ? 0 : 2
        Repeater {
            id: buttons
            model: tabs.model
            delegate: PawButton {
                required property var modelData
                required property int index
                width: tabs.vertical ? tabs.width - 8 : implicitWidth
                height: tabs.vertical ? Math.max(32, implicitHeight) : implicitHeight
                listRow: tabs.vertical
                text: modelData.text
                iconName: modelData.icon || ""
                enabled: modelData.enabled !== false
                checked: index === tabs.currentIndex
                activeFocusOnTab: checked || activeFocus
                Accessible.role: Accessible.PageTab
                Accessible.selected: checked
                onClicked: {
                    write.apply(index)
                    tabs.activated(index)
                }
            }
        }
    }
}
