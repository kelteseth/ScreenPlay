// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// Mirrored spectrum bars that grow up and down from a centre line. The C++
// AudioVisualizer already smooths the bands, so QML just maps each value to a
// bar height. When nothing plays the bars rest in a low, static arc instead of
// collapsing to a line, so the widget still reads as a visualizer.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 400
    readonly property real designHeight: 160
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Read here: GradientStop is not an Item, so the theme does not reach it.
    readonly property color accent: Material.accent
    // Briefly brightens the bars on a detected beat, then fades back.
    property real beatPulse: 0

    implicitWidth: designWidth
    implicitHeight: designHeight

    AudioVisualizer {
        id: audio
        running: true
        bandCount: 32
        gain: 1.2
        smoothing: 0.7
        onBeat: pulse.restart()
    }

    NumberAnimation {
        id: pulse
        target: root
        property: "beatPulse"
        from: 1
        to: 0
        duration: 350
        easing.type: Easing.OutCubic
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(16 * root.scaleFactor)
        spacing: Math.round(8 * root.scaleFactor)

        Row {
            id: bars

            readonly property real barWidth: Math.max(1, (width - spacing * (audio.bandCount - 1)) / audio.bandCount)

            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.max(1, Math.round(4 * root.scaleFactor))

            Repeater {
                // Band count is stable, so delegates persist and each bar
                // animates from its previous height instead of being recreated
                // every frame.
                model: audio.bandCount
                delegate: Item {
                    id: band
                    required property int index
                    // A gentle arc, highest in the middle, used as the floor.
                    readonly property real resting: 0.05 + 0.05 * Math.sin(Math.PI * index / Math.max(1, audio.bandCount - 1))
                    readonly property real level: Math.max(resting, Math.min(1, audio.bands[index] ?? 0))

                    width: bars.barWidth
                    height: bars.height

                    Rectangle {
                        anchors.verticalCenter: parent.verticalCenter
                        width: parent.width
                        height: Math.max(width, parent.height * band.level)
                        radius: width / 2
                        opacity: 0.8 + 0.2 * root.beatPulse
                        // Solid tips fading towards the centre line.
                        gradient: Gradient {
                            GradientStop {
                                position: 0.0
                                color: root.accent
                            }
                            GradientStop {
                                position: 0.5
                                color: Qt.alpha(root.accent, 0.55)
                            }
                            GradientStop {
                                position: 1.0
                                color: root.accent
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
            Layout.fillWidth: true
            visible: !audio.available
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: qsTr("Waiting for system audio…")
            color: Qt.alpha(Material.foreground, 0.55)
            font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
        }
    }
}
