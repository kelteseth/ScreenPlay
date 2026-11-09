// SPDX-License-Identifier: BSD-3-Clause
import QtQuick // Base types like Item, Rectangle and Text
import QtQuick.Layouts // RowLayout, ColumnLayout, ...
import QtQuick.Controls // Controls like Slider and Button
import QtQuick.Controls.Material // Material style; the theme comes from ScreenPlay

// A starting point for your own widget. It shows three things:
//  1. Property binding: the square's opacity follows the slider, no code needed.
//  2. Theming: colours come from Material.foreground / Material.accent, which
//     ScreenPlay sets to match the user's dark or light widget theme. The
//     rounded background is drawn by ScreenPlay too, so the widget does not
//     draw its own.
//  3. Scaling: sizes are multiplied by scaleFactor, so the widget stays in
//     proportion when the user resizes it.
Item {
    id: root
    // Design size this widget was laid out for. ScreenPlay opens the widget
    // at this size (implicitWidth/implicitHeight).
    readonly property real designWidth: 320
    readonly property real designHeight: 160
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(16 * root.scaleFactor)
        spacing: Math.round(8 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(16 * root.scaleFactor)

            Rectangle {
                Layout.preferredWidth: Math.round(64 * root.scaleFactor)
                Layout.preferredHeight: Layout.preferredWidth
                Layout.alignment: Qt.AlignVCenter
                radius: Math.round(12 * root.scaleFactor)
                color: Material.accent
                // Bound to the slider: whenever its value changes, this follows.
                opacity: slider.value
                // Smooths each change instead of jumping.
                Behavior on opacity {
                    NumberAnimation {
                        duration: 100
                    }
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                spacing: Math.round(4 * root.scaleFactor)

                Text {
                    Layout.fillWidth: true
                    text: qsTr("Hello, World!")
                    color: Material.foreground
                    font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    Layout.fillWidth: true
                    text: qsTr("Opacity %1%").arg(Math.round(slider.value * 100))
                    color: Qt.alpha(Material.foreground, 0.6)
                    font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
                    elide: Text.ElideRight
                }
            }
        }

        // All available controls: https://doc.qt.io/qt-6/qtquick-controls-qmlmodule.html
        Slider {
            id: slider
            Layout.fillWidth: true
            from: 0
            to: 1
            stepSize: 0.05
            value: 0.8
        }
    }
}
