// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

// Hours and minutes large, seconds small beside them, the date below in the
// user's locale. Tabular figures keep the digits from shifting every second.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 260
    readonly property real designHeight: 130
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property date now: new Date()

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    // Short interval so the seconds flip close to the real second boundary.
    Timer {
        interval: 250
        running: true
        repeat: true
        triggeredOnStart: true
        onTriggered: root.now = new Date()
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 2 * root.px(16)
        spacing: root.px(2)

        RowLayout {
            Layout.alignment: Qt.AlignHCenter
            spacing: root.px(4)

            Text {
                objectName: "clockTime"
                Layout.alignment: Qt.AlignBaseline
                text: Qt.formatTime(root.now, "HH:mm")
                color: Material.foreground
                font.pixelSize: root.px(44)
                font.weight: Font.Light
                font.features: {
                    "tnum": 1
                }
            }
            Text {
                Layout.alignment: Qt.AlignBaseline
                text: Qt.formatTime(root.now, "ss")
                color: Material.accent
                font.pixelSize: root.px(18)
                font.weight: Font.Medium
                font.features: {
                    "tnum": 1
                }
            }
        }

        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: root.now.toLocaleDateString(Qt.locale(), "dddd, d MMMM yyyy")
            color: Qt.alpha(Material.foreground, 0.6)
            font.pixelSize: root.px(13)
        }
    }
}
