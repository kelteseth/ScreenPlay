// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// One usage bar per mounted drive. Storage filters out pseudo and system
// volumes, so only drives the user would recognise show up.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it. The height follows the drive count: a fixed
    // size for the empty state, then room for up to maxRows drives, after
    // which the list scrolls.
    readonly property int pad: 16
    readonly property int headerHeight: 16
    readonly property int gap: 12
    readonly property int rowHeight: 30
    readonly property int maxRows: 4
    readonly property real designWidth: 360
    readonly property real designHeight: {
        if (shownCount === 0)
            return 140
        const rows = Math.min(shownCount, maxRows)
        // +4 absorbs font line-height differences so the last row never clips.
        return 2 * pad + headerHeight + gap + rows * rowHeight + (rows - 1) * gap + 4
    }
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)
    readonly property color warnColor: Material.color(Material.Red, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade600)
    // Set from the widget's settings in ScreenPlay. Mounted installer images
    // and other read-only media are rarely worth a bar. The macOS system
    // volume is read-only too, so the root always stays.
    property bool hideReadOnly: true
    property int shownCount: 0

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(v) {
        return Math.round(v * root.scaleFactor)
    }

    function fontPx(v) {
        return Math.max(1, Math.round(v * root.scaleFactor))
    }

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

    function updateShownCount() {
        let n = 0
        for (let i = 0; i < driveRepeater.count; i++) {
            const item = driveRepeater.itemAt(i) as DriveRow
            if (item && item.shown)
                n++
        }
        root.shownCount = n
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

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(root.pad)
        spacing: root.px(root.gap)

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(root.headerHeight)

            Label {
                text: qsTr("Disks")
                opacity: 0.6
                font.pixelSize: root.fontPx(12)
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Label {
                text: root.shownCount === 1 ? qsTr("1 drive") : qsTr("%1 drives").arg(root.shownCount)
                visible: root.shownCount > 0
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
            }
        }

        Flickable {
            id: driveList
            objectName: "driveList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.shownCount > 0
            clip: true
            contentWidth: width
            contentHeight: driveColumn.implicitHeight
            interactive: contentHeight > height
            boundsBehavior: Flickable.StopAtBounds

            ColumnLayout {
                id: driveColumn
                width: driveList.width
                spacing: root.px(root.gap)

                Repeater {
                    id: driveRepeater
                    model: storage
                    onCountChanged: Qt.callLater(root.updateShownCount)
                    delegate: DriveRow {}
                }
            }
        }

        ColumnLayout {
            visible: root.shownCount === 0
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.px(4)

            Item {
                Layout.fillHeight: true
            }
            Label {
                objectName: "diskEmptyLabel"
                text: qsTr("No drives found")
                opacity: 0.6
                font.pixelSize: root.fontPx(13)
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                text: qsTr("Only writable, mounted drives are listed")
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
                Layout.alignment: Qt.AlignHCenter
            }
            Item {
                Layout.fillHeight: true
            }
        }
    }

    component DriveRow: ColumnLayout {
        id: drive
        required property string displayName
        required property string name
        required property real bytesTotal
        required property real bytesAvailable
        required property bool isReadOnly
        required property bool isRoot
        readonly property real used: bytesTotal > 0 ? (bytesTotal - bytesAvailable) / bytesTotal : 0
        readonly property bool shown: bytesTotal > 0 && !(root.hideReadOnly && isReadOnly && !isRoot)

        onShownChanged: Qt.callLater(root.updateShownCount)
        visible: shown
        Layout.fillWidth: true
        Layout.preferredHeight: root.px(root.rowHeight)
        spacing: root.px(6)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(8)

            Label {
                text: drive.displayName !== "" ? drive.displayName : drive.name
                font.pixelSize: root.fontPx(13)
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Label {
                text: qsTr("%1 free of %2").arg(root.formatBytes(drive.bytesAvailable)).arg(root.formatBytes(drive.bytesTotal))
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
            }
            Label {
                text: Math.round(drive.used * 100) + "%"
                horizontalAlignment: Text.AlignRight
                Layout.preferredWidth: root.px(36)
                color: drive.used >= 0.9 ? root.warnColor : Material.foreground
                font.pixelSize: root.fontPx(13)
                font.weight: Font.Medium
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(6)
            radius: height / 2
            color: root.trackColor

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: parent.width * drive.used
                radius: height / 2
                color: drive.used >= 0.9 ? root.warnColor : Material.accent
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
