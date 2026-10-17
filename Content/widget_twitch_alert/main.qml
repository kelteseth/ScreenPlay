// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// Alerts when a channel on your own list goes live, optionally for every
// channel you follow too. Twitch does not expose the notification bell
// settings, so the list lives here.
Item {
    id: root
    objectName: "twitchAlert"

    readonly property bool loggedIn: twitch.loginState === Twitch.LoginState.LoggedIn
    readonly property list<string> channels: settings.channels.split(",").filter(login => login !== "")
    // Newest first: { login, name, title }.
    property var alerts: []
    readonly property var alert: alerts.length > 0 ? alerts[0] : null
    readonly property var alertStream: alert ? streamOf(alert.login) : null
    readonly property var rows: channels.map(login => ({
                login: login,
                stream: streamOf(login)
            })).sort((a, b) => (b.stream !== null) - (a.stream !== null))

    readonly property real pad: 16
    readonly property real headerHeight: 20
    readonly property real alertHeight: 104
    readonly property real rowHeight: 36
    readonly property int maxRows: 6
    readonly property real footerHeight: 108

    // Design size this widget was laid out for. Every hard-coded dimension is
    // multiplied by scaleFactor so the widget stays proportional when the user
    // resizes it. The height follows the content: the alert card only takes
    // room while there is an alert, and the channel list scrolls after
    // maxRows.
    readonly property real designWidth: 360
    readonly property real designHeight: {
        if (!loggedIn)
            return 220
        return 2 * pad + headerHeight + 8 + (alert ? alertHeight + 8 : 0) + Math.max(1, Math.min(rows.length, maxRows)) * rowHeight + 8 + footerHeight
    }
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    function streamOf(login) {
        return twitch.liveStreams.find(stream => stream.user_login === login) ?? null
    }

    function viewerText(count) {
        if (count >= 1000)
            return (count / 1000).toFixed(count >= 10000 ? 0 : 1) + "K"
        return count.toString()
    }

    // Takes a login or a pasted channel URL. Returns "" if it is neither.
    function loginFrom(text) {
        const login = text.trim().toLowerCase().replace(/^.*twitch\.tv\//, "").replace(/[/?#].*$/, "")
        return /^[a-z0-9_]{1,25}$/.test(login) ? login : ""
    }

    function addChannel(text) {
        const login = loginFrom(text)
        if (login === "" || channels.includes(login))
            return login !== ""
        settings.channels = channels.concat(login).join(",")
        return true
    }

    function removeChannel(login) {
        settings.channels = channels.filter(other => other !== login).join(",")
        dismiss(login)
    }

    function dismiss(login) {
        alerts = alerts.filter(other => other.login !== login)
    }

    function openStream(login) {
        Qt.openUrlExternally("https://www.twitch.tv/" + login)
        dismiss(login)
    }

    function celebrate() {
        pulse.restart()
        ring0.start()
        ring1.start()
        ring2.start()
        if (!settings.sound)
            return
        if (chime.item)
            (chime.item as Chime).play()
        else
            chime.active = true
    }

    // A ring that spreads out from the thumbnail and fades.
    component Ring: Rectangle {
        id: ring
        property int delay: 0
        property real progress: 0

        function start() {
            spread.restart()
        }

        x: thumbnail.x + alertContent.x + thumbnail.width / 2 - width / 2
        y: thumbnail.y + alertContent.y + thumbnail.height / 2 - height / 2
        width: progress * alertCard.width * 1.6
        height: width
        radius: width / 2
        visible: spread.running
        color: Qt.alpha("#9146ff", 0.12)
        border.width: Math.max(1, root.px(2))
        border.color: "#a970ff"
        opacity: 0.9 * (1 - progress)

        SequentialAnimation {
            id: spread
            loops: 2
            PropertyAction {
                target: ring
                property: "progress"
                value: 0
            }
            PauseAnimation {
                duration: ring.delay
            }
            NumberAnimation {
                target: ring
                property: "progress"
                to: 1
                duration: 1600
                easing.type: Easing.OutCubic
            }
        }
    }

    Loader {
        id: chime
        objectName: "twitchAlertChime"
        active: false
        source: "Chime.qml"
    }

    Settings {
        id: settings
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/widget_twitch_alert.ini"
        // Comma separated: QSettings reads a one-entry list back as a plain
        // string.
        property string channels: ""
        property bool includeFollowed: false
        property bool sound: true
    }

    Twitch {
        id: twitch
        objectName: "twitchAlertSource"
        channels: root.channels
        includeFollowed: settings.includeFollowed
        onWentLive: (login, displayName, title) => {
            root.alerts = [
                {
                    login: login,
                    name: displayName,
                    title: title
                }
            ].concat(root.alerts.filter(other => other.login !== login)).slice(0, 20)
            root.celebrate()
        }
        onWentOffline: login => root.dismiss(login)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(8)
        anchors.topMargin: root.px(root.pad)
        anchors.bottomMargin: root.px(root.pad)
        spacing: root.px(8)

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(root.headerHeight)
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            spacing: root.px(8)

            Rectangle {
                Layout.preferredWidth: root.px(8)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.alert ? "#eb0400" : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "twitchAlertHeader"
                Layout.fillWidth: true
                text: root.alerts.length > 1 ? qsTr("Twitch alerts · %1 new").arg(root.alerts.length) : qsTr("Twitch alerts")
                elide: Text.ElideRight
                color: Material.foreground
                opacity: 0.6
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
            Text {
                visible: twitch.userLogin !== ""
                text: twitch.userLogin
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            visible: !root.loggedIn
            spacing: root.px(8)

            Item {
                Layout.fillHeight: true
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: twitch.loginState === Twitch.LoginState.WaitingForUser ? qsTr("Confirm this code on Twitch") : qsTr("Log in to get live alerts")
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(13)
            }
            Text {
                objectName: "twitchAlertUserCode"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: twitch.userCode !== ""
                text: twitch.userCode
                color: Material.foreground
                font.pixelSize: root.fontPx(26)
                font.weight: Font.Bold
                font.letterSpacing: root.px(3)
            }
            Button {
                objectName: "twitchAlertLoginButton"
                Layout.alignment: Qt.AlignHCenter
                highlighted: true
                Material.accent: "#9146ff"
                font.pixelSize: root.fontPx(13)
                text: twitch.loginState === Twitch.LoginState.WaitingForUser ? qsTr("Open twitch.tv/activate") : qsTr("Log in with Twitch")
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
                font.pixelSize: root.fontPx(11)
            }
            Item {
                Layout.fillHeight: true
            }
        }

        MouseArea {
            id: alertCard
            objectName: "twitchAlertCard"
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(root.alertHeight)
            visible: root.loggedIn && root.alert !== null
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.openStream(root.alert.login)

            Rectangle {
                id: glow
                anchors.fill: parent
                radius: root.px(8)
                color: Qt.alpha("#9146ff", alertCard.containsMouse ? 0.22 : 0.14)
                border.width: Math.max(1, root.px(2))
                border.color: "#9146ff"

                SequentialAnimation on border.color {
                    id: pulse
                    running: false
                    loops: 4
                    ColorAnimation {
                        to: "#eb0400"
                        duration: 450
                    }
                    ColorAnimation {
                        to: "#9146ff"
                        duration: 450
                    }
                }
            }

            Item {
                anchors.fill: parent
                clip: true

                Ring {
                    id: ring0
                }
                Ring {
                    id: ring1
                    delay: 350
                }
                Ring {
                    id: ring2
                    delay: 700
                }
            }

            RowLayout {
                id: alertContent
                anchors.fill: parent
                anchors.margins: root.px(10)
                spacing: root.px(12)

                Rectangle {
                    id: thumbnail
                    Layout.fillHeight: true
                    Layout.preferredWidth: Math.round(height * 16 / 9)
                    radius: root.px(4)
                    color: Qt.alpha(root.Material.foreground, 0.08)
                    clip: true

                    Image {
                        anchors.fill: parent
                        source: root.alertStream?.thumbnail_url ?? ""
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        // Twitch serves a fresh frame under the same URL.
                        cache: false
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignVCenter
                    spacing: root.px(2)

                    Text {
                        text: qsTr("● LIVE NOW")
                        color: "#eb0400"
                        font.pixelSize: root.fontPx(10)
                        font.weight: Font.Bold
                        font.letterSpacing: root.px(1)
                    }
                    Text {
                        objectName: "twitchAlertName"
                        Layout.fillWidth: true
                        text: root.alert?.name ?? ""
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        font.pixelSize: root.fontPx(16)
                        font.weight: Font.DemiBold
                    }
                    Text {
                        Layout.fillWidth: true
                        visible: text !== ""
                        text: root.alertStream?.game_name ?? ""
                        elide: Text.ElideRight
                        color: root.Material.theme === Material.Dark ? "#a970ff" : "#772ce8"
                        font.pixelSize: root.fontPx(11)
                        font.weight: Font.Medium
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.alert?.title ?? ""
                        textFormat: Text.PlainText
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: 0.6
                        font.pixelSize: root.fontPx(11)
                    }
                }
            }

            ToolButton {
                objectName: "twitchAlertDismiss"
                anchors.top: parent.top
                anchors.right: parent.right
                width: root.px(28)
                height: width
                padding: 0
                text: "×"
                font.pixelSize: root.fontPx(18)
                onClicked: root.dismiss(root.alert.login)
            }
        }

        ListView {
            objectName: "twitchAlertChannels"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.loggedIn
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.rows

            Text {
                anchors.fill: parent
                anchors.leftMargin: root.px(8)
                visible: root.rows.length === 0
                verticalAlignment: Text.AlignVCenter
                text: qsTr("Add the channels you want an alert for")
                elide: Text.ElideRight
                color: root.Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
            }

            delegate: MouseArea {
                id: row
                required property var modelData
                required property int index

                readonly property bool live: modelData.stream !== null

                objectName: "twitchAlertChannel" + index
                width: ListView.view.width
                height: root.px(root.rowHeight)
                hoverEnabled: true
                cursorShape: live ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (live)
                        root.openStream(modelData.login)
                }

                Rectangle {
                    anchors.fill: parent
                    radius: root.px(6)
                    color: Qt.alpha(root.Material.foreground, row.pressed && row.live ? 0.1 : 0.06)
                    visible: row.containsMouse
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.px(8)
                    anchors.rightMargin: root.px(4)
                    spacing: root.px(8)

                    Rectangle {
                        Layout.preferredWidth: root.px(7)
                        Layout.preferredHeight: Layout.preferredWidth
                        radius: width / 2
                        color: row.live ? "#eb0400" : Qt.alpha(root.Material.foreground, 0.25)
                    }
                    Text {
                        Layout.fillWidth: true
                        text: row.live ? row.modelData.stream.user_name : row.modelData.login
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: row.live ? 1 : 0.6
                        font.pixelSize: root.fontPx(13)
                        font.weight: row.live ? Font.Medium : Font.Normal
                    }
                    Text {
                        Layout.maximumWidth: root.px(150)
                        visible: !row.containsMouse
                        text: row.live ? row.modelData.stream.game_name + " · " + root.viewerText(row.modelData.stream.viewer_count) : qsTr("offline")
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: 0.55
                        font.pixelSize: root.fontPx(11)
                    }
                    ToolButton {
                        objectName: "twitchAlertRemove" + row.index
                        Layout.preferredWidth: root.px(28)
                        Layout.preferredHeight: root.px(28)
                        visible: row.containsMouse
                        padding: 0
                        text: "×"
                        font.pixelSize: root.fontPx(16)
                        onClicked: root.removeChannel(row.modelData.login)
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(root.footerHeight)
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            visible: root.loggedIn
            spacing: 0

            Item {
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(36)

                TextInput {
                    id: input
                    objectName: "twitchAlertAdd"
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    color: Material.foreground
                    selectionColor: Qt.alpha("#9146ff", 0.4)
                    selectedTextColor: Material.foreground
                    font.pixelSize: root.fontPx(13)
                    clip: true
                    onAccepted: {
                        if (root.addChannel(text))
                            clear()
                    }

                    Text {
                        anchors.fill: parent
                        visible: input.text === "" && !input.activeFocus
                        text: qsTr("+ Add channel")
                        color: Material.foreground
                        opacity: 0.45
                        font: input.font
                    }
                }
                Rectangle {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.bottom: parent.bottom
                    anchors.bottomMargin: root.px(4)
                    height: Math.max(1, root.px(1))
                    color: input.activeFocus ? "#9146ff" : Qt.alpha(Material.foreground, 0.15)
                }
            }
            Switch {
                objectName: "twitchAlertFollowed"
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(36)
                leftPadding: 0
                text: qsTr("Also alert for everyone I follow")
                font.pixelSize: root.fontPx(12)
                Material.accent: "#9146ff"
                checked: settings.includeFollowed
                onToggled: settings.includeFollowed = checked
            }
            Switch {
                objectName: "twitchAlertSound"
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(36)
                leftPadding: 0
                text: qsTr("Play a sound")
                font.pixelSize: root.fontPx(12)
                Material.accent: "#9146ff"
                checked: settings.sound
                onToggled: settings.sound = checked
            }
        }
    }
}
