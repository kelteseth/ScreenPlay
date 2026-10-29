// SPDX-License-Identifier: BSD-3-Clause
import QtQuick

Item {
    id: root

    // Set from the settings in project.json. ScreenPlay only sends the values
    // the user changed, so these defaults must match the "value" fields there.
    property color lowColor: "#40ff8c"
    property color highColor: "#994dff"
    property color skyColor: "#0b1a3a"
    property real colorful: 0.7
    property real intensity: 4
    property real speed: 1

    property real time: 0

    anchors.fill: parent

    FrameAnimation {
        running: true
        onTriggered: root.time += frameTime * root.speed
    }

    ShaderEffect {
        objectName: "auroraSky"

        property real time: root.time
        property vector2d resolution: Qt.vector2d(width, height)
        property color skyColor: root.skyColor
        property color lowColor: root.lowColor

        anchors.fill: parent
        fragmentShader: "sky.frag"
    }

    // The aurora is nearly all of this wallpaper's GPU cost, and it is soft, so
    // it renders into a half-size texture that is stretched over the screen.
    // That more than halves the cost. Scaling a small item up does not help:
    // the shader still runs for every screen pixel the item covers.
    ShaderEffect {
        objectName: "auroraLights"

        property real time: root.time
        property real intensity: root.intensity
        property real colorful: root.colorful
        property vector2d resolution: Qt.vector2d(width, height)
        property color lowColor: root.lowColor
        property color highColor: root.highColor

        anchors.fill: parent
        layer.enabled: true
        layer.smooth: true
        layer.textureSize: Qt.size(width / 2, height / 2)
        fragmentShader: "aurora.frag"
    }

    ShaderEffect {
        objectName: "auroraLand"

        property real time: root.time
        property real colorful: root.colorful
        property vector2d resolution: Qt.vector2d(width, height)
        property color skyColor: root.skyColor
        property color lowColor: root.lowColor

        anchors.fill: parent
        fragmentShader: "land.frag"
    }
}
