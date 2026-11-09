// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Particles

Rectangle {
    id: root

    // Set from the settings in project.json. ScreenPlay only sends the values
    // the user changed, so these defaults must match the "value" fields there.
    property color particleColor: "#ffb36b"
    property color glowColor: "#ff5c8a"
    property real emitRate: 80
    property real lifeSpan: 9000
    property real particleSize: 28
    property real attStrength: 8000000

    // Sizes are designed for 1080p and scale with the screen height.
    readonly property real unit: height / 1080

    anchors.fill: parent
    gradient: Gradient {
        GradientStop {
            position: 0
            color: "#05061a"
        }
        GradientStop {
            position: 0.6
            color: "#16123a"
        }
        GradientStop {
            position: 1
            color: "#3b1438"
        }
    }

    Image {
        width: root.width * 1.4
        height: root.height * 0.9
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: -height * 0.45
        source: "backgroundGlow.png"
        sourceSize: Qt.size(512, 512)

        SequentialAnimation on opacity {
            loops: Animation.Infinite
            OpacityAnimator {
                from: 0.35
                to: 0.7
                duration: 7000
                easing.type: Easing.InOutSine
            }
            OpacityAnimator {
                from: 0.7
                to: 0.35
                duration: 7000
                easing.type: Easing.InOutSine
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop {
                position: 0.55
                color: "transparent"
            }
            GradientStop {
                position: 1
                color: Qt.alpha(root.glowColor, 0.35)
            }
        }
    }

    ParticleSystem {
        id: stars
    }

    Emitter {
        anchors.fill: parent
        system: stars
        emitRate: 12
        lifeSpan: 8000
        lifeSpanVariation: 3000
        size: 5 * root.unit
        sizeVariation: 4 * root.unit
    }

    ImageParticle {
        system: stars
        source: "dot.png"
        color: "#cfd8ff"
        alpha: 0
        entryEffect: ImageParticle.Fade
    }

    ParticleSystem {
        id: embers
    }

    Emitter {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: parent.height * 0.15
        system: embers
        emitRate: root.emitRate
        lifeSpan: root.lifeSpan
        lifeSpanVariation: 2000
        size: root.particleSize * root.unit
        sizeVariation: root.particleSize * root.unit * 0.6
        endSize: root.particleSize * root.unit * 0.3
        velocity: AngleDirection {
            angle: -90
            angleVariation: 15
            magnitude: 70 * root.unit
            magnitudeVariation: 40 * root.unit
        }
    }

    Wander {
        anchors.fill: parent
        system: embers
        xVariance: 60 * root.unit
        pace: 60 * root.unit
    }

    Attractor {
        id: attractor

        system: embers
        enabled: mouse.pressed
        pointX: mouse.mouseX
        pointY: mouse.mouseY
        affectedParameter: Attractor.Acceleration
        strength: root.attStrength
        proportionalToDistance: Attractor.InverseQuadratic
        anchors.fill: parent
    }

    ImageParticle {
        system: embers
        source: "dot.png"
        color: root.particleColor
        colorVariation: 0.15
        alpha: 0
        entryEffect: ImageParticle.Fade
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
    }
}
