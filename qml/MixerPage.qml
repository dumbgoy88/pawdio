import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import "kit"

ColumnLayout {
    id: page
    spacing: 8
    property string filter: ""
    property bool hiddenOnes: false
    PawFrame {
        title: qsTr("Output")
        Layout.fillWidth: true
        MasterStrip { width: parent.width; device: Audio.output; metering: page.visible }
    }
    PawFrame {
        secondary: true
        title: qsTr("Applications")
        Layout.fillWidth: true
        Layout.fillHeight: true
        ColumnLayout {
            anchors.fill: parent
            spacing: 6
            RowLayout {
                spacing: 8
                PawIcon { name: "search"; size: 16 }
                PawField { placeholder: qsTr("Find an application"); Layout.fillWidth: true; onEdited: t => page.filter = t.toLowerCase() }
                PawCheck { text: qsTr("Recent"); checked: Settings.showInactive; tip: qsTr("Also show applications that stopped playing"); onToggled: Settings.showInactive = !Settings.showInactive }
                PawCheck { text: qsTr("Hidden"); checked: page.hiddenOnes; onToggled: page.hiddenOnes = !page.hiddenOnes }
            }
            PawFrame {
                sunken: true; padding: 6
                Layout.fillWidth: true; Layout.fillHeight: true
                ListView {
                    id: list
                    anchors.fill: parent
                    anchors.rightMargin: contentHeight > height ? 14 : 0
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                T.ScrollBar.vertical: ScrollRail { parent: list.parent; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } }
                    model: Audio.apps
                    delegate: AppRow {
                        required property var model
                        app: model.app
                        detailed: true
                        readonly property bool wanted: (page.hiddenOnes || !app.hidden) && (app.present || app.pinned || Settings.showInactive)
                            && (page.filter === "" || app.label.toLowerCase().includes(page.filter) || app.key.includes(page.filter))
                        visible: wanted
                        height: wanted ? implicitHeight : 0
                        width: ListView.view.width
                        metering: page.visible && wanted
                    }
                }
                PawLabel { anchors.centerIn: parent; visible: list.contentHeight < 4; dim: true; text: page.filter ? qsTr("No application matches") : qsTr("Nothing is playing") }
            }
        }
    }
}
