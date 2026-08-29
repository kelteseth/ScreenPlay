// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import ScreenPlaySysInfo

// Classic spectrum analyzer. The C++ AudioVisualizer already smooths the bands,
// so QML just maps each value to a bar height. A short Behavior adds the final
// bit of polish and a beat pulse tints the whole widget.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 900
    readonly property real designHeight: 320
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    property color baseColor: "#00e5ff"
    property color peakColor: "#ff3d81"

    AudioVisualizer {
        id: audio
        running: true
        bandCount: 64
        gain: 1.2
        smoothing: 0.7
        onBeat: pulse.restart()
    }

    Rectangle {
        anchors.fill: parent
        color: "#0a0e14"
    }

    // Subtle flash on detected beats.
    Rectangle {
        id: beatGlow
        anchors.fill: parent
        color: root.peakColor
        opacity: 0
        NumberAnimation {
            id: pulse
            target: beatGlow
            property: "opacity"
            from: 0.18
            to: 0.0
            duration: 350
            easing.type: Easing.OutCubic
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Math.round(24 * root.scaleFactor)
        spacing: Math.max(1, Math.round(3 * root.scaleFactor))

        Repeater {
            // Band count is stable, so delegates persist and each bar animates
            // from its previous height instead of being recreated every frame.
            model: audio.bandCount
            delegate: Item {
                required property int index
                readonly property real level: audio.bands[index] ?? 0
                Layout.fillWidth: true
                Layout.fillHeight: true

                Rectangle {
                    id: bar
                    width: parent.width
                    height: Math.max(2, parent.parent.height * 0.9 * parent.level)
                    anchors.bottom: parent.bottom
                    radius: width * 0.5
                    gradient: Gradient {
                        GradientStop {
                            position: 0.0
                            color: root.peakColor
                        }
                        GradientStop {
                            position: 1.0
                            color: root.baseColor
                        }
                    }
                    Behavior on height {
                        NumberAnimation {
                            duration: 60
                            easing.type: Easing.OutQuad
                        }
                    }
                }

                // Mirror reflection for a bit of depth.
                Rectangle {
                    width: parent.width
                    height: bar.height * 0.35
                    anchors.top: parent.bottom
                    radius: width * 0.5
                    opacity: 0.15
                    gradient: Gradient {
                        GradientStop {
                            position: 0.0
                            color: root.baseColor
                        }
                        GradientStop {
                            position: 1.0
                            color: "transparent"
                        }
                    }
                    Behavior on height {
                        NumberAnimation {
                            duration: 60
                            easing.type: Easing.OutQuad
                        }
                    }
                }
            }
        }
    }

    Text {
        visible: !audio.available
        anchors.centerIn: parent
        text: "Waiting for system audio…"
        color: "#88ffffff"
        font.pixelSize: Math.max(1, Math.round(20 * root.scaleFactor))
    }
}
