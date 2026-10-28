// SPDX-License-Identifier: BSD-3-Clause
import QtQuick

Item {
    id: root

    // Set from the settings in project.json. ScreenPlay only sends the values
    // the user changed, so these defaults must match the "value" fields there.
    property color lowColor: "#40ff8c"
    property color highColor: "#994dff"
    property color skyColor: "#0b1a3a"
    property real intensity: 4
    property real speed: 1

    anchors.fill: parent

    // The aurora is soft, so it renders at half size and is scaled up. That
    // keeps the shader cheap on 4K screens.
    ShaderEffect {
        id: aurora

        property real time: 0
        property real intensity: root.intensity
        property vector2d resolution: Qt.vector2d(width, height)
        property color lowColor: root.lowColor
        property color highColor: root.highColor
        property color skyColor: root.skyColor

        width: root.width / 2
        height: root.height / 2
        scale: 2
        transformOrigin: Item.TopLeft
        fragmentShader: "aurora.frag.qsb"

        FrameAnimation {
            running: true
            onTriggered: aurora.time += frameTime * root.speed
        }
    }
}
