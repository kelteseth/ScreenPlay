// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlaySysInfo

// Battery level as a drawn battery glyph with the charge percentage, the
// charging state and the estimated time left. Desktops without a battery get
// a compact note instead.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 260
    readonly property real designHeight: 140
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color chargeColor: Material.color(Material.Green, dark ? Material.Shade300 : Material.Shade600)
    readonly property color lowColor: Material.color(Material.Red, dark ? Material.Shade300 : Material.Shade600)
    readonly property bool low: !bat.acConnected && !bat.charging && bat.percent >= 0 && bat.percent <= 20
    readonly property color levelColor: bat.charging ? chargeColor : (low ? lowColor : Material.accent)

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(v) {
        return Math.round(v * root.scaleFactor)
    }

    function fontPx(v) {
        return Math.max(1, Math.round(v * root.scaleFactor))
    }

    function durationText(seconds) {
        const h = Math.floor(seconds / 3600)
        const m = Math.floor((seconds % 3600) / 60)
        return h > 0 ? h + "h " + m + "m" : m + "m"
    }

    // The backends only estimate runtime while discharging.
    function statusText() {
        if (bat.charging)
            return qsTr("Charging")
        if (bat.acConnected)
            return bat.percent >= 95 ? qsTr("Fully charged") : qsTr("Plugged in")
        if (bat.secondsLeft > 0)
            return qsTr("%1 left").arg(durationText(bat.secondsLeft))
        return qsTr("On battery")
    }

    Battery {
        id: bat
    }

    Label {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.margins: root.px(16)
        text: qsTr("Battery")
        opacity: 0.6
        font.pixelSize: root.fontPx(12)
        font.weight: Font.DemiBold
    }

    RowLayout {
        objectName: "batteryContent"
        visible: bat.hasBattery
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: root.px(16)
        spacing: root.px(16)

        BatteryGlyph {
            level: Math.max(0, bat.percent) / 100
            fillColor: root.levelColor
            Layout.alignment: Qt.AlignVCenter
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Label {
                objectName: "batteryPercentLabel"
                text: bat.percent < 0 ? "–" : bat.percent + "%"
                font.pixelSize: root.fontPx(34)
                font.weight: Font.Medium
            }
            RowLayout {
                spacing: root.px(4)

                Shape {
                    id: bolt
                    // Read here: ShapePath is not an Item, so the theme does not reach it.
                    readonly property color boltColor: root.chargeColor

                    visible: bat.charging
                    preferredRendererType: Shape.CurveRenderer
                    Layout.preferredWidth: root.px(8)
                    Layout.preferredHeight: root.px(12)

                    ShapePath {
                        strokeWidth: -1
                        fillColor: bolt.boltColor
                        startX: bolt.width * 0.6
                        startY: 0
                        PathLine {
                            x: 0
                            y: bolt.height * 0.56
                        }
                        PathLine {
                            x: bolt.width * 0.45
                            y: bolt.height * 0.56
                        }
                        PathLine {
                            x: bolt.width * 0.35
                            y: bolt.height
                        }
                        PathLine {
                            x: bolt.width
                            y: bolt.height * 0.4
                        }
                        PathLine {
                            x: bolt.width * 0.55
                            y: bolt.height * 0.4
                        }
                        PathLine {
                            x: bolt.width * 0.6
                            y: 0
                        }
                    }
                }
                Label {
                    objectName: "batteryStatusLabel"
                    text: root.statusText()
                    color: bat.charging ? root.chargeColor : (root.low ? root.lowColor : Material.foreground)
                    opacity: bat.charging || root.low ? 1 : 0.6
                    font.pixelSize: root.fontPx(12)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
        }
    }

    ColumnLayout {
        objectName: "noBatteryContent"
        visible: !bat.hasBattery
        anchors.centerIn: parent
        anchors.verticalCenterOffset: root.px(8)
        spacing: root.px(4)

        BatteryGlyph {
            level: 0
            opacity: 0.5
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: root.px(4)
        }
        Label {
            text: qsTr("No battery")
            opacity: 0.6
            font.pixelSize: root.fontPx(13)
            Layout.alignment: Qt.AlignHCenter
        }
        Label {
            text: qsTr("This computer runs on mains power")
            opacity: 0.55
            font.pixelSize: root.fontPx(11)
            Layout.alignment: Qt.AlignHCenter
        }
    }

    component BatteryGlyph: Item {
        id: glyph
        property real level: 0
        property color fillColor: Material.accent
        readonly property real border: Math.max(1, root.px(2))

        implicitWidth: root.px(60)
        implicitHeight: root.px(30)

        Rectangle {
            id: body
            width: glyph.width - root.px(4)
            height: glyph.height
            radius: root.px(7)
            color: "transparent"
            border.width: glyph.border
            border.color: Qt.alpha(Material.foreground, 0.45)

            Rectangle {
                readonly property real inset: glyph.border + Math.max(1, root.px(2))
                x: inset
                y: inset
                height: body.height - inset * 2
                width: Math.max(0, (body.width - inset * 2) * Math.min(1, glyph.level))
                radius: Math.max(0, body.radius - inset)
                color: glyph.fillColor
                Behavior on width {
                    NumberAnimation {
                        duration: 500
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }
        // Terminal nub.
        Rectangle {
            anchors.left: body.right
            anchors.leftMargin: Math.max(1, root.px(1))
            anchors.verticalCenter: body.verticalCenter
            width: root.px(3)
            height: body.height * 0.4
            radius: width / 2
            color: Qt.alpha(Material.foreground, 0.45)
        }
    }
}
