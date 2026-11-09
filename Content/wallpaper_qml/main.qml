// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Shapes

Rectangle {
    id: root

    // Set from the settings in project.json. ScreenPlay only sends the values
    // the user changed, so these defaults must match the "value" fields there.
    property color accentColor: "#ff6f91"
    property string greeting: "Hello World"

    property int counter: 0
    // Sizes are designed for 1080p and scale with the screen height.
    readonly property real unit: height / 1080

    anchors.fill: parent
    Material.theme: Material.Dark
    Material.accent: root.accentColor

    gradient: Gradient {
        GradientStop {
            position: 0
            color: "#141e46"
        }
        GradientStop {
            position: 1
            color: "#3a1c4a"
        }
    }

    Repeater {
        model: [
            {
                "size": 0.55,
                "x": 0.05,
                "y": 0.1,
                "color": root.accentColor,
                "duration": 23000
            },
            {
                "size": 0.45,
                "x": 0.6,
                "y": 0.45,
                "color": "#4f7bff",
                "duration": 29000
            },
            {
                "size": 0.35,
                "x": 0.35,
                "y": 0.6,
                "color": "#20d4b4",
                "duration": 19000
            }
        ]

        delegate: Shape {
            id: orb

            required property var modelData

            width: root.width * modelData.size
            height: width
            x: root.width * modelData.x
            y: root.height * modelData.y

            ShapePath {
                strokeWidth: -1
                fillGradient: RadialGradient {
                    centerX: orb.width / 2
                    centerY: orb.height / 2
                    centerRadius: orb.width / 2
                    focalX: centerX
                    focalY: centerY
                    GradientStop {
                        position: 0
                        color: Qt.alpha(orb.modelData.color, 0.35)
                    }
                    GradientStop {
                        position: 1
                        color: Qt.alpha(orb.modelData.color, 0)
                    }
                }

                PathAngleArc {
                    centerX: orb.width / 2
                    centerY: orb.height / 2
                    radiusX: orb.width / 2
                    radiusY: orb.height / 2
                    sweepAngle: 360
                }
            }

            SequentialAnimation on y {
                loops: Animation.Infinite
                NumberAnimation {
                    to: root.height * (orb.modelData.y - 0.15)
                    duration: orb.modelData.duration
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    to: root.height * orb.modelData.y
                    duration: orb.modelData.duration
                    easing.type: Easing.InOutSine
                }
            }

            SequentialAnimation on x {
                loops: Animation.Infinite
                NumberAnimation {
                    to: root.width * (orb.modelData.x + 0.1)
                    duration: orb.modelData.duration * 1.3
                    easing.type: Easing.InOutSine
                }
                NumberAnimation {
                    to: root.width * orb.modelData.x
                    duration: orb.modelData.duration * 1.3
                    easing.type: Easing.InOutSine
                }
            }
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        spacing: 12 * root.unit

        Text {
            Layout.alignment: Qt.AlignHCenter
            text: root.greeting
            color: "white"
            font.pixelSize: 120 * root.unit
            font.weight: Font.Black
            font.letterSpacing: -2 * root.unit
        }

        Text {
            id: clock

            Layout.alignment: Qt.AlignHCenter
            color: Qt.alpha("white", 0.8)
            font.pixelSize: 32 * root.unit
            font.weight: Font.Light
            text: Qt.formatDateTime(new Date(), "dddd, d MMMM  ·  hh:mm")

            Timer {
                interval: 1000
                running: true
                repeat: true
                onTriggered: clock.text = Qt.formatDateTime(new Date(), "dddd, d MMMM  ·  hh:mm")
            }
        }

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            // The controls have fixed 1080p sizes, so the card scales as a whole.
            // scale does not change the layout size, so the margin makes room.
            Layout.topMargin: 48 * root.unit + height * (root.unit - 1) / 2
            scale: root.unit
            Layout.preferredWidth: card.implicitWidth + 64
            Layout.preferredHeight: card.implicitHeight + 48
            radius: 24
            color: Qt.alpha("white", 0.07)
            border.color: Qt.alpha("white", 0.15)

            ColumnLayout {
                id: card

                anchors.centerIn: parent
                spacing: 12

                Text {
                    Layout.alignment: Qt.AlignHCenter
                    text: root.counter === 0 ? "This wallpaper is a QML app. Try it!" : "Clicked %1 times".arg(root.counter)
                    color: "white"
                    font.pixelSize: 18
                }

                RowLayout {
                    spacing: 16

                    TextField {
                        Layout.preferredWidth: 300
                        placeholderText: "Type a new greeting"
                        onTextEdited: root.greeting = text === "" ? "Hello World" : text
                    }

                    Button {
                        text: "Click me"
                        highlighted: true
                        onClicked: root.counter++
                    }
                }
            }
        }
    }
}
