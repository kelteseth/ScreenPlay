import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Effects

// A small themed hint that points at the control it is anchored to, similar to a
// Bootstrap tooltip: a rounded coloured box with a caret on one edge and a
// dismiss button. Position it in the parent's coordinates (e.g. just below a
// toolbar button) and call showHint() to reveal it; it closes itself again.
Popup {
    id: root

    property alias text: label.text
    property color highlightColor: Material.color(Material.Orange)
    property color textColor: "white"
    // "top": caret on the top edge, pointing up at a control above the box.
    // "bottom": caret on the bottom edge, pointing down at a control below.
    property string caretEdge: "top"
    property real caretCenterX: box.width / 2
    property int caretSize: 16
    property int maxWidth: 300
    property int autoCloseInterval: 9000

    // Half the rotated caret square's diagonal: how far it protrudes past the edge.
    readonly property real _caretProtrusion: caretSize * 0.72
    readonly property int _glowMargin: 22

    signal acknowledged

    function showHint() {
        closeTimer.restart()
        open()
    }
    function dismiss() {
        closeTimer.stop()
        close()
    }

    modal: false
    dim: false
    focus: false
    padding: 0
    closePolicy: Popup.NoAutoClose
    background: Item {}

    enter: Transition {
        ParallelAnimation {
            NumberAnimation {
                target: contentRoot
                property: "opacity"
                from: 0
                to: 1
                duration: 220
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                target: slider
                property: "y"
                from: -slider.height
                to: 0
                duration: 320
                easing.type: Easing.OutCubic
            }
        }
    }
    exit: Transition {
        NumberAnimation {
            target: contentRoot
            property: "opacity"
            from: 1
            to: 0
            duration: 300
            easing.type: Easing.InCubic
        }
    }

    contentItem: Item {
        id: contentRoot
        implicitWidth: box.width
        implicitHeight: revealClip.height + root._glowMargin

        // Toned-down glow beneath the box; kept outside the reveal clip so it is
        // not cut off, and breathes once when the hint appears.
        Rectangle {
            id: glow
            anchors.horizontalCenter: parent.horizontalCenter
            y: revealClip.height - height / 2
            width: box.width * 0.85
            height: 26
            radius: height / 2
            color: root.highlightColor
            opacity: 0
            layer.enabled: true
            layer.effect: MultiEffect {
                blurEnabled: true
                blur: 1.0
                blurMax: 48
                brightness: 0.12
            }
            SequentialAnimation on opacity {
                running: root.visible
                PauseAnimation {
                    duration: 250
                }
                NumberAnimation {
                    to: 0.4
                    duration: 550
                    easing.type: Easing.OutSine
                }
                NumberAnimation {
                    to: 0.0
                    duration: 1100
                    easing.type: Easing.InSine
                }
            }
        }

        // Clip so the box + caret reveal from the top edge as slider.y animates.
        Item {
            id: revealClip
            width: parent.width
            height: box.y + box.height
            clip: true

            Item {
                id: slider
                width: parent.width
                height: parent.height

                Rectangle {
                    id: box
                    y: root.caretEdge === "top" ? root._caretProtrusion : 0
                    width: layout.width + 32
                    height: layout.height + 24
                    radius: 10
                    color: root.highlightColor

                    Column {
                        id: layout
                        anchors.centerIn: parent
                        spacing: 12

                        Label {
                            id: label
                            anchors.horizontalCenter: parent.horizontalCenter
                            width: Math.min(implicitWidth, root.maxWidth - 32)
                            color: root.textColor
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: 14
                            font.weight: Font.Medium
                        }

                        Button {
                            id: gotItButton
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Got it")
                            flat: true
                            padding: 6
                            leftPadding: 16
                            rightPadding: 16
                            font.weight: Font.DemiBold

                            contentItem: Text {
                                text: gotItButton.text
                                font: gotItButton.font
                                color: root.textColor
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                radius: 6
                                color: gotItButton.down ? Qt.rgba(1, 1, 1, 0.32) : (gotItButton.hovered ? Qt.rgba(1, 1, 1, 0.24) : Qt.rgba(1, 1, 1, 0.16))
                                border.width: 1
                                border.color: Qt.rgba(1, 1, 1, 0.55)
                            }

                            onClicked: {
                                root.acknowledged()
                                root.dismiss()
                            }
                        }
                    }
                }

                // Caret: a square rotated 45° whose centre sits exactly on the box
                // edge, so only a clean triangle protrudes past it.
                Rectangle {
                    width: root.caretSize
                    height: root.caretSize
                    color: root.highlightColor
                    rotation: 45
                    x: root.caretCenterX - width / 2
                    y: (root.caretEdge === "top" ? box.y : box.y + box.height) - height / 2
                }
            }
        }
    }

    Timer {
        id: closeTimer
        interval: root.autoCloseInterval
        onTriggered: root.close()
    }
}
