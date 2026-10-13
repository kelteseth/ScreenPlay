// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlaySysInfo

// Wi-Fi network name and signal strength: a fan of arcs lit by strength next
// to the network name, with percentage, dBm and adapter as meta text.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 300
    readonly property real designHeight: 124
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // 0 = nothing lit, 1 = only the dot, 4 = dot and all three arcs.
    readonly property int bars: wifi.connected ? Math.max(1, Math.min(4, Math.ceil(wifi.signalPercent / 25))) : 0

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    WiFi {
        id: wifi
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        Item {
            id: fan

            readonly property real radius: Math.min(width / 2, height)
            // Read here: ShapePath is not an Item, so the theme does not reach it.
            readonly property color litColor: Material.accent
            readonly property color trackColor: Qt.alpha(Material.foreground, 0.12)

            Layout.preferredWidth: root.px(56)
            Layout.preferredHeight: root.px(40)
            Layout.alignment: Qt.AlignVCenter

            Repeater {
                model: 4
                delegate: Shape {
                    id: arc
                    required property int index
                    // index 0 is the dot at the bottom, 3 the widest arc.
                    readonly property bool lit: index < root.bars
                    readonly property real stroke: Math.max(2, fan.radius * 0.14)

                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer

                    ShapePath {
                        strokeColor: arc.index === 0 ? "transparent" : (arc.lit ? fan.litColor : fan.trackColor)
                        strokeWidth: arc.stroke
                        fillColor: arc.index === 0 ? (arc.lit ? fan.litColor : fan.trackColor) : "transparent"
                        capStyle: ShapePath.RoundCap
                        Behavior on strokeColor {
                            ColorAnimation {
                                duration: 300
                            }
                        }
                        Behavior on fillColor {
                            ColorAnimation {
                                duration: 300
                            }
                        }
                        // Arcs are inset by half a stroke so the round caps
                        // stay inside the item.
                        PathAngleArc {
                            centerX: fan.width / 2
                            centerY: fan.height - arc.stroke / 2
                            radiusX: arc.index === 0 ? arc.stroke * 0.9 : (fan.radius - arc.stroke) * arc.index / 3
                            radiusY: radiusX
                            startAngle: arc.index === 0 ? 180 : 225
                            sweepAngle: arc.index === 0 ? 180 : 90
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: root.px(2)

            Text {
                Layout.fillWidth: true
                text: qsTr("Wi-Fi")
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.px(12)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }

            Text {
                objectName: "wifiNetworkName"
                Layout.fillWidth: true
                elide: Text.ElideRight
                text: {
                    if (!wifi.available)
                        return qsTr("No Wi-Fi adapter")
                    if (!wifi.connected)
                        return qsTr("Not connected")
                    if (wifi.ssid !== "")
                        return wifi.ssid
                    return qsTr("Connected")
                }
                color: wifi.connected ? Material.foreground : Qt.alpha(Material.foreground, 0.7)
                font.pixelSize: root.px(18)
                font.weight: Font.DemiBold
            }

            Text {
                Layout.fillWidth: true
                elide: Text.ElideRight
                visible: text !== ""
                text: {
                    const parts = []
                    if (wifi.connected) {
                        if (wifi.signalPercent >= 0)
                            parts.push(wifi.signalPercent + "%")
                        if (wifi.rssi !== 0)
                            parts.push(wifi.rssi + " dBm")
                    } else if (wifi.available) {
                        parts.push(qsTr("Off or no network joined"))
                    }
                    if (wifi.interfaceName !== "")
                        parts.push(wifi.interfaceName)
                    return parts.join(" · ")
                }
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.px(11)
                font.features: {
                    "tnum": 1
                }
            }

            // macOS and Windows 11 24H2 hide the network name from apps
            // without location access; say so instead of looking broken.
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                maximumLineCount: 2
                elide: Text.ElideRight
                visible: wifi.connected && wifi.ssidRestricted
                text: Qt.platform.os === "osx" ? qsTr("Name hidden by macOS. Allow Location access to show it.") : qsTr("Name hidden by the system. Allow location access to show it.")
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.px(11)
            }
        }
    }
}
