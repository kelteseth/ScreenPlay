// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlaySysInfo

// The track the system is playing, with cover art, progress and playback
// controls. Works with any player that reports a media session on Windows or
// MPRIS on Linux; on macOS with Music and Spotify.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 460
    readonly property real designHeight: 180
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Players only report the position about once a second; advance it
    // locally in between so the bar moves smoothly.
    property real displayedPosition: media.position

    implicitWidth: designWidth
    implicitHeight: designHeight

    function timeText(ms) {
        if (ms < 0)
            return "--:--"
        const total = Math.floor(ms / 1000)
        const seconds = total % 60
        return Math.floor(total / 60) + ":" + (seconds < 10 ? "0" : "") + seconds
    }

    NowPlaying {
        id: media
        onChanged: root.displayedPosition = media.position
    }

    FrameAnimation {
        running: media.playing && media.duration > 0
        onTriggered: root.displayedPosition = Math.min(media.duration, root.displayedPosition + frameTime * 1000)
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: Math.round(18 * root.scaleFactor)
        spacing: Math.round(16 * root.scaleFactor)
        visible: media.available

        Rectangle {
            Layout.preferredWidth: Math.round(144 * root.scaleFactor)
            Layout.preferredHeight: Layout.preferredWidth
            radius: Math.round(8 * root.scaleFactor)
            color: Material.dividerColor
            clip: true

            Image {
                id: cover
                anchors.fill: parent
                source: media.artUrl
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize: Qt.size(width, height)
            }
            Text {
                anchors.centerIn: parent
                visible: cover.status !== Image.Ready
                text: "♪"
                color: Material.hintTextColor
                font.pixelSize: Math.max(1, Math.round(56 * root.scaleFactor))
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(4 * root.scaleFactor)

            Text {
                Layout.fillWidth: true
                text: media.player
                color: "#ff8f00"
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                font.capitalization: Font.AllUppercase
                font.letterSpacing: 1
                elide: Text.ElideRight
            }
            Text {
                objectName: "nowPlayingTitle"
                Layout.fillWidth: true
                text: media.title !== "" ? media.title : "Unknown title"
                color: Material.foreground
                font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: [media.artist, media.album].filter(s => s !== "").join(" — ")
                color: Material.secondaryTextColor
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
                elide: Text.ElideRight
            }

            Item {
                Layout.fillHeight: true
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.max(2, Math.round(4 * root.scaleFactor))
                radius: height / 2
                color: Material.dividerColor
                visible: media.duration > 0
                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, root.displayedPosition / media.duration))
                    height: parent.height
                    radius: height / 2
                    color: Material.foreground
                }
            }

            RowLayout {
                Layout.fillWidth: true
                spacing: Math.round(14 * root.scaleFactor)

                Text {
                    text: root.timeText(media.duration > 0 ? root.displayedPosition : -1)
                    color: Material.secondaryTextColor
                    font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                    Layout.preferredWidth: Math.round(40 * root.scaleFactor)
                }
                Item {
                    Layout.fillWidth: true
                }
                TransportButton {
                    kind: "previous"
                    onClicked: media.previous()
                }
                TransportButton {
                    kind: media.playing ? "pause" : "play"
                    onClicked: media.playPause()
                }
                TransportButton {
                    kind: "next"
                    onClicked: media.next()
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    text: root.timeText(media.duration)
                    color: Material.secondaryTextColor
                    font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                    horizontalAlignment: Text.AlignRight
                    Layout.preferredWidth: Math.round(40 * root.scaleFactor)
                }
            }
        }
    }

    Text {
        visible: !media.available
        anchors.centerIn: parent
        width: parent.width * 0.8
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        text: Qt.platform.os === "osx" ? "Nothing playing in Music or Spotify" : "Nothing playing"
        color: Material.secondaryTextColor
        font.pixelSize: Math.max(1, Math.round(15 * root.scaleFactor))
    }

    // Drawn rather than taken from a font, so the glyphs look the same on
    // every platform.
    component TransportButton: Item {
        id: button
        required property string kind
        signal clicked

        readonly property real s: Math.round(22 * root.scaleFactor)
        // Read here: the ShapePath below is not an Item, so the theme does not reach it.
        readonly property color glyphColor: Material.foreground
        Layout.preferredWidth: s
        Layout.preferredHeight: s
        enabled: media.canControl
        opacity: !enabled ? 0.3 : (mouse.containsMouse ? 1 : 0.8)

        Shape {
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer

            // Triangle: play points right, previous/next flank a bar.
            ShapePath {
                fillColor: button.kind === "pause" ? "transparent" : button.glyphColor
                strokeColor: "transparent"
                PathPolyline {
                    path: {
                        const s = button.s
                        switch (button.kind) {
                        case "play":
                            return [Qt.point(s * 0.2, 0), Qt.point(s, s / 2), Qt.point(s * 0.2, s), Qt.point(s * 0.2, 0)]
                        case "next":
                            return [Qt.point(0, s * 0.1), Qt.point(s * 0.75, s / 2), Qt.point(0, s * 0.9), Qt.point(0, s * 0.1)]
                        case "previous":
                            return [Qt.point(s, s * 0.1), Qt.point(s * 0.25, s / 2), Qt.point(s, s * 0.9), Qt.point(s, s * 0.1)]
                        }
                        return []
                    }
                }
            }
        }
        // The bar of next/previous, or the two bars of pause.
        Rectangle {
            visible: button.kind !== "play"
            x: button.kind === "next" ? button.s * 0.78 : (button.kind === "previous" ? 0 : button.s * 0.15)
            y: button.s * 0.1
            width: button.s * (button.kind === "pause" ? 0.25 : 0.18)
            height: button.s * 0.8
            color: Material.foreground
        }
        Rectangle {
            visible: button.kind === "pause"
            x: button.s * 0.6
            y: button.s * 0.1
            width: button.s * 0.25
            height: button.s * 0.8
            color: Material.foreground
        }

        MouseArea {
            id: mouse
            anchors.fill: parent
            anchors.margins: -Math.round(6 * root.scaleFactor)
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: button.clicked()
        }
    }
}
