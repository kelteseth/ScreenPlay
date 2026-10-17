import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

Rectangle {
    id: root
    objectName: "closingOverlay"

    property int wallpaperCount: 0
    property int widgetCount: 0

    // Opaque from the first frame: the widget and wallpaper lists are already
    // empty when this shows, and a fade-in would let that state flash through.
    visible: App.isExiting
    color: Material.theme === Material.Dark ? Qt.darker(Material.backgroundColor) : Material.backgroundColor

    Connections {
        target: App
        function onIsExitingChanged() {
            // The counters drop to zero as soon as the shutdown starts, so
            // keep what was running at that moment.
            root.wallpaperCount = App.screenPlayManager.activeWallpaperCounter
            root.widgetCount = App.screenPlayManager.activeWidgetsCounter
        }
    }

    // Swallow every click and wheel event so nothing behind can be used.
    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onWheel: wheel => wheel.accepted = true
    }

    ColumnLayout {
        id: column
        anchors.centerIn: parent
        spacing: 12
        opacity: 0
        scale: 0.92

        states: State {
            when: root.visible
            PropertyChanges {
                column.opacity: 1
                column.scale: 1
            }
        }
        transitions: Transition {
            NumberAnimation {
                properties: "opacity,scale"
                duration: 400
                easing.type: Easing.OutCubic
            }
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: qsTr("Closing ScreenPlay")
            font.family: App.settings.font
            font.pointSize: 20
            font.weight: Font.DemiBold
            color: Material.primaryTextColor
        }

        Text {
            Layout.alignment: Qt.AlignHCenter
            Layout.maximumWidth: 420
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: {
                if (root.wallpaperCount > 0 && root.widgetCount > 0)
                    return qsTr("Stopping all wallpapers and widgets…")
                if (root.wallpaperCount > 0)
                    return qsTr("Stopping %n wallpaper(s)…", "", root.wallpaperCount)
                if (root.widgetCount > 0)
                    return qsTr("Stopping %n widget(s)…", "", root.widgetCount)
                return qsTr("Saving your setup…")
            }
            font.family: App.settings.font
            font.pointSize: 12
            color: Material.secondaryTextColor
        }

        ProgressBar {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 240
            Layout.topMargin: 8
            indeterminate: root.visible
        }
    }
}
