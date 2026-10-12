// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// Live Twitch channels: the ones listed in channels plus everyone the
// logged-in account follows.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 380
    readonly property real designHeight: 420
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
        anchors.margins: Math.round(18 * root.scaleFactor)
        spacing: Math.round(10 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true
            spacing: Math.round(8 * root.scaleFactor)

            Rectangle {
                Layout.preferredWidth: Math.round(10 * root.scaleFactor)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: twitch.liveStreams.length > 0 ? "#eb0400" : Material.hintTextColor
            }
            Text {
                objectName: "twitchHeader"
                Layout.fillWidth: true
                text: twitch.loginState === Twitch.LoginState.LoggedIn ? twitch.liveStreams.length + " live" : "Twitch"
                color: Material.foreground
                font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                font.weight: Font.DemiBold
            }
            Text {
                visible: twitch.userLogin !== ""
                text: twitch.userLogin
                color: Material.secondaryTextColor
                font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: twitch.loginState !== Twitch.LoginState.LoggedIn
            spacing: Math.round(10 * root.scaleFactor)

            Item {
                Layout.fillHeight: true
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: twitch.loginState === Twitch.LoginState.WaitingForUser ? "Confirm this code on Twitch" : "Log in to see who is live"
                color: Material.secondaryTextColor
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
            }
            Text {
                objectName: "twitchUserCode"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: twitch.userCode !== ""
                text: twitch.userCode
                color: Material.foreground
                font.pixelSize: Math.max(1, Math.round(30 * root.scaleFactor))
                font.weight: Font.Bold
                font.letterSpacing: Math.round(3 * root.scaleFactor)
            }
            Button {
                objectName: "twitchLoginButton"
                Layout.alignment: Qt.AlignHCenter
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
                color: "#ff5c5c"
                font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
            }
            Item {
                Layout.fillHeight: true
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: twitch.loginState === Twitch.LoginState.LoggedIn && twitch.liveStreams.length === 0
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: "Nobody is live"
            color: Material.hintTextColor
            font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
        }

        ListView {
            objectName: "twitchStreamList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: twitch.loginState === Twitch.LoginState.LoggedIn && twitch.liveStreams.length > 0
            clip: true
            spacing: Math.round(10 * root.scaleFactor)
            model: twitch.liveStreams
            delegate: MouseArea {
                id: delegate
                required property var modelData
                width: ListView.view.width
                height: Math.round(64 * root.scaleFactor)
                cursorShape: Qt.PointingHandCursor
                onClicked: Qt.openUrlExternally("https://www.twitch.tv/" + delegate.modelData.user_login)

                RowLayout {
                    anchors.fill: parent
                    spacing: Math.round(10 * root.scaleFactor)

                    Rectangle {
                        Layout.preferredHeight: delegate.height
                        Layout.preferredWidth: Math.round(delegate.height * 16 / 9)
                        radius: Math.round(6 * root.scaleFactor)
                        color: Material.dividerColor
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
                        spacing: Math.round(1 * root.scaleFactor)

                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                Layout.fillWidth: true
                                text: delegate.modelData.user_name
                                elide: Text.ElideRight
                                color: Material.foreground
                                font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
                                font.weight: Font.DemiBold
                            }
                            Text {
                                text: "● " + root.viewerText(delegate.modelData.viewer_count)
                                color: "#eb0400"
                                font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: delegate.modelData.game_name
                            elide: Text.ElideRight
                            color: "#a970ff"
                            font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                        }
                        Text {
                            Layout.fillWidth: true
                            text: delegate.modelData.title
                            elide: Text.ElideRight
                            color: Material.secondaryTextColor
                            font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                        }
                    }
                }
            }
        }
    }
}
