// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// Live Twitch channels: the ones listed in channels plus everyone the
// logged-in account follows.
Item {
    id: root

    readonly property bool loggedIn: twitch.loginState === Twitch.LoginState.LoggedIn
    readonly property int liveCount: twitch.liveStreams.length

    readonly property real pad: 16
    readonly property real headerHeight: 20
    readonly property real rowHeight: 68
    readonly property real maxHeight: 420

    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it. The height follows the content: a short card
    // for the login and "nobody live" states, and room for the live list up
    // to maxHeight, after which the list scrolls.
    readonly property real designWidth: 360
    readonly property real designHeight: {
        if (!loggedIn)
            return 220
        if (liveCount === 0)
            return 140
        return Math.min(maxHeight, 2 * pad + headerHeight + 8 + liveCount * rowHeight)
    }
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property list<string> channels: ["guzu", "accchia"]

    implicitWidth: designWidth
    implicitHeight: designHeight

    function viewerText(count) {
        if (count >= 1000)
            return (count / 1000).toFixed(count >= 10000 ? 0 : 1) + "K"
        return count.toString()
    }

    Twitch {
        id: twitch
        channels: root.channels
    }

    ColumnLayout {
        anchors.fill: parent
        // The rows carry their own 8px inset for the hover highlight, so the
        // outer margin is 8 and the header and login card add the other 8.
        anchors.margins: Math.round(8 * root.scaleFactor)
        anchors.topMargin: Math.round(root.pad * root.scaleFactor)
        anchors.bottomMargin: Math.round(root.pad * root.scaleFactor)
        spacing: Math.round(8 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(root.headerHeight * root.scaleFactor)
            Layout.leftMargin: Math.round(8 * root.scaleFactor)
            Layout.rightMargin: Math.round(8 * root.scaleFactor)
            spacing: Math.round(8 * root.scaleFactor)

            Rectangle {
                Layout.preferredWidth: Math.round(8 * root.scaleFactor)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.liveCount > 0 ? "#eb0400" : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "twitchHeader"
                Layout.fillWidth: true
                text: root.loggedIn && root.liveCount > 0 ? "Twitch · " + root.liveCount + " live" : "Twitch"
                elide: Text.ElideRight
                color: Material.foreground
                opacity: 0.6
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
                font.weight: Font.DemiBold
            }
            Text {
                visible: twitch.userLogin !== ""
                text: twitch.userLogin
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: Math.round(8 * root.scaleFactor)
            Layout.rightMargin: Math.round(8 * root.scaleFactor)
            visible: !root.loggedIn
            spacing: Math.round(8 * root.scaleFactor)

            Item {
                Layout.fillHeight: true
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: twitch.loginState === Twitch.LoginState.WaitingForUser ? "Confirm this code on Twitch" : "Log in to see who is live"
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
            }
            Text {
                objectName: "twitchUserCode"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: twitch.userCode !== ""
                text: twitch.userCode
                color: Material.foreground
                font.pixelSize: Math.max(1, Math.round(26 * root.scaleFactor))
                font.weight: Font.Bold
                font.letterSpacing: Math.round(3 * root.scaleFactor)
            }
            Button {
                objectName: "twitchLoginButton"
                Layout.alignment: Qt.AlignHCenter
                highlighted: true
                Material.accent: "#9146ff"
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
                text: twitch.loginState === Twitch.LoginState.WaitingForUser ? "Open twitch.tv/activate" : "Log in with Twitch"
                onClicked: {
                    if (twitch.loginState === Twitch.LoginState.WaitingForUser)
                        Qt.openUrlExternally(twitch.verificationUri)
                    else
                        twitch.login()
                }
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                visible: twitch.errorString !== ""
                text: twitch.errorString
                color: Material.color(Material.Red)
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
            }
            Item {
                Layout.fillHeight: true
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.loggedIn && root.liveCount === 0
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: "Nobody is live right now"
            color: Material.foreground
            opacity: 0.55
            font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
        }

        ListView {
            objectName: "twitchStreamList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.loggedIn && root.liveCount > 0
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: twitch.liveStreams
            delegate: MouseArea {
                id: delegate
                required property var modelData
                required property int index

                readonly property real pad: Math.round(8 * root.scaleFactor)
                readonly property bool isLast: index === ListView.view.count - 1

                objectName: "twitchStream" + index
                width: ListView.view.width
                height: Math.round(root.rowHeight * root.scaleFactor)
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: Qt.openUrlExternally("https://www.twitch.tv/" + delegate.modelData.user_login)

                Rectangle {
                    anchors.fill: parent
                    radius: Math.round(6 * root.scaleFactor)
                    color: Qt.alpha(root.Material.foreground, delegate.pressed ? 0.1 : 0.06)
                    visible: delegate.containsMouse
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.margins: delegate.pad
                    spacing: Math.round(12 * root.scaleFactor)

                    Rectangle {
                        Layout.fillHeight: true
                        Layout.preferredWidth: Math.round(height * 16 / 9)
                        radius: Math.round(4 * root.scaleFactor)
                        color: Qt.alpha(root.Material.foreground, 0.08)
                        clip: true

                        Image {
                            anchors.fill: parent
                            source: delegate.modelData.thumbnail_url
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            // Twitch serves a fresh frame under the same URL.
                            cache: false
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: Math.round(2 * root.scaleFactor)

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: Math.round(8 * root.scaleFactor)

                            Text {
                                Layout.fillWidth: true
                                text: delegate.modelData.user_name
                                elide: Text.ElideRight
                                color: root.Material.foreground
                                font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
                                font.weight: Font.Medium
                            }
                            Text {
                                text: "● " + root.viewerText(delegate.modelData.viewer_count)
                                color: "#eb0400"
                                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                                font.weight: Font.Medium
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: delegate.modelData.game_name
                            elide: Text.ElideRight
                            // Twitch purple, darker on the light plate so it
                            // keeps its contrast.
                            color: root.Material.theme === Material.Dark ? "#a970ff" : "#772ce8"
                            font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                            font.weight: Font.Medium
                        }
                        Text {
                            Layout.fillWidth: true
                            text: delegate.modelData.title
                            textFormat: Text.PlainText
                            elide: Text.ElideRight
                            color: root.Material.foreground
                            opacity: 0.55
                            font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                        }
                    }
                }

                // Hidden next to a hovered row so the line does not cut
                // through the highlight.
                Rectangle {
                    anchors {
                        left: parent.left
                        right: parent.right
                        bottom: parent.bottom
                        leftMargin: delegate.pad
                        rightMargin: delegate.pad
                    }
                    height: 1
                    color: Qt.alpha(root.Material.foreground, 0.08)
                    visible: !delegate.isLast && !delegate.containsMouse
                }
            }
        }
    }
}
