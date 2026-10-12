// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// One usage bar per mounted drive. Storage filters out pseudo and system
// volumes, so only drives the user would recognise show up.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 420
    readonly property real designHeight: 300
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function formatBytes(bytes) {
        const units = ["B", "KB", "MB", "GB", "TB", "PB"]
        let value = bytes
        let unit = 0
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024
            unit++
        }
        return value.toFixed(value >= 100 || unit === 0 ? 0 : 1) + " " + units[unit]
    }

    function usageColor(v) {
        if (v >= 0.9)
            return "#ff5c5c"
        if (v >= 0.75)
            return "#ffb347"
        return "#4fc3f7"
    }

    Storage {
        id: storage
    }

    // Free space changes slowly; a refresh every 10 s is plenty.
    Timer {
        interval: 10000
        running: true
        repeat: true
        onTriggered: storage.refresh()
    }

    Rectangle {
        anchors.fill: parent
        color: "#12151c"
        radius: Math.round(12 * root.scaleFactor)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(22 * root.scaleFactor)
        spacing: Math.round(14 * root.scaleFactor)

        Text {
            text: "Disks"
            color: "white"
            font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
            font.weight: Font.DemiBold
        }

        ListView {
            id: driveList
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            interactive: contentHeight > height
            spacing: Math.round(14 * root.scaleFactor)
            model: storage
            delegate: ColumnLayout {
                id: drive
                required property string displayName
                required property string name
                required property real bytesTotal
                required property real bytesAvailable
                readonly property real used: bytesTotal > 0 ? (bytesTotal - bytesAvailable) / bytesTotal : 0

                width: ListView.view.width
                spacing: Math.round(6 * root.scaleFactor)

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        text: drive.displayName !== "" ? drive.displayName : drive.name
                        color: "#cfd8e3"
                        font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Text {
                        text: root.formatBytes(drive.bytesAvailable) + " free of " + root.formatBytes(drive.bytesTotal)
                        color: "#88ffffff"
                        font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                    }
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(12 * root.scaleFactor)
                    radius: height / 2
                    color: "#1c2230"

                    Rectangle {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: parent.width * drive.used
                        radius: height / 2
                        color: root.usageColor(drive.used)
                        Behavior on width {
                            NumberAnimation {
                                duration: 400
                                easing.type: Easing.OutCubic
                            }
                        }
                    }
                }
            }
        }

        Text {
            visible: driveList.count === 0
            Layout.alignment: Qt.AlignHCenter
            text: "No drives found"
            color: "#88ffffff"
            font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
        }
    }
}
