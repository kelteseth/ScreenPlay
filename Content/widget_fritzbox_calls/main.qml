// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// The calls of a FRITZ!Box: who is calling right now, from its call monitor,
// and the latest calls from its call list.
Item {
    id: root
    objectName: "fritzBoxCalls"

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color okColor: Material.color(Material.Green, dark ? Material.Shade300 : Material.Shade600)
    readonly property color errorColor: Material.color(Material.Red, dark ? Material.Shade300 : Material.Shade600)

    readonly property bool connected: box.connectionState === FritzBox.ConnectionState.Connected
    // Set from the widget's settings in ScreenPlay; empty uses the only box.
    property string account: ""
    readonly property int boxAccounts: AccountStore.accounts.filter(account => account.service === "fritzbox").length
    readonly property var activeCall: box.activeCalls.length > 0 ? box.activeCalls[box.activeCalls.length - 1] : null
    readonly property int missedToday: box.calls.filter(call => call.direction === "missed" && now - call.date < 86400000).length
    property date now: new Date()

    readonly property real designWidth: 360
    readonly property real designHeight: 260
    // Below this the header plus one call (or the live call card) no longer
    // fits. Above it a taller widget shows more calls instead of growing.
    readonly property real minimumDesignHeight: 130
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / minimumDesignHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    function caller(call) {
        if (call.name)
            return call.name
        return call.number || qsTr("Unknown number")
    }

    function dateText(date) {
        if (!date || isNaN(date))
            return ""
        const today = new Date(root.now.getFullYear(), root.now.getMonth(), root.now.getDate())
        const day = new Date(date.getFullYear(), date.getMonth(), date.getDate())
        const days = Math.round((today - day) / 86400000)
        if (days === 0)
            return date.toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
        if (days === 1)
            return qsTr("Yesterday")
        return date.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
    }

    function durationText(seconds) {
        const s = Math.max(0, Math.floor(seconds))
        const minutes = Math.floor(s / 60)
        return minutes + ":" + String(s % 60).padStart(2, "0")
    }

    function stateText(call) {
        if (call.state === "connected")
            return qsTr("On the phone · %1").arg(root.durationText((root.now - call.since) / 1000))
        return call.direction === "incoming" ? qsTr("Incoming call") : qsTr("Calling…")
    }

    function directionGlyph(direction) {
        switch (direction) {
        case "incoming":
            return "↙"
        case "missed":
            return "↙"
        case "outgoing":
            return "↗"
        }
        return "⊘"
    }

    function directionColor(direction) {
        switch (direction) {
        case "incoming":
            return root.okColor
        case "missed":
        case "rejected":
            return root.errorColor
        }
        return Material.accent
    }

    FritzBox {
        id: box
        accountId: root.account
        watchNetwork: false
    }

    // Keeps the call timer and "Yesterday" current.
    Timer {
        interval: root.activeCall ? 1000 : 60000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: root.now = new Date()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(8)

            Rectangle {
                Layout.preferredWidth: root.px(8)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.connected ? root.okColor : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "fritzBoxHeader"
                Layout.fillWidth: true
                text: {
                    const name = box.boxName !== "" ? box.boxName : qsTr("FRITZ!Box")
                    return root.connected || box.connectionState !== FritzBox.ConnectionState.Connecting ? qsTr("%1 · Calls").arg(name) : qsTr("%1 · connecting…").arg(name)
                }
                elide: Text.ElideRight
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
            Rectangle {
                objectName: "fritzBoxMissed"
                readonly property alias text: missedText.text
                visible: root.missedToday > 0
                implicitWidth: missedText.implicitWidth + root.px(14)
                implicitHeight: missedText.implicitHeight + root.px(4)
                radius: height / 2
                color: Qt.alpha(root.errorColor, 0.18)

                Text {
                    id: missedText
                    anchors.centerIn: parent
                    text: qsTr("%n missed", "", root.missedToday)
                    color: root.errorColor
                    font.pixelSize: root.fontPx(11)
                    font.weight: Font.DemiBold
                }
            }
        }

        Text {
            objectName: "fritzBoxNote"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.connected || (box.calls.length === 0 && !root.activeCall)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            text: {
                if (box.connectionState === FritzBox.ConnectionState.Disconnected && box.errorString !== "")
                    return box.errorString
                if (box.connectionState === FritzBox.ConnectionState.NoAccount)
                    return root.boxAccounts > 1 ? qsTr("Pick a FRITZ!Box in this widget's settings in ScreenPlay ▸ Configure.") : qsTr("Add your FRITZ!Box in ScreenPlay ▸ Settings ▸ Accounts.")
                if (!root.connected)
                    return box.errorString !== "" ? qsTr("%1. Retrying…").arg(box.errorString) : qsTr("Connecting…")
                if (box.callsErrorString !== "")
                    return box.callsErrorString
                return qsTr("No calls yet.")
            }
            color: Qt.alpha(Material.foreground, 0.55)
            font.pixelSize: root.fontPx(12)
        }

        Rectangle {
            id: activeCard
            objectName: "fritzBoxActiveCall"
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(64)
            visible: root.connected && root.activeCall !== null
            radius: root.px(10)
            color: Qt.alpha(root.okColor, 0.14)
            border.width: 1
            border.color: Qt.alpha(root.okColor, 0.4)

            readonly property bool ringing: root.activeCall !== null && root.activeCall.state !== "connected"

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: root.px(12)
                anchors.rightMargin: root.px(12)
                spacing: root.px(12)

                // Rings that spread out while the phone rings.
                Item {
                    Layout.preferredWidth: root.px(36)
                    Layout.preferredHeight: root.px(36)

                    Repeater {
                        model: 2

                        Rectangle {
                            id: pulse
                            required property int index
                            anchors.centerIn: parent
                            width: parent.width
                            height: width
                            radius: width / 2
                            color: "transparent"
                            border.width: Math.max(1, root.px(2))
                            border.color: root.okColor
                            opacity: 0
                            visible: activeCard.ringing

                            SequentialAnimation {
                                running: activeCard.ringing && activeCard.visible
                                loops: Animation.Infinite
                                PauseAnimation {
                                    duration: pulse.index * 600
                                }
                                ParallelAnimation {
                                    NumberAnimation {
                                        target: pulse
                                        property: "scale"
                                        from: 0.6
                                        to: 1.3
                                        duration: 1200
                                        easing.type: Easing.OutCubic
                                    }
                                    NumberAnimation {
                                        target: pulse
                                        property: "opacity"
                                        from: 0.8
                                        to: 0
                                        duration: 1200
                                    }
                                }
                                PauseAnimation {
                                    duration: (1 - pulse.index) * 600
                                }
                            }
                        }
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: root.px(26)
                        height: width
                        radius: width / 2
                        color: root.okColor

                        Text {
                            anchors.centerIn: parent
                            text: root.activeCall && root.activeCall.direction === "outgoing" ? "↗" : "↙"
                            color: root.dark ? "#1b1b1b" : "white"
                            font.pixelSize: root.fontPx(15)
                            font.weight: Font.Bold
                        }
                    }
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 0

                    Text {
                        objectName: "fritzBoxActiveName"
                        Layout.fillWidth: true
                        text: root.activeCall ? root.caller(root.activeCall) : ""
                        elide: Text.ElideRight
                        color: Material.foreground
                        font.pixelSize: root.fontPx(16)
                        font.weight: Font.DemiBold
                    }
                    Text {
                        objectName: "fritzBoxActiveState"
                        Layout.fillWidth: true
                        text: {
                            if (!root.activeCall)
                                return ""
                            const state = root.stateText(root.activeCall)
                            return root.activeCall.name && root.activeCall.number ? state + " · " + root.activeCall.number : state
                        }
                        elide: Text.ElideRight
                        color: Qt.alpha(Material.foreground, 0.65)
                        font.pixelSize: root.fontPx(11)
                    }
                }
            }
        }

        ColumnLayout {
            id: callList

            readonly property real rowHeight: root.px(28)
            readonly property int rowCapacity: Math.max(0, Math.floor(height / (rowHeight + spacing)))

            Layout.fillWidth: true
            Layout.fillHeight: true
            // The row count follows the height, so the rows must not feed back
            // into the height the layout hands out.
            Layout.preferredHeight: 0
            Layout.minimumHeight: 0
            visible: root.connected && box.calls.length > 0
            spacing: root.px(2)
            clip: true

            Repeater {
                model: box.calls.slice(0, callList.rowCapacity)

                RowLayout {
                    id: row
                    required property var modelData
                    required property int index
                    objectName: "fritzBoxCall" + index
                    readonly property string callerText: root.caller(modelData)
                    Layout.fillWidth: true
                    Layout.preferredHeight: callList.rowHeight
                    spacing: root.px(10)

                    Text {
                        Layout.preferredWidth: root.px(16)
                        horizontalAlignment: Text.AlignHCenter
                        text: root.directionGlyph(row.modelData.direction)
                        color: root.directionColor(row.modelData.direction)
                        font.pixelSize: root.fontPx(14)
                        font.weight: Font.Bold
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        Text {
                            objectName: "fritzBoxCallName" + row.index
                            Layout.fillWidth: true
                            text: row.callerText
                            elide: Text.ElideRight
                            color: row.modelData.direction === "missed" ? root.errorColor : Material.foreground
                            font.pixelSize: root.fontPx(13)
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: row.modelData.name !== "" && row.modelData.number !== ""
                            text: row.modelData.number
                            elide: Text.ElideRight
                            color: Qt.alpha(Material.foreground, 0.5)
                            font.pixelSize: root.fontPx(10)
                        }
                    }
                    Text {
                        text: {
                            const date = root.dateText(row.modelData.date)
                            if (row.modelData.durationMinutes > 0)
                                return qsTr("%1 · %2 min").arg(date).arg(row.modelData.durationMinutes)
                            return date
                        }
                        color: Qt.alpha(Material.foreground, 0.55)
                        font.pixelSize: root.fontPx(11)
                    }
                }
            }
            Item {
                Layout.fillHeight: true
            }
        }

        Text {
            objectName: "fritzBoxMonitorHint"
            Layout.fillWidth: true
            visible: root.connected && !box.callMonitorConnected && root.height >= root.px(200)
            wrapMode: Text.WordWrap
            text: qsTr("Dial #96*5* on a phone at the FRITZ!Box to see calls as they ring.")
            color: Qt.alpha(Material.foreground, 0.45)
            font.pixelSize: root.fontPx(10)
        }
    }
}
