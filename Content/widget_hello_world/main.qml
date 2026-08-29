// SPDX-License-Identifier: BSD-3-Clause

import QtQuick // Base include for basic types like Item and Rectangle
import QtQuick.Layouts // Include for all layout types
import QtQuick.Controls // Include for all controls types like Slider
import QtQuick.Controls.Material // This includes tells qml to use Material style

Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 350
    readonly property real designHeight: 180
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(20 * root.scaleFactor)
        RowLayout {
            spacing: Math.round(20 * root.scaleFactor)
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.alignment: Qt.AlignHCenter

            Rectangle {
                implicitWidth: Math.round(100 * root.scaleFactor)
                implicitHeight: Math.round(100 * root.scaleFactor)
                Layout.alignment: Qt.AlignHCenter
                radius: Math.round(10 * root.scaleFactor)
                color: Material.color(Material.Orange)
                // Bind the value of the slider
                // to the opacity of the rectangle
                opacity: sizeSlider.value
                // Animate the opacity change to make it smooth
                Behavior on opacity {
                    NumberAnimation {
                        duration: 100
                    }
                }
            }

            Label {
                text: "Slider value: " + Math.floor(sizeSlider.value * 100) + "%"
                font.pointSize: Math.max(1, Math.round(11 * root.scaleFactor))
                Layout.alignment: Qt.AlignHCenter
            }
        }

        // See all available controls like Buttons, TextFields, etc. here:
        // https://doc.qt.io/qt-6/qtquick-controls2-qmlmodule.html
        Slider {
            id: sizeSlider
            Layout.alignment: Qt.AlignHCenter
            from: 0
            value: 0.8
            stepSize: 0.1
            to: 1
        }
    }
}
