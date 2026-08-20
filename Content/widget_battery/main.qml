// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Shapes
import ScreenPlaySysInfo

// Battery ring. Shows charge percentage, charging state and estimated time
// left. On desktops without a battery the widget shows a friendly note.
Item {
    id: root
    implicitWidth: 260
    implicitHeight: 260

    Battery {
        id: bat
    }

    function ringColor(p) {
        if (bat.charging)
            return "#2ee6a6";
        if (p <= 15)
            return "#ff4d4d";
        if (p <= 35)
            return "#ffb347";
        return "#4fc3f7";
    }

    function timeText() {
        if (bat.charging || bat.acConnected)
            return "Charging";
        if (bat.secondsLeft <= 0)
            return "";
        var h = Math.floor(bat.secondsLeft / 3600);
        var m = Math.floor((bat.secondsLeft % 3600) / 60);
        return h + "h " + m + "m left";
    }

    Rectangle {
        anchors.fill: parent
        color: "#101418"
        radius: 16
    }

    Item {
        anchors.fill: parent
        visible: bat.hasBattery

        Shape {
            anchors.centerIn: parent
            width: 180
            height: 180

            // Track
            ShapePath {
                strokeColor: "#242b33"
                strokeWidth: 14
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 90
                    centerY: 90
                    radiusX: 78
                    radiusY: 78
                    startAngle: 135
                    sweepAngle: 270
                }
            }
            // Charge arc
            ShapePath {
                strokeColor: root.ringColor(bat.percent)
                strokeWidth: 14
                fillColor: "transparent"
                capStyle: ShapePath.RoundCap
                PathAngleArc {
                    centerX: 90
                    centerY: 90
                    radiusX: 78
                    radiusY: 78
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
            spacing: 2
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: bat.percent < 0 ? "?" : bat.percent + "%"
                color: "white"
                font.pixelSize: 44
                font.weight: Font.Light
            }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                text: (bat.charging ? "⚡ " : "") + root.timeText()
                color: root.ringColor(bat.percent)
                font.pixelSize: 14
            }
        }
    }

    Text {
        visible: !bat.hasBattery
        anchors.centerIn: parent
        text: "No battery detected"
        color: "#88ffffff"
        font.pixelSize: 16
    }
}
