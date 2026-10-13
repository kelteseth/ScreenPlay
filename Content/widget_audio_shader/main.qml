// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import ScreenPlaySysInfo

// GPU audio visualizer. All the heavy pixel work happens in the compiled
// fragment shader; QML forwards the spectrum as a 1-D texture plus a few
// summary scalars, and advances "time" once per frame via FrameAnimation
// (vsync-driven, so it stays smooth without a Timer).
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 300
    readonly property real designHeight: 300
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    AudioVisualizer {
        id: audio
        running: true
        bandCount: 64
        gain: 1.3
        smoothing: 0.85
    }

    // Encodes the spectrum into a texture: one grayscale column per band, its
    // brightness = that band's amplitude. The shader samples it by angle to get
    // the spike height. Hidden from the scene via the source's hideSource.
    Row {
        id: spectrumStrip
        width: 256
        height: 4
        Repeater {
            model: audio.bandCount
            delegate: Rectangle {
                required property int index
                width: spectrumStrip.width / audio.bandCount
                height: spectrumStrip.height
                color: {
                    const v = Math.max(0, Math.min(1, audio.bands[index] ?? 0))
                    return Qt.rgba(v, v, v, 1)
                }
            }
        }
    }

    ShaderEffectSource {
        id: spectrumTex
        sourceItem: spectrumStrip
        live: true
        hideSource: true
        smooth: true
        // Triangle mapping already folds the spectrum, so clamp the edges
        // rather than repeat - avoids blending band 0 into the last band.
        wrapMode: ShaderEffectSource.ClampToEdge
    }

    ShaderEffect {
        id: effect
        anchors.fill: parent
        // Transparent everywhere except the ring; blend over whatever is behind
        // the widget.
        blending: true

        // These property names must match the uniform block members / sampler
        // in audiovisualizer.frag (qt_Matrix / qt_Opacity are supplied by Qt).
        property real time: 0.0
        property real bass: audio.bass
        property real mid: audio.mid
        property real treble: audio.treble
        property real level: audio.level
        property vector2d resolution: Qt.vector2d(width, height)
        property variant spectrum: spectrumTex

        fragmentShader: "audiovisualizer.frag.qsb"

        FrameAnimation {
            running: true
            onTriggered: effect.time += frameTime
        }
    }

    // Sits below the ring rather than across it, so the idle ring stays clean.
    Text {
        visible: !audio.available
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: Math.round(16 * root.scaleFactor)
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: qsTr("Waiting for system audio…")
        color: Qt.alpha(Material.foreground, 0.55)
        font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
    }
}
