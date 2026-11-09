// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import ScreenPlayIntegrations

// A phone on the desktop: this computer as an IP phone of a FRITZ!Box. It
// rings for incoming calls, calls out from a keypad, and calls back from the
// box's call list, using the microphone and speaker picked in ScreenPlay ▸
// Settings ▸ Phone.
Item {
    id: root
    objectName: "fritzBoxPhone"

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color okColor: Material.color(Material.Green, dark ? Material.Shade400 : Material.Shade600)
    readonly property color hangupColor: Material.color(Material.Red, dark ? Material.Shade400 : Material.Shade600)
    readonly property color warnColor: Material.color(Material.Amber, dark ? Material.Shade300 : Material.Shade700)
    readonly property color subtle: Qt.alpha(Material.foreground, 0.08)

    // Set from the widget's settings in ScreenPlay; empty uses the only box.
    property string account: ""
    readonly property int boxAccounts: AccountStore.accounts.filter(account => account.service === "fritzbox").length
    readonly property bool registered: phone.lineState === SipPhone.LineState.Registered
    readonly property bool inCall: phone.callState !== SipPhone.CallState.Idle
    readonly property string remoteTitle: {
        const name = phone.remoteName !== "" ? phone.remoteName : box.contactName(phone.remoteNumber)
        if (name !== "")
            return name
        return phone.remoteNumber !== "" ? phone.remoteNumber : qsTr("Unknown number")
    }
    readonly property bool remoteHasName: root.remoteTitle !== phone.remoteNumber && phone.remoteNumber !== ""
    // "recent" or "keypad".
    property string page: box.calls.length > 0 ? "recent" : "keypad"
    property string typed: ""
    property bool callKeypad: false
    // Shown for a moment once a call ends.
    property string endedTitle: ""
    property string endedText: ""
    property date now: new Date()

    readonly property real designWidth: 340
    readonly property real designHeight: 500
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    function durationText(seconds) {
        const s = Math.max(0, Math.floor(seconds))
        const minutes = Math.floor(s / 60)
        return minutes + ":" + String(s % 60).padStart(2, "0")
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

    function initials(name) {
        // Only words that start with a letter; a number has no initials.
        const words = name.split(/\s+/).filter(word => word !== "" && word.charAt(0).toUpperCase() !== word.charAt(0).toLowerCase())
        if (words.length === 0)
            return ""
        if (words.length === 1)
            return words[0].charAt(0).toUpperCase()
        return (words[0].charAt(0) + words[words.length - 1].charAt(0)).toUpperCase()
    }

    // The same name always gets the same color.
    function avatarColor(name) {
        let hash = 0
        for (let i = 0; i < name.length; ++i)
            hash = (hash * 31 + name.charCodeAt(i)) % 360
        return Qt.hsla(hash / 360, 0.55, root.dark ? 0.45 : 0.55, 1)
    }

    function directionColor(direction) {
        switch (direction) {
        case "incoming":
            return root.okColor
        case "missed":
        case "rejected":
            return root.hangupColor
        }
        return Material.accent
    }

    function directionText(direction) {
        switch (direction) {
        case "incoming":
            return qsTr("Incoming")
        case "missed":
            return qsTr("Missed")
        case "rejected":
            return qsTr("Declined")
        }
        return qsTr("Outgoing")
    }

    function callName(call) {
        return call.name !== "" ? call.name : (call.number !== "" ? call.number : qsTr("Unknown number"))
    }

    function press(key) {
        if (root.inCall) {
            phone.sendDigit(key)
            return
        }
        if (root.typed.length < 32)
            root.typed += key
    }

    function dialTyped() {
        if (root.typed === "")
            return
        phone.dial(root.typed)
    }

    // Contacts whose number holds what was typed so far.
    readonly property var suggestions: {
        if (root.typed.length < 2)
            return []
        const digits = root.typed.replace(/[^0-9]/g, "")
        if (digits === "")
            return []
        return box.contacts.filter(contact => contact.number.replace(/[^0-9]/g, "").includes(digits)).slice(0, 2)
    }

    FritzBox {
        id: box
        accountId: root.account
        watchNetwork: false
    }

    SipPhone {
        id: phone
        objectName: "fritzBoxPhoneLine"
        accountId: root.account

        onCallChanged: {
            if (phone.callState !== SipPhone.CallState.Idle) {
                root.endedText = ""
                endedTimer.stop()
            }
            if (phone.callState === SipPhone.CallState.Idle)
                root.callKeypad = false
        }
        onCallEnded: reason => {
            root.endedTitle = root.remoteTitle
            const since = phone.connectedSince
            if (reason !== "")
                root.endedText = reason
            else if (since && !isNaN(since))
                root.endedText = qsTr("Call ended · %1").arg(root.durationText((new Date() - since) / 1000))
            else
                root.endedText = qsTr("Call ended")
            root.typed = ""
            endedTimer.restart()
        }
    }

    Timer {
        id: endedTimer
        interval: 2600
        onTriggered: root.endedText = ""
    }

    // Keeps the call timer and the times in the call list current.
    Timer {
        interval: phone.callState === SipPhone.CallState.Connected ? 500 : 30000
        running: root.visible
        repeat: true
        triggeredOnStart: true
        onTriggered: root.now = new Date()
    }

    focus: true
    Keys.onPressed: event => {
        if (/^[0-9*#]$/.test(event.text)) {
            root.press(event.text)
            event.accepted = true
        } else if (event.key === Qt.Key_Backspace && !root.inCall) {
            root.typed = root.typed.slice(0, -1)
            event.accepted = true
        } else if ((event.key === Qt.Key_Return || event.key === Qt.Key_Enter) && !root.inCall) {
            root.dialTyped()
            event.accepted = true
        } else if (event.key === Qt.Key_Escape && root.inCall) {
            phone.hangup()
            event.accepted = true
        }
    }

    // A round button with an icon, the building block of every call
    // control.
    component RoundButton: Rectangle {
        id: button
        property url icon
        property color tint: root.subtle
        property color iconColor: Material.foreground
        property real size: root.px(56)
        property string label: ""
        property bool checked: false
        signal clicked

        implicitWidth: size
        implicitHeight: size
        radius: width / 2
        color: area.pressed ? Qt.darker(tint, 1.25) : (area.containsMouse ? Qt.lighter(tint, 1.12) : tint)
        scale: area.pressed ? 0.92 : 1

        Behavior on scale {
            NumberAnimation {
                duration: 120
                easing.type: Easing.OutQuad
            }
        }
        Behavior on color {
            ColorAnimation {
                duration: 120
            }
        }

        IconImage {
            anchors.centerIn: parent
            width: Math.round(button.size * 0.44)
            height: width
            sourceSize: Qt.size(width, height)
            source: button.icon
            color: button.iconColor
        }
        MouseArea {
            id: area
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: button.clicked()
        }
    }

    component Avatar: Rectangle {
        id: avatar
        property string name: ""
        readonly property string letters: root.initials(name)
        radius: width / 2
        color: letters !== "" ? root.avatarColor(name) : root.subtle

        Text {
            anchors.centerIn: parent
            visible: avatar.letters !== ""
            text: avatar.letters
            color: "white"
            font.pixelSize: Math.round(avatar.width * 0.38)
            font.weight: Font.DemiBold
        }
        IconImage {
            anchors.centerIn: parent
            visible: avatar.letters === ""
            width: Math.round(avatar.width * 0.45)
            height: width
            sourceSize: Qt.size(width, height)
            source: "icons/call.svg"
            color: Qt.alpha(Material.foreground, 0.6)
        }
    }

    component Tab: Rectangle {
        id: tab
        property string page
        property url icon
        property string text
        readonly property bool selected: root.page === page
        Layout.preferredHeight: root.px(30)
        implicitWidth: tabRow.implicitWidth + root.px(20)
        radius: height / 2
        color: selected ? Qt.alpha(Material.accent, 0.18) : (tabArea.containsMouse ? root.subtle : "transparent")

        Behavior on color {
            ColorAnimation {
                duration: 150
            }
        }

        RowLayout {
            id: tabRow
            anchors.centerIn: parent
            spacing: root.px(6)
            IconImage {
                Layout.preferredWidth: root.px(15)
                Layout.preferredHeight: root.px(15)
                sourceSize: Qt.size(width, height)
                source: tab.icon
                color: tab.selected ? Material.accent : Qt.alpha(Material.foreground, 0.6)
            }
            Text {
                text: tab.text
                color: tab.selected ? Material.accent : Qt.alpha(Material.foreground, 0.7)
                font.pixelSize: root.fontPx(12)
                font.weight: Font.DemiBold
            }
        }
        MouseArea {
            id: tabArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.page = tab.page
        }
    }

    // The keys of the keypad, for dialing and for tones during a call.
    component Keypad: GridLayout {
        id: keypad
        property real keySize: root.px(58)
        property string keyName: "fritzBoxPhoneKey"
        columns: 3
        columnSpacing: root.px(16)
        rowSpacing: root.px(10)

        Repeater {
            model: [["1", ""], ["2", "ABC"], ["3", "DEF"], ["4", "GHI"], ["5", "JKL"], ["6", "MNO"], ["7", "PQRS"], ["8", "TUV"], ["9", "WXYZ"], ["*", ""], ["0", "+"], ["#", ""]]

            Rectangle {
                id: key
                required property var modelData
                readonly property string digit: modelData[0]
                objectName: keypad.keyName + (digit === "*" ? "Star" : digit === "#" ? "Hash" : digit)
                Layout.preferredWidth: keypad.keySize
                Layout.preferredHeight: keypad.keySize
                Layout.alignment: Qt.AlignHCenter
                radius: width / 2
                color: keyArea.pressed ? Qt.alpha(Material.accent, 0.3) : (keyArea.containsMouse ? Qt.alpha(Material.foreground, 0.12) : root.subtle)
                scale: keyArea.pressed ? 0.93 : 1

                Behavior on color {
                    ColorAnimation {
                        duration: 140
                    }
                }
                Behavior on scale {
                    NumberAnimation {
                        duration: 100
                    }
                }

                Column {
                    anchors.centerIn: parent
                    spacing: -root.px(2)
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: key.digit
                        color: Material.foreground
                        font.pixelSize: root.fontPx(key.digit === "*" ? 26 : 22)
                        font.weight: Font.Light
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: key.modelData[1]
                        visible: text !== ""
                        color: Qt.alpha(Material.foreground, 0.45)
                        font.pixelSize: root.fontPx(8)
                        font.letterSpacing: root.px(1)
                        font.weight: Font.DemiBold
                    }
                }
                MouseArea {
                    id: keyArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.press(key.digit)
                    // A long press on 0 types +, as on a mobile phone.
                    onPressAndHold: {
                        if (key.digit === "0" && !root.inCall)
                            root.typed += "+"
                    }
                }
            }
        }
    }

    ColumnLayout {
        id: idleView
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)
        opacity: root.inCall || root.endedText !== "" ? 0 : 1
        visible: opacity > 0
        scale: root.inCall || root.endedText !== "" ? 0.96 : 1

        Behavior on opacity {
            NumberAnimation {
                duration: 220
            }
        }
        Behavior on scale {
            NumberAnimation {
                duration: 220
                easing.type: Easing.OutCubic
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(8)

            Rectangle {
                id: statusDot
                objectName: "fritzBoxPhoneStatus"
                Layout.preferredWidth: root.px(8)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: {
                    switch (phone.lineState) {
                    case SipPhone.LineState.Registered:
                        return root.okColor
                    case SipPhone.LineState.Registering:
                        return root.warnColor
                    case SipPhone.LineState.Failed:
                        return root.hangupColor
                    }
                    return Qt.alpha(Material.foreground, 0.3)
                }

                SequentialAnimation on opacity {
                    running: phone.lineState === SipPhone.LineState.Registering
                    loops: Animation.Infinite
                    onRunningChanged: if (!running)
                        statusDot.opacity = 1
                    NumberAnimation {
                        to: 0.3
                        duration: 600
                    }
                    NumberAnimation {
                        to: 1
                        duration: 600
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    objectName: "fritzBoxPhoneHeader"
                    Layout.fillWidth: true
                    text: phone.phoneName !== "" ? phone.phoneName : qsTr("Phone")
                    elide: Text.ElideRight
                    color: Material.foreground
                    font.pixelSize: root.fontPx(14)
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    visible: text !== ""
                    text: {
                        if (phone.lineState === SipPhone.LineState.Registering)
                            return qsTr("Connecting…")
                        if (!root.registered)
                            return ""
                        return phone.phoneNumber !== "" ? qsTr("Ready · %1").arg(phone.phoneNumber) : qsTr("Ready")
                    }
                    elide: Text.ElideRight
                    color: Qt.alpha(Material.foreground, 0.55)
                    font.pixelSize: root.fontPx(11)
                }
            }
            Tab {
                objectName: "fritzBoxPhoneTabRecent"
                visible: root.registered
                page: "recent"
                icon: "icons/history.svg"
                text: qsTr("Recent")
            }
            Tab {
                objectName: "fritzBoxPhoneTabKeypad"
                visible: root.registered
                page: "keypad"
                icon: "icons/dialpad.svg"
                text: qsTr("Keypad")
            }
        }

        Text {
            objectName: "fritzBoxPhoneNote"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.registered
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            lineHeight: 1.15
            text: {
                switch (phone.lineState) {
                case SipPhone.LineState.NoAccount:
                    return root.boxAccounts > 1 ? qsTr("Pick a FRITZ!Box in this widget's settings in ScreenPlay ▸ Configure.") : qsTr("Add your FRITZ!Box in ScreenPlay ▸ Settings ▸ Accounts.")
                case SipPhone.LineState.NoPhone:
                    return qsTr("Make this computer one of your FRITZ!Box's IP phones: ScreenPlay ▸ Settings ▸ Accounts ▸ Phone.")
                case SipPhone.LineState.Failed:
                    return phone.errorString
                }
                return qsTr("Connecting to the FRITZ!Box…")
            }
            color: phone.lineState === SipPhone.LineState.Failed ? root.hangupColor : Qt.alpha(Material.foreground, 0.6)
            font.pixelSize: root.fontPx(13)
        }

        // The latest calls; a click calls back.
        ListView {
            id: recentList
            objectName: "fritzBoxPhoneRecent"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.registered && root.page === "recent"
            clip: true
            spacing: root.px(2)
            model: box.calls
            boundsBehavior: Flickable.StopAtBounds

            Text {
                anchors.centerIn: parent
                width: parent.width
                visible: recentList.count === 0
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: box.callsErrorString !== "" ? box.callsErrorString : (box.connectionState === FritzBox.ConnectionState.Connected ? qsTr("No calls yet.") : qsTr("Loading calls…"))
                color: Qt.alpha(Material.foreground, 0.5)
                font.pixelSize: root.fontPx(12)
            }

            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property string title: root.callName(modelData)
                objectName: "fritzBoxPhoneCall" + index
                width: ListView.view.width
                height: root.px(52)
                radius: root.px(10)
                color: rowArea.containsMouse ? root.subtle : "transparent"

                Behavior on color {
                    ColorAnimation {
                        duration: 120
                    }
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.px(6)
                    anchors.rightMargin: root.px(6)
                    spacing: root.px(10)

                    Avatar {
                        Layout.preferredWidth: root.px(38)
                        Layout.preferredHeight: root.px(38)
                        name: row.modelData.name
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: root.px(1)
                        Text {
                            objectName: "fritzBoxPhoneCallName" + row.index
                            Layout.fillWidth: true
                            text: row.title
                            elide: Text.ElideRight
                            color: row.modelData.direction === "missed" ? root.hangupColor : Material.foreground
                            font.pixelSize: root.fontPx(14)
                        }
                        RowLayout {
                            spacing: root.px(5)
                            Text {
                                text: row.modelData.direction === "outgoing" ? "↗" : "↙"
                                color: root.directionColor(row.modelData.direction)
                                font.pixelSize: root.fontPx(11)
                                font.weight: Font.Bold
                            }
                            Text {
                                Layout.fillWidth: true
                                text: {
                                    const parts = [root.directionText(row.modelData.direction), root.dateText(row.modelData.date)]
                                    if (row.modelData.durationMinutes > 0)
                                        parts.push(qsTr("%1 min").arg(row.modelData.durationMinutes))
                                    return parts.join(" · ")
                                }
                                elide: Text.ElideRight
                                color: Qt.alpha(Material.foreground, 0.5)
                                font.pixelSize: root.fontPx(11)
                            }
                        }
                    }
                    Rectangle {
                        Layout.preferredWidth: root.px(34)
                        Layout.preferredHeight: root.px(34)
                        radius: width / 2
                        visible: row.modelData.number !== ""
                        color: rowArea.containsMouse ? root.okColor : Qt.alpha(root.okColor, 0.14)

                        Behavior on color {
                            ColorAnimation {
                                duration: 150
                            }
                        }
                        IconImage {
                            anchors.centerIn: parent
                            width: root.px(16)
                            height: width
                            sourceSize: Qt.size(width, height)
                            source: "icons/call.svg"
                            color: rowArea.containsMouse ? "white" : root.okColor
                        }
                    }
                }
                MouseArea {
                    id: rowArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: row.modelData.number !== "" ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: {
                        if (row.modelData.number !== "")
                            phone.dial(row.modelData.number)
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.registered && root.page === "keypad"
            spacing: root.px(8)

            Item {
                Layout.fillHeight: true
            }

            // The number typed so far, and who it is.
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(44)
                spacing: root.px(4)

                Item {
                    Layout.preferredWidth: root.px(36)
                }
                Text {
                    id: typedText
                    objectName: "fritzBoxPhoneNumber"
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.typed
                    elide: Text.ElideLeft
                    color: Material.foreground
                    font.pixelSize: root.fontPx(root.typed.length > 12 ? 22 : 28)
                    font.weight: Font.Light
                    font.letterSpacing: root.px(1)

                    Text {
                        anchors.centerIn: parent
                        visible: root.typed === ""
                        text: qsTr("Enter a number")
                        color: Qt.alpha(Material.foreground, 0.3)
                        font.pixelSize: root.fontPx(15)
                    }
                }
                Item {
                    Layout.preferredWidth: root.px(36)
                    Layout.preferredHeight: root.px(36)
                    opacity: root.typed !== "" ? 1 : 0

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 150
                        }
                    }
                    IconImage {
                        anchors.centerIn: parent
                        width: root.px(22)
                        height: width
                        sourceSize: Qt.size(width, height)
                        source: "icons/backspace.svg"
                        color: Qt.alpha(Material.foreground, backspaceArea.containsMouse ? 0.9 : 0.55)
                    }
                    MouseArea {
                        id: backspaceArea
                        objectName: "fritzBoxPhoneBackspace"
                        anchors.fill: parent
                        hoverEnabled: true
                        enabled: root.typed !== ""
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.typed = root.typed.slice(0, -1)
                        onPressAndHold: root.typed = ""
                    }
                }
            }

            // Phone book matches, to take over with a click.
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredHeight: root.px(26)
                spacing: root.px(6)

                Repeater {
                    model: root.suggestions

                    Rectangle {
                        id: suggestion
                        required property var modelData
                        required property int index
                        objectName: "fritzBoxPhoneSuggestion" + index
                        Layout.preferredHeight: root.px(26)
                        implicitWidth: suggestionText.implicitWidth + root.px(20)
                        radius: height / 2
                        color: suggestionArea.containsMouse ? Qt.alpha(Material.accent, 0.25) : Qt.alpha(Material.accent, 0.12)

                        Text {
                            id: suggestionText
                            anchors.centerIn: parent
                            text: suggestion.modelData.name
                            color: Material.accent
                            font.pixelSize: root.fontPx(11)
                            font.weight: Font.DemiBold
                        }
                        MouseArea {
                            id: suggestionArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.typed = suggestion.modelData.number.replace(/[^0-9+*#]/g, "")
                        }
                    }
                }
            }

            Keypad {
                Layout.alignment: Qt.AlignHCenter
            }

            RoundButton {
                objectName: "fritzBoxPhoneDial"
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: root.px(6)
                size: root.px(62)
                icon: "icons/call.svg"
                iconColor: "white"
                tint: root.okColor
                opacity: root.typed !== "" ? 1 : 0.45
                onClicked: root.dialTyped()
            }

            Item {
                Layout.fillHeight: true
            }
        }
    }

    // The call: who, how long, and its controls.
    Item {
        id: callView
        objectName: "fritzBoxPhoneCallView"
        anchors.fill: parent
        opacity: root.inCall || root.endedText !== "" ? 1 : 0
        visible: opacity > 0
        scale: root.inCall || root.endedText !== "" ? 1 : 1.04

        readonly property bool ringing: phone.callState === SipPhone.CallState.Incoming
        readonly property bool waiting: phone.callState === SipPhone.CallState.Dialing || phone.callState === SipPhone.CallState.Ringing
        readonly property bool connected: phone.callState === SipPhone.CallState.Connected
        // The keypad during a call needs the room the caller's picture takes.
        readonly property bool compact: connected && root.callKeypad
        readonly property color mood: ringing ? root.okColor : (connected ? Material.accent : (root.inCall ? Material.accent : Qt.alpha(Material.foreground, 0.5)))

        Behavior on opacity {
            NumberAnimation {
                duration: 260
            }
        }
        Behavior on scale {
            NumberAnimation {
                duration: 260
                easing.type: Easing.OutCubic
            }
        }

        // A soft glow behind the caller, in the color of the call's state.
        Rectangle {
            anchors.fill: parent
            radius: root.px(12)
            gradient: Gradient {
                GradientStop {
                    position: 0
                    color: Qt.alpha(callView.mood, root.dark ? 0.28 : 0.18)
                }
                GradientStop {
                    position: 0.65
                    color: "transparent"
                }
            }
        }

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: root.px(20)
            spacing: root.px(6)

            Item {
                Layout.fillHeight: true
                Layout.preferredHeight: root.px(10)
            }

            Item {
                id: halo
                property real ring: callView.compact ? root.px(56) : root.px(110)
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: halo.ring * 1.55
                Layout.preferredHeight: halo.ring * 1.55

                Behavior on ring {
                    NumberAnimation {
                        duration: 220
                        easing.type: Easing.OutCubic
                    }
                }

                // Rings that spread out while it rings or dials.
                Repeater {
                    model: 3

                    Rectangle {
                        id: pulse
                        required property int index
                        anchors.centerIn: parent
                        width: halo.ring
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: Math.max(1, root.px(2))
                        border.color: callView.mood
                        opacity: 0
                        visible: callView.ringing || callView.waiting

                        SequentialAnimation {
                            running: pulse.visible && callView.visible
                            loops: Animation.Infinite
                            onRunningChanged: if (!running)
                                pulse.opacity = 0
                            PauseAnimation {
                                duration: pulse.index * (callView.ringing ? 450 : 800)
                            }
                            ParallelAnimation {
                                NumberAnimation {
                                    target: pulse
                                    property: "scale"
                                    from: 1
                                    to: 1.55
                                    duration: callView.ringing ? 1350 : 2400
                                    easing.type: Easing.OutCubic
                                }
                                NumberAnimation {
                                    target: pulse
                                    property: "opacity"
                                    from: 0.7
                                    to: 0
                                    duration: callView.ringing ? 1350 : 2400
                                }
                            }
                            PauseAnimation {
                                duration: (2 - pulse.index) * (callView.ringing ? 450 : 800)
                            }
                        }
                    }
                }

                // During the call the halo breathes with the other side's
                // voice.
                Rectangle {
                    objectName: "fritzBoxPhoneVoice"
                    readonly property real level: phone.speakerLevel
                    anchors.centerIn: parent
                    width: halo.ring
                    height: width
                    radius: width / 2
                    visible: callView.connected
                    color: Qt.alpha(Material.accent, 0.18)
                    scale: 1 + Math.min(1, Math.sqrt(level)) * 0.45

                    Behavior on scale {
                        NumberAnimation {
                            duration: 90
                        }
                    }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: halo.ring
                    height: width
                    radius: width / 2
                    visible: callView.connected
                    color: Qt.alpha(Material.accent, 0.12)
                    scale: 1 + Math.min(1, Math.sqrt(phone.speakerLevel)) * 0.22

                    Behavior on scale {
                        NumberAnimation {
                            duration: 140
                        }
                    }
                }

                Avatar {
                    id: bigAvatar
                    anchors.centerIn: parent
                    width: halo.ring - root.px(10)
                    height: width
                    name: root.inCall ? (root.remoteHasName ? root.remoteTitle : "") : (root.endedTitle !== root.typed ? root.endedTitle : "")
                    border.width: Math.max(1, root.px(3))
                    border.color: Qt.alpha(callView.mood, 0.8)

                    // A little shake that says "pick me up".
                    SequentialAnimation on rotation {
                        running: callView.ringing && callView.visible
                        loops: Animation.Infinite
                        onRunningChanged: if (!running)
                            bigAvatar.rotation = 0
                        NumberAnimation {
                            to: -6
                            duration: 70
                        }
                        NumberAnimation {
                            to: 6
                            duration: 140
                        }
                        NumberAnimation {
                            to: -4
                            duration: 120
                        }
                        NumberAnimation {
                            to: 0
                            duration: 90
                        }
                        PauseAnimation {
                            duration: 1100
                        }
                    }
                }
            }

            Text {
                objectName: "fritzBoxPhoneRemoteName"
                Layout.fillWidth: true
                Layout.topMargin: root.px(8)
                horizontalAlignment: Text.AlignHCenter
                text: root.inCall ? root.remoteTitle : root.endedTitle
                elide: Text.ElideRight
                color: Material.foreground
                font.pixelSize: root.fontPx(callView.compact ? 18 : 24)
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "fritzBoxPhoneRemoteNumber"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: root.inCall && root.remoteHasName && !callView.compact
                text: phone.remoteNumber
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.fontPx(13)
            }
            Text {
                objectName: "fritzBoxPhoneState"
                Layout.fillWidth: true
                Layout.topMargin: root.px(4)
                horizontalAlignment: Text.AlignHCenter
                text: {
                    switch (phone.callState) {
                    case SipPhone.CallState.Incoming:
                        return qsTr("Incoming call")
                    case SipPhone.CallState.Dialing:
                        return qsTr("Calling…")
                    case SipPhone.CallState.Ringing:
                        return qsTr("Ringing…")
                    case SipPhone.CallState.Connected:
                        return root.durationText((root.now - phone.connectedSince) / 1000)
                    }
                    return root.endedText
                }
                color: callView.connected ? Material.foreground : callView.mood
                font.pixelSize: root.fontPx(callView.connected ? 18 : 14)
                font.weight: callView.connected ? Font.Light : Font.DemiBold
                font.features: {
                    "tnum": 1
                }
            }
            Text {
                objectName: "fritzBoxPhoneAudioError"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                visible: phone.audioErrorString !== "" && root.inCall
                wrapMode: Text.WordWrap
                text: phone.audioErrorString
                color: root.warnColor
                font.pixelSize: root.fontPx(11)
            }

            Item {
                Layout.fillHeight: true
            }

            Keypad {
                id: callKeypad
                objectName: "fritzBoxPhoneCallKeypadGrid"
                Layout.alignment: Qt.AlignHCenter
                visible: callView.connected && root.callKeypad
                keyName: "fritzBoxPhoneToneKey"
                keySize: root.px(42)
                rowSpacing: root.px(6)
            }

            // Answer or decline.
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: root.px(8)
                visible: callView.ringing
                spacing: root.px(64)

                ColumnLayout {
                    spacing: root.px(6)
                    RoundButton {
                        objectName: "fritzBoxPhoneDecline"
                        Layout.alignment: Qt.AlignHCenter
                        size: root.px(64)
                        icon: "icons/call_end.svg"
                        iconColor: "white"
                        tint: root.hangupColor
                        onClicked: phone.hangup()
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Decline")
                        color: Qt.alpha(Material.foreground, 0.65)
                        font.pixelSize: root.fontPx(11)
                    }
                }
                ColumnLayout {
                    spacing: root.px(6)
                    RoundButton {
                        id: answerButton
                        objectName: "fritzBoxPhoneAnswer"
                        Layout.alignment: Qt.AlignHCenter
                        size: root.px(64)
                        icon: "icons/call.svg"
                        iconColor: "white"
                        tint: root.okColor
                        onClicked: phone.answer()
                        transform: Translate {
                            id: hop
                        }

                        // Hops now and then, to draw the eye to it.
                        SequentialAnimation {
                            running: callView.ringing && callView.visible
                            loops: Animation.Infinite
                            onRunningChanged: if (!running)
                                hop.y = 0
                            PauseAnimation {
                                duration: 700
                            }
                            NumberAnimation {
                                target: hop
                                property: "y"
                                to: -root.px(10)
                                duration: 160
                                easing.type: Easing.OutQuad
                            }
                            NumberAnimation {
                                target: hop
                                property: "y"
                                to: 0
                                duration: 380
                                easing.type: Easing.OutBounce
                            }
                        }
                    }
                    Text {
                        Layout.alignment: Qt.AlignHCenter
                        text: qsTr("Answer")
                        color: Qt.alpha(Material.foreground, 0.65)
                        font.pixelSize: root.fontPx(11)
                    }
                }
            }

            // Mute, keypad and hang up, while calling and during the call.
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.bottomMargin: root.px(8)
                visible: callView.connected || callView.waiting
                spacing: root.px(22)

                RoundButton {
                    id: muteButton
                    objectName: "fritzBoxPhoneMute"
                    readonly property bool muted: phone.muted
                    Layout.alignment: Qt.AlignVCenter
                    icon: phone.muted ? "icons/mic_off.svg" : "icons/mic.svg"
                    tint: phone.muted ? Material.foreground : root.subtle
                    iconColor: phone.muted ? (root.dark ? "#1b1b1b" : "white") : Material.foreground
                    onClicked: phone.muted = !phone.muted

                    // How loud we are, around the button.
                    Rectangle {
                        objectName: "fritzBoxPhoneMicLevel"
                        readonly property real level: phone.micLevel
                        anchors.centerIn: parent
                        z: -1
                        width: parent.width
                        height: width
                        radius: width / 2
                        color: "transparent"
                        border.width: Math.max(1, root.px(2))
                        border.color: Qt.alpha(root.okColor, Math.min(1, level * 3))
                        scale: 1 + Math.min(1, Math.sqrt(level)) * 0.25
                    }
                }
                RoundButton {
                    objectName: "fritzBoxPhoneCallKeypad"
                    Layout.alignment: Qt.AlignVCenter
                    enabled: callView.connected
                    opacity: enabled ? 1 : 0.4
                    icon: "icons/dialpad.svg"
                    tint: root.callKeypad ? Qt.alpha(Material.accent, 0.3) : root.subtle
                    iconColor: root.callKeypad ? Material.accent : Material.foreground
                    onClicked: root.callKeypad = !root.callKeypad
                }
                RoundButton {
                    objectName: "fritzBoxPhoneHangup"
                    Layout.alignment: Qt.AlignVCenter
                    size: root.px(64)
                    icon: "icons/call_end.svg"
                    iconColor: "white"
                    tint: root.hangupColor
                    onClicked: phone.hangup()
                }
            }

            Item {
                Layout.preferredHeight: root.px(10)
                visible: !callView.ringing && !callView.connected && !callView.waiting
            }
        }
    }
}
