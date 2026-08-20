// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import ScreenPlayAudio

// GPU audio visualizer. All the heavy pixel work happens in the compiled
// fragment shader; QML only forwards the smoothed spectrum summary as uniforms
// and advances "time" once per frame via FrameAnimation (vsync-driven, so it
// stays smooth without a Timer).
Item {
    id: root
    implicitWidth: 800
    implicitHeight: 800

    AudioVisualizer {
        id: audio
        running: true
        bandCount: 32
        gain: 1.3
        smoothing: 0.72
    }

    Rectangle {
        anchors.fill: parent
        color: "black"
    }

    ShaderEffect {
        id: effect
        anchors.fill: parent

        // These property names must match the uniform block members in
        // audiovisualizer.frag (qt_Matrix / qt_Opacity are supplied by Qt).
        property real time: 0.0
        property real bass: audio.bass
        property real mid: audio.mid
        property real treble: audio.treble
        property real level: audio.level
        property vector2d resolution: Qt.vector2d(width, height)

        fragmentShader: "audiovisualizer.frag.qsb"

        FrameAnimation {
            running: true
            onTriggered: effect.time += frameTime
        }
    }

    Text {
        visible: !audio.available
        anchors.centerIn: parent
        text: "Waiting for system audio…"
        color: "#88ffffff"
        font.pixelSize: 20
    }
}
