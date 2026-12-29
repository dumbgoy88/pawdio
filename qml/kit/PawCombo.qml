pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Templates as T

T.Button {
    id: combo
    property var model: []
    property var value
    property string placeholder: qsTr("Select…")
    property string tip: ""
    signal activated(var value)
    readonly property int currentIndex: model ? model.findIndex(entry => entry.value === value) : -1
    readonly property var current: currentIndex >= 0 ? model[currentIndex] : null
    readonly property alias popup: menu
    implicitWidth: 160
    implicitHeight: Math.max(Style.row, label.implicitHeight + 6)
    text: current ? current.text : placeholder
    hoverEnabled: true
    opacity: enabled ? 1 : 0.5
    Accessible.role: Accessible.ComboBox
    Accessible.name: tip || text
    Accessible.description: text
    Accessible.expanded: menu.visible
    onClicked: menu.visible ? menu.close() : menu.open()
    WriteValue { id: write; target: combo }
    function choose(index) {
        const entry = model[index]
        if (!entry || entry.enabled === false) return
        menu.close()
        write.apply(entry.value)
        activated(entry.value)
    }
    function advance(direction) {
        let index = menu.visible ? entries.currentIndex : currentIndex
        if (index < 0 && direction < 0) index = model.length
        for (index += direction; index >= 0 && index < model.length; index += direction) {
            if (model[index].enabled === false) continue
            if (menu.visible) entries.currentIndex = index
            else choose(index)
            return
        }
    }
    Keys.onDownPressed: event => {
        if (event.modifiers & Qt.AltModifier) menu.open()
        else advance(1)
    }
    Keys.onUpPressed: advance(-1)
    Keys.onReturnPressed: menu.open()
    background: Bevel {
        inset: combo.down || menu.visible
        color: combo.hovered ? Style.hover : Style.raised
        focused: combo.visualFocus
    }
    contentItem: Item {
        PawIcon {
            id: symbol
            x: 6
            anchors.verticalCenter: parent.verticalCenter
            name: combo.current?.icon || ""
            visible: !!name
            Accessible.ignored: true
        }
        PawLabel {
            id: label
            x: symbol.visible ? 26 : 7
            height: parent.height
            width: Math.max(0, parent.width - x - 24)
            text: combo.text
            color: combo.current || combo.hovered ? Style.text : Style.textDim
            Accessible.ignored: true
        }
        Bevel {
            width: 17; height: 13
            x: parent.width - width - 4
            anchors.verticalCenter: parent.verticalCenter
            inset: combo.down || menu.visible
            depth: 1
            PawIcon { anchors.centerIn: parent; name: "down"; size: 12; Accessible.ignored: true }
        }
    }
    PawTip { text: combo.tip; visible: text && combo.hovered && !menu.visible }
    T.Popup {
        id: menu
        y: combo.height
        width: Math.max(120, combo.width)
        height: Math.min(9, Math.max(1, combo.model?.length || 0)) * Style.row + padding * 2
        padding: 3
        focus: true
        closePolicy: T.Popup.CloseOnEscape | T.Popup.CloseOnPressOutsideParent
        Component.onCompleted: if ("popupType" in menu) menu.popupType = T.Popup.Window
        onOpened: {
            entries.currentIndex = combo.currentIndex
            if (entries.currentIndex < 0) combo.advance(1)
            entries.positionViewAtIndex(entries.currentIndex, ListView.Contain)
            entries.forceActiveFocus()
        }
        background: Bevel {}
        contentItem: ListView {
            id: entries
            model: combo.model
            clip: true
            keyNavigationEnabled: false
            Keys.onUpPressed: combo.advance(-1)
            Keys.onDownPressed: combo.advance(1)
            Keys.onReturnPressed: combo.choose(currentIndex)
            Keys.onEnterPressed: combo.choose(currentIndex)
            Keys.onSpacePressed: combo.choose(currentIndex)
            T.ScrollBar.vertical: ScrollRail { id: rail }
            delegate: T.Button {
                id: option
                required property int index
                required property var modelData
                width: entries.width - (rail.visible ? rail.width : 0)
                height: Style.row
                text: modelData.text
                hoverEnabled: true
                enabled: modelData.enabled !== false
                opacity: enabled ? 1 : 0.5
                onHoveredChanged: if (hovered) entries.currentIndex = index
                onClicked: combo.choose(index)
                Accessible.name: text
                Accessible.role: Accessible.ListItem
                readonly property color ink: ListView.isCurrentItem ? Style.accentText : Style.text
                background: Rectangle { color: option.ListView.isCurrentItem ? Style.accent : Style.window }
                contentItem: Item {
                    PawIcon {
                        x: 5
                        anchors.verticalCenter: parent.verticalCenter
                        name: option.modelData.icon || ""
                        color: option.ink
                        Accessible.ignored: true
                    }
                    PawLabel {
                        x: option.modelData.icon ? 25 : 6
                        width: Math.max(0, parent.width - x - 4)
                        height: parent.height
                        text: option.text
                        color: option.ink
                        Accessible.ignored: true
                    }
                }
            }
        }
    }
}
