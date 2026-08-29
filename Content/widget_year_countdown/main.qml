// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 240
    readonly property real designHeight: 200
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    property int totalMinutes: 60
    property int remainingMinutes: Math.max(0, 60 - new Date().getMinutes())
    property int totalHours: 24
    property int remainingHours: Math.max(0, Math.floor((new Date().setHours(24, 0, 0, 0) - new Date()) / 3600000))
    property int remainingDays: Math.max(0, Math.floor((new Date(new Date().getFullYear() + 1, 0, 1) - new Date()) / (24 * 60 * 60 * 1000)))

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(10 * root.scaleFactor)
        ColumnLayout {
            Layout.fillWidth: true
            Label {
                id: countdownTextMinutes
                text: remainingMinutes + qsTr(" minutes left this hour")
                font.pointSize: Math.max(1, Math.round(11 * root.scaleFactor))
                Layout.fillWidth: true
            }

            ProgressBar {
                id: countdownProgressMinutes
                Layout.fillWidth: true
                height: Math.round(10 * root.scaleFactor)
                value: totalMinutes - remainingMinutes
                to: totalMinutes
                Timer {
                    interval: 1000
                    running: true
                    repeat: true
                    onTriggered: {
                        remainingMinutes = Math.max(0, 60 - new Date().getMinutes())
                    }
                }
            }
        }
        ColumnLayout {

            Layout.fillWidth: true
            Label {
                id: countdownTextHours
                text: remainingHours + qsTr(" hours left today")
                font.pointSize: Math.max(1, Math.round(11 * root.scaleFactor))
                Layout.fillWidth: true
            }

            ProgressBar {
                id: countdownProgressHours
                Layout.fillWidth: true
                height: Math.round(10 * root.scaleFactor)
                value: totalHours - remainingHours
                to: totalHours
                Timer {
                    interval: 1000
                    running: true
                    repeat: true
                    onTriggered: {
                        remainingHours = Math.max(0, Math.floor((new Date().setHours(24, 0, 0, 0) - new Date()) / 3600000))
                    }
                }
            }
        }
        ColumnLayout {
            Layout.fillWidth: true

            Label {
                id: countdownTextDays
                text: remainingDays + qsTr(" days left this year")
                font.pointSize: Math.max(1, Math.round(11 * root.scaleFactor))
                Layout.fillWidth: true
            }

            ProgressBar {
                id: countdownProgressDays
                Layout.fillWidth: true
                height: Math.round(10 * root.scaleFactor)
                value: 365 - remainingDays
                to: 365

                Timer {
                    interval: 1000 * 60
                    running: true
                    repeat: true
                    onTriggered: {
                        remainingDays = Math.max(0, Math.floor((new Date(new Date().getFullYear() + 1, 0, 1) - new Date()) / (24 * 60 * 60 * 1000)))
                    }
                }
            }
        }
    }
}
