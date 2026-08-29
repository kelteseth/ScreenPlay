// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// Per-core CPU load. SysInfo.cpu.perCoreUsage is a list with one entry per
// logical processor (filled via PDH on Windows), so a Repeater gives a live
// meter grid without any per-frame work in QML.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 520
    readonly property real designHeight: 360
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function loadColor(v) {
        // green -> amber -> red as load climbs.
        return Qt.hsva((1.0 - v) * 0.33, 0.85, 1.0, 1.0);
    }

    SysInfo {
        id: sys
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

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: sys.cpu.name !== "" ? sys.cpu.name : "CPU"
                color: "white"
                font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Text {
                text: Math.round(sys.cpu.usage) + "%"
                color: root.loadColor(sys.cpu.usage / 100)
                font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                font.weight: Font.Bold
            }
        }

        GridLayout {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 4
            rowSpacing: Math.round(10 * root.scaleFactor)
            columnSpacing: Math.round(10 * root.scaleFactor)

            Repeater {
                // Use the core count (stable) as the model so delegates persist
                // across updates and the meter animates from its last value
                // instead of being recreated at 0 every tick.
                model: sys.cpu.perCoreUsage.length
                delegate: Rectangle {
                    required property int index
                    readonly property real usage: sys.cpu.perCoreUsage[index] ?? 0
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    color: "#1c2230"
                    radius: Math.round(6 * root.scaleFactor)

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: parent.height * (parent.usage / 100)
                        radius: Math.round(6 * root.scaleFactor)
                        color: root.loadColor(parent.usage / 100)
                        Behavior on height {
                            NumberAnimation {
                                duration: 250
                                easing.type: Easing.OutQuad
                            }
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        text: "C" + index
                        color: "#cfd8e3"
                        font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                    }
                }
            }
        }

        Text {
            visible: sys.cpu.perCoreUsage.length === 0
            Layout.alignment: Qt.AlignHCenter
            text: "Per-core data unavailable on this platform"
            color: "#88ffffff"
            font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
        }
    }
}
