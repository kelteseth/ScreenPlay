// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Shapes
import ScreenPlaySysInfo

// Battery ring. Shows charge percentage, charging state and estimated time
// left. On desktops without a battery the widget shows a friendly note.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 260
    readonly property real designHeight: 260
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    Battery {
        id: bat
    }

    function ringColor(p) {
        if (bat.charging)
            return "#2ee6a6"
        if (p <= 15)
            return "#ff4d4d"
        if (p <= 35)
            return "#ffb347"
        return "#4fc3f7"
    }

    function timeText() {
        if (bat.charging || bat.acConnected)
            return "Charging"
        if (bat.secondsLeft <= 0)
            return ""
        var h = Math.floor(bat.secondsLeft / 3600)
        var m = Math.floor((bat.secondsLeft % 3600) / 60)
        return h + "h " + m + "m left"
    }

    Item {
        anchors.fill: parent
        visible: bat.hasBattery

        Shape {
            id: ring

            // Read here: ShapePath is not an Item, so the theme does not reach it.
            readonly property color trackColor: Material.dividerColor

            anchors.centerIn: parent
            width: 180 * root.scaleFactor
            height: 180 * root.scaleFactor

            // Track
            ShapePath {
                strokeColor: ring.trackColor
                strokeWidth: 14 * root.scaleFactor
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 90 * root.scaleFactor
                    centerY: 90 * root.scaleFactor
                    radiusX: 78 * root.scaleFactor
                    radiusY: 78 * root.scaleFactor
                    startAngle: 135
                    sweepAngle: 270
                }
            }
            // Charge arc
            ShapePath {
                strokeColor: root.ringColor(bat.percent)
                strokeWidth: 14 * root.scaleFactor
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 90 * root.scaleFactor
                    centerY: 90 * root.scaleFactor
                    radiusX: 78 * root.scaleFactor
                    radiusY: 78 * root.scaleFactor
                    startAngle: 135
                    sweepAngle: 270 * Math.max(0, bat.percent) / 100
                    Behavior on sweepAngle {
                        NumberAnimation {
                            duration: 500
                            easing.type: Easing.OutCubic
                        }
                    }
                }
            }
        }

        Column {
            anchors.centerIn: parent
            spacing: 2 * root.scaleFactor
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: bat.percent < 0 ? "?" : bat.percent + "%"
                color: Material.foreground
                font.pixelSize: Math.max(1, Math.round(44 * root.scaleFactor))
                font.weight: Font.Light
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: (bat.charging ? "⚡ " : "") + root.timeText()
                color: root.ringColor(bat.percent)
                font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
            }
        }
    }

    Text {
        visible: !bat.hasBattery
        anchors.centerIn: parent
        text: "No battery detected"
        color: Material.secondaryTextColor
        font.pixelSize: Math.max(1, Math.round(16 * root.scaleFactor))
    }
}
