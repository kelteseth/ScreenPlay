// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// Per-core CPU load. SysInfo.cpu.perCoreUsage is a list with one entry per
// logical processor (filled via PDH on Windows), so a Repeater gives a live
// meter grid without any per-frame work in QML.
Item {
    id: root
    implicitWidth: 520
    implicitHeight: 360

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
        radius: 12
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 22
        spacing: 14

        RowLayout {
            Layout.fillWidth: true
            Text {
                text: sys.cpu.name !== "" ? sys.cpu.name : "CPU"
                color: "white"
                font.pixelSize: 18
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
            Text {
                text: Math.round(sys.cpu.usage) + "%"
                color: root.loadColor(sys.cpu.usage / 100)
                font.pixelSize: 18
                font.weight: Font.Bold
            }
        }

        GridLayout {
            id: grid
            Layout.fillWidth: true
            Layout.fillHeight: true
            columns: 4
            rowSpacing: 10
            columnSpacing: 10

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
                    radius: 6

                    Rectangle {
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: parent.height * (parent.usage / 100)
                        radius: 6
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
                        font.pixelSize: 12
                    }
                }
            }
        }

        Text {
            visible: sys.cpu.perCoreUsage.length === 0
            Layout.alignment: Qt.AlignHCenter
            text: "Per-core data unavailable on this platform"
            color: "#88ffffff"
            font.pixelSize: 13
        }
    }
}
