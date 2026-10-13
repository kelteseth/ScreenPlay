// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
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
    readonly property real designWidth: 360
    readonly property real designHeight: 120
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Players only report the position about once a second; advance it
    // locally in between so the bar moves smoothly.
    property real displayedPosition: media.position

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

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
        anchors.margins: root.px(16)
        spacing: root.px(14)
        visible: media.available

        // Cover art, or a note glyph while there is none.
        Rectangle {
            Layout.preferredWidth: root.px(88)
            Layout.preferredHeight: Layout.preferredWidth
            Layout.alignment: Qt.AlignVCenter
            radius: root.px(10)
            color: Qt.alpha(Material.foreground, 0.08)
            clip: true

            Image {
                id: cover
                anchors.fill: parent
                source: media.artUrl
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
                sourceSize: Qt.size(width, height)
            }
            NoteGlyph {
                anchors.centerIn: parent
                size: root.px(34)
                visible: cover.status !== Image.Ready
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.px(2)

            Text {
                Layout.fillWidth: true
                text: media.player
                visible: text !== ""
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.px(11)
                font.weight: Font.DemiBold
                font.capitalization: Font.AllUppercase
                font.letterSpacing: root.px(0.8)
                elide: Text.ElideRight
            }
            Text {
                objectName: "nowPlayingTitle"
                Layout.fillWidth: true
                text: media.title !== "" ? media.title : qsTr("Unknown title")
                color: Material.foreground
                font.pixelSize: root.px(15)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: [media.artist, media.album].filter(s => s !== "").join(" — ")
                visible: text !== ""
                color: Qt.alpha(Material.foreground, 0.7)
                font.pixelSize: root.px(13)
                elide: Text.ElideRight
            }

            Item {
                Layout.fillHeight: true
            }

            // Progress track. Kept in the layout even without a duration
            // (live streams), so the controls never jump.
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(3)
                radius: height / 2
                color: Qt.alpha(Material.foreground, 0.1)
                opacity: media.duration > 0 ? 1 : 0

                Rectangle {
                    width: parent.width * Math.max(0, Math.min(1, root.displayedPosition / media.duration))
                    height: parent.height
                    radius: height / 2
                    color: Material.accent
                }
            }

            RowLayout {
                Layout.fillWidth: true
                Layout.topMargin: root.px(4)
                spacing: root.px(16)

                Text {
                    Layout.preferredWidth: root.px(36)
                    text: root.timeText(media.duration > 0 ? root.displayedPosition : -1)
                    color: Qt.alpha(Material.foreground, 0.55)
                    font.pixelSize: root.px(11)
                    font.features: {
                        "tnum": 1
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
                TransportButton {
                    kind: "previous"
                    size: root.px(14)
                    onClicked: media.previous()
                }
                TransportButton {
                    kind: media.playing ? "pause" : "play"
                    size: root.px(18)
                    onClicked: media.playPause()
                }
                TransportButton {
                    kind: "next"
                    size: root.px(14)
                    onClicked: media.next()
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    Layout.preferredWidth: root.px(36)
                    horizontalAlignment: Text.AlignRight
                    text: root.timeText(media.duration > 0 ? media.duration : -1)
                    color: Qt.alpha(Material.foreground, 0.55)
                    font.pixelSize: root.px(11)
                    font.features: {
                        "tnum": 1
                    }
                }
            }
        }
    }

    // Idle: same footprint as the playing state, so nothing resizes when a
    // track starts.
    RowLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(14)
        visible: !media.available

        Rectangle {
            Layout.preferredWidth: root.px(56)
            Layout.preferredHeight: Layout.preferredWidth
            Layout.alignment: Qt.AlignVCenter
            radius: root.px(10)
            color: Qt.alpha(Material.foreground, 0.08)

            NoteGlyph {
                anchors.centerIn: parent
                size: root.px(24)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            spacing: root.px(2)

            Text {
                Layout.fillWidth: true
                text: qsTr("Nothing playing")
                color: Material.foreground
                font.pixelSize: root.px(14)
                font.weight: Font.DemiBold
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: Qt.platform.os === "osx" ? qsTr("Start a song in Music or Spotify") : qsTr("Start playback in any media player")
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.px(12)
                elide: Text.ElideRight
            }
        }
    }

    // A beamed pair of eighth notes, drawn so it looks the same on every
    // platform and follows the theme colour.
    component NoteGlyph: Item {
        id: note
        property real size: 24
        readonly property color glyphColor: Qt.alpha(Material.foreground, 0.45)
        readonly property real stem: Math.max(1, size * 0.09)
        readonly property real head: size * 0.3

        width: size
        height: size

        Repeater {
            model: 2
            delegate: Item {
                required property int index
                // Second note sits a little higher, like the classic glyph.
                x: index * note.size * 0.5
                y: index === 0 ? 0 : -note.size * 0.08
                width: note.size * 0.5
                height: note.size

                Rectangle {
                    x: 0
                    y: note.size - note.head
                    width: note.head * 1.2
                    height: note.head
                    radius: height / 2
                    color: note.glyphColor
                }
                Rectangle {
                    x: note.head * 1.2 - note.stem
                    y: note.size * 0.12
                    width: note.stem
                    height: note.size - note.size * 0.12 - note.head / 2
                    color: note.glyphColor
                }
            }
        }
        // Beam joining the two stems; slanted to meet the raised second stem.
        Rectangle {
            x: note.head * 1.2 - note.stem
            y: note.size * 0.12
            width: note.size * 0.5 + note.stem
            height: note.stem * 1.6
            color: note.glyphColor
            transformOrigin: Item.Left
            rotation: -Math.atan2(note.size * 0.08, note.size * 0.5) * 180 / Math.PI
            antialiasing: true
        }
    }

    // Drawn rather than taken from a font, so the glyphs look the same on
    // every platform.
    component TransportButton: Item {
        id: button
        required property string kind
        property real size: 18
        signal clicked

        readonly property real s: size
        // Read here: the ShapePath below is not an Item, so the theme does not reach it.
        readonly property color glyphColor: Material.foreground
        Layout.preferredWidth: s
        Layout.preferredHeight: s
        Layout.alignment: Qt.AlignVCenter
        enabled: media.canControl
        opacity: !enabled ? 0.3 : (mouse.containsMouse ? 1 : 0.75)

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
            radius: width * 0.25
            color: button.glyphColor
        }
        Rectangle {
            visible: button.kind === "pause"
            x: button.s * 0.6
            y: button.s * 0.1
            width: button.s * 0.25
            height: button.s * 0.8
            radius: width * 0.25
            color: button.glyphColor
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
