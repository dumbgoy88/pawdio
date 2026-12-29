import QtQuick
import QtQuick.Layouts
import Pawdio
import "kit"

// One application: icon, name, volume, mute; more on demand.
Item {
    id: row
    required property var app
    property bool open: false
    property bool detailed: false   // control center: show stream details
    property bool metering: false
    implicitHeight: body.implicitHeight + (detailed ? 14 : 8)
    opacity: app.present ? 1 : 0.6

    readonly property bool shown: metering && Settings.showMeters && app.active
    LevelMeter { id: meter; source: row.app; running: row.shown }

    ColumnLayout {
        id: body
        anchors { left: parent.left; right: parent.right; verticalCenter: parent.verticalCenter }
        spacing: 2
        RowLayout {
            spacing: 6
            Image {
                source: Shell.iconSource(row.app.icon)
                sourceSize: Qt.size(22, 22)
                Layout.preferredWidth: 22; Layout.preferredHeight: 22
                smooth: false
                MouseArea { anchors.fill: parent; onClicked: row.open = !row.open }
            }
            ColumnLayout {
                spacing: 0
                Layout.preferredWidth: row.detailed ? 158 : 92
                Layout.maximumWidth: Layout.preferredWidth
                PawLabel {
                    text: row.app.label
                    bold: row.detailed
                    Layout.fillWidth: true
                }
                PawLabel {
                    text: !row.app.present ? qsTr("Not playing") : row.app.streams.length > 1
                        ? qsTr("%1 streams").arg(row.app.streams.length) : row.app.streams[0]?.title || ""
                    visible: row.detailed && text !== "" && text !== row.app.label
                    small: true; dim: true
                    Layout.fillWidth: true
                }
                HoverHandler { id: over }
                PawTip { visible: over.hovered; text: row.app.streams.length > 1 ? qsTr("%1 (%2 streams)").arg(row.app.label).arg(row.app.streams.length)
                                                     : row.app.streams.length ? row.app.label + "\n" + row.app.streams[0].title : qsTr("%1 is not playing").arg(row.app.label) }
            }
            PawSlider {
                Layout.fillWidth: true
                from: 0; to: Math.max(1, Settings.maxVolume / 100)
                stepSize: Settings.scrollStep / 100
                defaultValue: 1
                markAt: to > 1 ? 1 : NaN
                value: row.app.volume
                muted: row.app.muted
                level: row.shown ? meter.level : -1
                onMoved: v => row.app.volume = v
                Accessible.name: qsTr("%1 volume").arg(row.app.label)
            }
            PawLabel { text: Math.round(row.app.volume * 100) + "%"; mono: true; horizontalAlignment: Text.AlignRight; Layout.preferredWidth: 38; dim: row.app.muted }
            PawButton {
                compact: true; iconName: row.app.muted ? "speaker-mute" : "speaker"; checked: row.app.muted
                tip: row.app.muted ? qsTr("Unmute %1").arg(row.app.label) : qsTr("Mute %1").arg(row.app.label)
                onClicked: row.app.muted = !row.app.muted
            }
            PawButton {
                compact: true; iconName: row.open ? "up" : "down"
                tip: qsTr("Output, streams and rules")
                onClicked: row.open = !row.open
            }
        }
        Loader {
            Layout.fillWidth: true
            Layout.leftMargin: 28
            active: row.open
            visible: active
            sourceComponent: AppDetails { app: row.app; onDone: row.open = false }
        }
    }
}
