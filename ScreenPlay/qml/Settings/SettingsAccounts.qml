// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore as SPCore
import ScreenPlayIntegrations

// Settings ▸ Accounts: the Twitch accounts, Home Assistant servers, Bambu
// Lab printers and FRITZ!Boxes widgets can use. Logging in happens only here; a widget picks one of these.
SettingsPage {
    id: root
    objectName: "settingsAccounts"

    property Item modalSource
    // Twitch purple, darker on the light theme so it keeps its contrast. The
    // logo SVG has no colour of its own.
    readonly property color twitchColor: Material.theme === Material.Dark ? "#a970ff" : "#772ce8"

    function serviceName(service: string): string {
        if (service === "twitch")
            return qsTr("Twitch")
        if (service === "bambulab")
            return qsTr("Bambu Lab printer")
        if (service === "fritzbox")
            return qsTr("FRITZ!Box")
        return qsTr("Home Assistant")
    }

    function serviceIcon(service: string): string {
        if (service === "twitch")
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_twitch.svg"
        if (service === "bambulab")
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_3d_printer.svg"
        if (service === "fritzbox")
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_router.svg"
        return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_home.svg"
    }

    header: SettingsHeader {
        text: qsTr("Accounts")
        image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_supervisor_account.svg"
    }

    Column {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        Text {
            width: parent.width
            wrapMode: Text.WordWrap
            text: qsTr("Widgets that show Twitch streams, control your smart home, watch your 3D printer, show your FRITZ!Box's internet connection and calls or make this computer a phone use these accounts. With one account of a kind, widgets use it on their own; with several, you pick one in the widget's settings on the Configure page. Logins are kept in your system's password store.")
            color: Material.secondaryTextColor
            font.family: App.settings.font
            font.pointSize: 10
        }

        Repeater {
            model: AccountStore.accounts

            delegate: Rectangle {
                id: accountRow
                required property var modelData
                required property int index

                objectName: "account" + index
                width: parent.width
                height: 56
                radius: 4
                color: Material.theme === Material.Light ? "#f2f3f5" : Qt.lighter(Material.background, 1.15)

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 16
                    anchors.rightMargin: 8
                    spacing: 14

                    ColorImage {
                        Layout.preferredWidth: 22
                        Layout.preferredHeight: 22
                        source: root.serviceIcon(accountRow.modelData.service)
                        sourceSize: Qt.size(22, 22)
                        color: accountRow.modelData.service === "twitch" ? root.twitchColor : Material.foreground
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        Text {
                            objectName: "accountName" + accountRow.index
                            Layout.fillWidth: true
                            text: accountRow.modelData.name
                            elide: Text.ElideRight
                            color: Material.primaryTextColor
                            font.family: App.settings.font
                            font.pointSize: 11
                        }
                        Text {
                            objectName: "accountDetail" + accountRow.index
                            Layout.fillWidth: true
                            text: {
                                const details = accountRow.modelData.details
                                const service = root.serviceName(accountRow.modelData.service)
                                if (accountRow.modelData.service !== "fritzbox" || !details.phoneUsername)
                                    return service
                                const phone = details.phoneNumber ? qsTr("%1 · %2").arg(details.phoneName).arg(details.phoneNumber) : details.phoneName
                                return qsTr("%1 · Phone: %2").arg(service).arg(phone)
                            }
                            elide: Text.ElideRight
                            color: Material.secondaryTextColor
                            font.family: App.settings.font
                            font.pointSize: 9
                        }
                    }
                    Button {
                        objectName: "accountPhone" + accountRow.index
                        visible: accountRow.modelData.service === "fritzbox"
                        flat: true
                        text: qsTr("Phone")
                        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_call.svg"
                        font.family: App.settings.font
                        onClicked: {
                            phoneDialog.account = accountRow.modelData
                            phoneDialog.open()
                        }
                    }
                    Button {
                        objectName: "accountRemove" + accountRow.index
                        flat: true
                        text: qsTr("Remove")
                        font.family: App.settings.font
                        Material.foreground: Material.color(Material.Red, Material.Shade300)
                        onClicked: {
                            removeDialog.account = accountRow.modelData
                            removeDialog.open()
                        }
                    }
                }
            }
        }

        Text {
            objectName: "accountsEmpty"
            width: parent.width
            visible: AccountStore.accounts.length === 0
            text: qsTr("No accounts yet.")
            color: Material.hintTextColor
            font.family: App.settings.font
            font.pointSize: 10
        }

        Button {
            id: addAccountButton
            objectName: "accountsAdd"
            text: qsTr("Add account")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
            font.family: App.settings.font
            onClicked: addAccountMenu.open()

            Menu {
                id: addAccountMenu
                objectName: "accountsAddMenu"
                width: 260
                y: addAccountButton.height
                font.family: App.settings.font

                MenuItem {
                    objectName: "accountsAddTwitch"
                    text: qsTr("Twitch account")
                    icon.source: root.serviceIcon("twitch")
                    icon.color: root.twitchColor
                    onTriggered: {
                        twitchLogin.start()
                        twitchDialog.open()
                    }
                }
                MenuItem {
                    objectName: "accountsAddHomeAssistant"
                    text: qsTr("Home Assistant server")
                    icon.source: root.serviceIcon("homeassistant")
                    onTriggered: homeAssistantDialog.open()
                }
                MenuItem {
                    objectName: "accountsAddBambuLab"
                    text: qsTr("Bambu Lab printer")
                    icon.source: root.serviceIcon("bambulab")
                    onTriggered: {
                        bambuLabLogin.startDiscovery()
                        bambuLabDialog.open()
                    }
                }
                MenuItem {
                    objectName: "accountsAddFritzBox"
                    text: qsTr("FRITZ!Box")
                    icon.source: root.serviceIcon("fritzbox")
                    onTriggered: fritzBoxDialog.open()
                }
            }
        }
    }

    TwitchAccountLogin {
        id: twitchLogin
        onAccountAdded: twitchDialog.close()
    }

    HomeAssistantAccountLogin {
        id: homeAssistantLogin
        onAccountAdded: homeAssistantDialog.close()
    }

    BambuLabAccountLogin {
        id: bambuLabLogin
        onAccountAdded: bambuLabDialog.close()
    }

    FritzBoxAccountLogin {
        id: fritzBoxLogin
        onAccountAdded: fritzBoxDialog.close()
    }

    FritzBoxAccountLogin {
        id: phoneLogin
        onPhoneSaved: phoneDialog.close()
    }

    component AccountDialog: Dialog {
        anchors.centerIn: Overlay.overlay
        width: 460
        modal: true
        font.family: App.settings.font
        Overlay.modal: SPCore.ModalBackgroundBlur {
            sourceItem: root.modalSource
        }
    }

    // A "How do I get this?" link that unfolds numbered steps.
    component HowTo: ColumnLayout {
        id: howTo
        property list<string> steps
        property bool expanded: false
        Layout.fillWidth: true
        spacing: 6

        Label {
            objectName: howTo.objectName + "Toggle"
            text: (howTo.expanded ? "▾ " : "▸ ") + qsTr("How do I get this?")
            color: Material.accent

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: howTo.expanded = !howTo.expanded
            }
        }
        Repeater {
            model: howTo.expanded ? howTo.steps : []

            Label {
                required property string modelData
                required property int index
                Layout.fillWidth: true
                Layout.leftMargin: 12
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: (index + 1) + ". " + modelData
            }
        }
    }

    AccountDialog {
        id: twitchDialog
        objectName: "twitchAccountDialog"
        title: qsTr("Add a Twitch account")
        onClosed: twitchLogin.cancel()

        ColumnLayout {
            anchors.fill: parent
            spacing: 12

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: twitchLogin.state === TwitchAccountLogin.State.Failed ? twitchLogin.errorString : qsTr("Open twitch.tv/activate, log in and enter this code. ScreenPlay only asks to see which channels you follow.")
            }
            Label {
                objectName: "twitchUserCode"
                Layout.alignment: Qt.AlignHCenter
                visible: twitchLogin.state === TwitchAccountLogin.State.WaitingForUser
                text: twitchLogin.userCode
                font.pointSize: 24
                font.weight: Font.Bold
                font.letterSpacing: 4
            }
            BusyIndicator {
                Layout.alignment: Qt.AlignHCenter
                visible: twitchLogin.state === TwitchAccountLogin.State.Idle
                running: visible
            }
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                text: twitchLogin.state === TwitchAccountLogin.State.Failed ? qsTr("Try again") : qsTr("Open twitch.tv/activate")
                flat: true
                enabled: twitchLogin.state !== TwitchAccountLogin.State.Idle
                onClicked: {
                    if (twitchLogin.state === TwitchAccountLogin.State.Failed)
                        twitchLogin.start()
                    else
                        Qt.openUrlExternally(twitchLogin.verificationUri)
                }
            }
        }
    }

    AccountDialog {
        id: homeAssistantDialog
        objectName: "homeAssistantAccountDialog"
        title: qsTr("Add a Home Assistant server")
        onClosed: {
            homeAssistantLogin.cancel()
            tokenField.clear()
        }

        ColumnLayout {
            anchors.fill: parent
            // Room for the Material field labels, which float above the field.
            spacing: 18

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: qsTr("Create a long-lived access token on your Home Assistant profile page, under Security.")
            }
            HowTo {
                objectName: "homeAssistantHowTo"
                steps: [qsTr("Open Home Assistant in your browser and click your user name at the bottom left."), qsTr("Open the Security tab."), qsTr("Under \"Long-lived access tokens\", click Create token and name it, for example ScreenPlay."), qsTr("Copy the token and paste it below. Home Assistant shows it only once.")]
            }
            TextField {
                id: serverField
                objectName: "homeAssistantServer"
                Layout.fillWidth: true
                placeholderText: "http://homeassistant.local:8123"
                onAccepted: tokenField.forceActiveFocus()
            }
            TextField {
                id: tokenField
                objectName: "homeAssistantToken"
                Layout.fillWidth: true
                placeholderText: qsTr("Access token")
                echoMode: TextInput.Password
                onAccepted: homeAssistantLogin.add(serverField.text, tokenField.text)
            }
            Label {
                objectName: "homeAssistantError"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: homeAssistantLogin.state === HomeAssistantAccountLogin.State.Failed
                text: homeAssistantLogin.errorString
                color: Material.color(Material.Red, Material.Shade300)
            }
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                objectName: "homeAssistantConnect"
                text: homeAssistantLogin.state === HomeAssistantAccountLogin.State.Connecting ? qsTr("Connecting…") : qsTr("Connect")
                flat: true
                enabled: serverField.text.trim() !== "" && tokenField.text.trim() !== "" && homeAssistantLogin.state !== HomeAssistantAccountLogin.State.Connecting
                onClicked: homeAssistantLogin.add(serverField.text, tokenField.text)
            }
        }
    }

    AccountDialog {
        id: bambuLabDialog
        objectName: "bambuLabAccountDialog"
        title: qsTr("Add a Bambu Lab printer")
        onClosed: {
            bambuLabLogin.stopDiscovery()
            bambuLabLogin.cancel()
            accessCodeField.clear()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 18

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: qsTr("ScreenPlay talks to the printer on your network. The access code is on the printer's screen, in its network (WLAN) settings.")
            }
            RowLayout {
                objectName: "bambuLabSearching"
                Layout.fillWidth: true
                visible: bambuLabLogin.searching
                spacing: 10

                BusyIndicator {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    padding: 0
                    running: bambuLabLogin.searching
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Material.secondaryTextColor
                    text: qsTr("Searching your network for printers…")
                }
            }
            Label {
                objectName: "bambuLabNoneFound"
                Layout.fillWidth: true
                visible: !bambuLabLogin.searching && bambuLabLogin.discoveredPrinters.length === 0
                wrapMode: Text.WordWrap
                color: Material.hintTextColor
                text: qsTr("No printer found on your network. Enter its IP address and serial number, both on the printer's screen.")
            }
            ColumnLayout {
                objectName: "bambuLabDiscovered"
                Layout.fillWidth: true
                visible: bambuLabLogin.discoveredPrinters.length > 0
                spacing: 4

                Label {
                    Layout.fillWidth: true
                    color: Material.secondaryTextColor
                    text: qsTr("Printers found on your network")
                }
                Repeater {
                    model: bambuLabLogin.discoveredPrinters

                    RowLayout {
                        id: discoveredPrinter
                        required property var modelData
                        required property int index
                        readonly property bool chosen: hostField.text.trim() === modelData.host && serialField.text.trim().toUpperCase() === modelData.serial
                        Layout.fillWidth: true
                        spacing: 10

                        Label {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: qsTr("%1 · %2").arg(discoveredPrinter.modelData.name || discoveredPrinter.modelData.model || discoveredPrinter.modelData.serial).arg(discoveredPrinter.modelData.host)
                        }
                        Button {
                            objectName: "bambuLabUse" + discoveredPrinter.index
                            text: discoveredPrinter.chosen ? qsTr("Selected") : qsTr("Use")
                            enabled: !discoveredPrinter.chosen
                            flat: true
                            onClicked: {
                                hostField.text = discoveredPrinter.modelData.host
                                serialField.text = discoveredPrinter.modelData.serial
                                accessCodeField.forceActiveFocus()
                            }
                        }
                    }
                }
            }
            TextField {
                id: hostField
                objectName: "bambuLabHost"
                Layout.fillWidth: true
                placeholderText: qsTr("IP address, like 192.168.1.50")
                onAccepted: serialField.forceActiveFocus()
            }
            TextField {
                id: serialField
                objectName: "bambuLabSerial"
                Layout.fillWidth: true
                placeholderText: qsTr("Serial number")
                onAccepted: accessCodeField.forceActiveFocus()
            }
            TextField {
                id: accessCodeField
                objectName: "bambuLabAccessCode"
                Layout.fillWidth: true
                placeholderText: qsTr("Access code")
                echoMode: TextInput.Password
                onAccepted: bambuLabLogin.add(hostField.text, serialField.text, accessCodeField.text)
            }
            Label {
                objectName: "bambuLabError"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: bambuLabLogin.state === BambuLabAccountLogin.State.Failed
                text: bambuLabLogin.errorString
                color: Material.color(Material.Red, Material.Shade300)
            }
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                objectName: "bambuLabConnect"
                text: bambuLabLogin.state === BambuLabAccountLogin.State.Connecting ? qsTr("Connecting…") : qsTr("Connect")
                flat: true
                enabled: hostField.text.trim() !== "" && serialField.text.trim() !== "" && accessCodeField.text.trim() !== "" && bambuLabLogin.state !== BambuLabAccountLogin.State.Connecting
                onClicked: bambuLabLogin.add(hostField.text, serialField.text, accessCodeField.text)
            }
        }
    }

    AccountDialog {
        id: fritzBoxDialog
        objectName: "fritzBoxAccountDialog"
        title: qsTr("Add a FRITZ!Box")
        onClosed: {
            fritzBoxLogin.cancel()
            fritzBoxPassword.clear()
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 18

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: qsTr("ScreenPlay logs in with a FRITZ!Box user. Best create one just for ScreenPlay.")
            }
            HowTo {
                objectName: "fritzBoxHowTo"
                steps: [qsTr("Open fritz.box in your browser and log in."), qsTr("Go to System ▸ FRITZ!Box Users and click Add User. Pick a user name and password."), qsTr("Allow \"FRITZ!Box Settings\" for the internet widget and \"Voice messages, faxes and call list\" for the calls widget, then click Apply."), qsTr("Make sure \"Allow access for applications\" is on under Home Network ▸ Network ▸ Network Settings."), qsTr("To see calls as they ring, dial #96*5* once on a phone connected to the box.")]
            }
            TextField {
                id: fritzBoxHost
                objectName: "fritzBoxHost"
                Layout.fillWidth: true
                text: "fritz.box"
                placeholderText: qsTr("Address, like fritz.box or 192.168.178.1")
                onAccepted: fritzBoxUser.forceActiveFocus()
            }
            TextField {
                id: fritzBoxUser
                objectName: "fritzBoxUser"
                Layout.fillWidth: true
                placeholderText: qsTr("User name")
                onAccepted: fritzBoxPassword.forceActiveFocus()
            }
            TextField {
                id: fritzBoxPassword
                objectName: "fritzBoxPassword"
                Layout.fillWidth: true
                placeholderText: qsTr("Password")
                echoMode: TextInput.Password
                onAccepted: fritzBoxLogin.add(fritzBoxHost.text, fritzBoxUser.text, fritzBoxPassword.text)
            }
            Label {
                objectName: "fritzBoxError"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: fritzBoxLogin.state === FritzBoxAccountLogin.State.Failed
                text: fritzBoxLogin.errorString
                color: Material.color(Material.Red, Material.Shade300)
            }
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                objectName: "fritzBoxConnect"
                text: fritzBoxLogin.state === FritzBoxAccountLogin.State.Connecting ? qsTr("Connecting…") : qsTr("Connect")
                flat: true
                enabled: fritzBoxHost.text.trim() !== "" && fritzBoxPassword.text !== "" && fritzBoxLogin.state !== FritzBoxAccountLogin.State.Connecting
                onClicked: fritzBoxLogin.add(fritzBoxHost.text, fritzBoxUser.text, fritzBoxPassword.text)
            }
        }
    }

    AccountDialog {
        id: phoneDialog
        objectName: "fritzBoxPhoneDialog"
        property var account: null
        readonly property bool hasPhone: account !== null && !!account.details.phoneUsername
        readonly property bool loading: phoneLogin.state === FritzBoxAccountLogin.State.Connecting
        readonly property var choices: phoneLogin.phones.map(phone => ({
                    "text": phone.number ? qsTr("%1 · %2").arg(phone.name).arg(phone.number) : phone.name,
                    "value": phone.username
                }))
        title: qsTr("Use this computer as a phone")
        onOpened: {
            phonePassword.clear()
            phoneUser.text = hasPhone ? account.details.phoneUsername : ""
            phoneLogin.loadPhones(account.id)
        }
        onClosed: phoneLogin.cancel()

        Connections {
            target: phoneLogin
            function onPhonesLoaded() {
                const current = phoneDialog.hasPhone ? phoneDialog.account.details.phoneUsername : ""
                const index = phoneDialog.choices.findIndex(choice => choice.value === current)
                phoneChoice.currentIndex = index >= 0 ? index : 0
            }
        }

        ColumnLayout {
            anchors.fill: parent
            spacing: 18

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                text: qsTr("The phone widget makes this computer one of your FRITZ!Box's IP phones, with the microphone and speaker from Settings ▸ Phone. Pick the IP phone you set up for it and enter its password.")
            }
            HowTo {
                objectName: "fritzBoxPhoneHowTo"
                steps: [qsTr("Open fritz.box in your browser and log in."), qsTr("Go to Telephony ▸ Telephony Devices and click Set Up New Device."), qsTr("Choose Telephone (with and without answering machine), then LAN/WLAN (IP telephone). Name it, for example ScreenPlay."), qsTr("Enter a user name and a password of at least 8 characters, then pick the numbers it calls out with and rings for."), qsTr("Come back here, pick the new phone and enter its password.")]
            }
            RowLayout {
                Layout.fillWidth: true
                visible: phoneDialog.loading
                spacing: 10

                BusyIndicator {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    padding: 0
                    running: phoneDialog.loading
                }
                Label {
                    Layout.fillWidth: true
                    color: Material.secondaryTextColor
                    text: qsTr("Asking the FRITZ!Box for its IP phones…")
                }
            }
            ComboBox {
                id: phoneChoice
                objectName: "fritzBoxPhoneChoice"
                Layout.fillWidth: true
                visible: !phoneDialog.loading && phoneDialog.choices.length > 0
                model: phoneDialog.choices
                textRole: "text"
                valueRole: "value"
            }
            // The box's user may not be allowed to list its phones.
            TextField {
                id: phoneUser
                objectName: "fritzBoxPhoneUser"
                Layout.fillWidth: true
                visible: !phoneDialog.loading && phoneDialog.choices.length === 0
                placeholderText: qsTr("User name of the IP phone")
                onAccepted: phonePassword.forceActiveFocus()
            }
            TextField {
                id: phonePassword
                objectName: "fritzBoxPhonePassword"
                Layout.fillWidth: true
                placeholderText: qsTr("Password of the IP phone")
                echoMode: TextInput.Password
                onAccepted: phoneSave.clicked()
            }
            Label {
                objectName: "fritzBoxPhoneError"
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                visible: phoneLogin.state === FritzBoxAccountLogin.State.Failed
                text: phoneLogin.errorString
                color: Material.color(Material.Red, Material.Shade300)
            }
        }

        footer: DialogButtonBox {
            Button {
                objectName: "fritzBoxPhoneRemove"
                visible: phoneDialog.hasPhone
                text: qsTr("Remove phone")
                flat: true
                Material.foreground: Material.color(Material.Red, Material.Shade300)
                onClicked: {
                    phoneLogin.removePhone(phoneDialog.account.id)
                    phoneDialog.close()
                }
            }
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                id: phoneSave
                objectName: "fritzBoxPhoneSave"
                text: qsTr("Save")
                flat: true
                enabled: !phoneDialog.loading && phonePassword.text !== "" && (phoneChoice.visible || phoneUser.text.trim() !== "")
                onClicked: phoneLogin.setPhone(phoneDialog.account.id, phoneChoice.visible ? phoneChoice.currentValue : phoneUser.text, phonePassword.text)
            }
        }
    }

    AccountDialog {
        id: removeDialog
        objectName: "removeAccountDialog"
        property var account: null
        title: qsTr("Remove %1?").arg(account ? account.name : "")

        Label {
            width: parent.width
            wrapMode: Text.WordWrap
            color: Material.secondaryTextColor
            text: qsTr("Widgets that use this account stop showing its data until you add it again or pick another one.")
        }

        footer: DialogButtonBox {
            Button {
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                objectName: "removeAccountConfirm"
                text: qsTr("Remove")
                flat: true
                Material.foreground: Material.color(Material.Red, Material.Shade300)
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: {
            if (account.service === "twitch")
                twitchLogin.removeAccount(account.id)
            else
                AccountStore.remove(account.id)
        }
    }
}
