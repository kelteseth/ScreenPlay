// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlaySysInfo

// Wi-Fi network name and signal strength as the familiar fan of arcs.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 300
    readonly property real designHeight: 220
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property int bars: wifi.connected ? Math.max(1, Math.ceil(wifi.signalPercent / 25)) : 0

    implicitWidth: designWidth
    implicitHeight: designHeight

    function signalColor() {
        if (wifi.signalPercent >= 60)
            return "#2ee6a6"
        if (wifi.signalPercent >= 30)
            return "#ffb347"
        return "#ff5c5c"
    }

    WiFi {
        id: wifi
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(20 * root.scaleFactor)
        spacing: Math.round(6 * root.scaleFactor)

        Item {
            id: fan
            Layout.fillWidth: true
            Layout.fillHeight: true

            readonly property real radius: Math.min(width / 2, height) * 0.95

            Repeater {
                model: 4
                delegate: Shape {
                    id: arc
                    required property int index
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    // index 0 is the dot at the bottom, 3 the widest arc.
                    readonly property real r: fan.radius * (index + 1) / 4
                    readonly property bool lit: index < root.bars
                    // Read on the Shape: ShapePath is not an Item, so the theme does not reach it.
                    readonly property color trackColor: Material.dividerColor

                    ShapePath {
                        strokeColor: arc.lit ? root.signalColor() : arc.trackColor
                        strokeWidth: arc.index === 0 ? 0 : Math.max(2, fan.radius * 0.11)
                        fillColor: arc.index === 0 ? strokeColor : "transparent"
                        capStyle: ShapePath.RoundCap
                        Behavior on strokeColor {
                            ColorAnimation {
                                duration: 300
                            }
                        }
                        PathAngleArc {
                            centerX: fan.width / 2
                            centerY: fan.height
                            radiusX: arc.index === 0 ? fan.radius * 0.12 : arc.r - fan.radius * 0.06
                            radiusY: radiusX
                            startAngle: arc.index === 0 ? 180 : 225
                            sweepAngle: arc.index === 0 ? 180 : 90
                        }
                    }
                }
            }
        }

        Text {
            objectName: "wifiNetworkName"
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: {
                if (!wifi.available)
                    return "No Wi-Fi adapter"
                if (!wifi.connected)
                    return "Not connected"
                if (wifi.ssid !== "")
                    return wifi.ssid
                return "Connected"
            }
            color: Material.foreground
            font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: text !== ""
            text: {
                if (!wifi.connected)
                    return wifi.interfaceName
                const parts = []
                if (wifi.signalPercent >= 0)
                    parts.push(wifi.signalPercent + "%")
                if (wifi.rssi !== 0)
                    parts.push(wifi.rssi + " dBm")
                if (wifi.ssidRestricted)
                    parts.push("allow location access to show the network name")
                return parts.join(" · ")
            }
            color: Material.secondaryTextColor
            font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
        }
    }
}
