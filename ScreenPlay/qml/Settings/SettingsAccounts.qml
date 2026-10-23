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

// Settings ▸ Accounts: the Twitch accounts, Home Assistant servers and Bambu
// Lab printers widgets can use. Logging in happens only here; a widget picks one of these.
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
        return qsTr("Home Assistant")
    }

    function serviceIcon(service: string): string {
        if (service === "twitch")
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_twitch.svg"
        if (service === "bambulab")
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_3d_printer.svg"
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
            text: qsTr("Widgets that show Twitch streams, control your smart home or watch your 3D printer use these accounts. With one account of a kind, widgets use it on their own; with several, you pick one in the widget's settings on the Configure page. Logins are kept in your system's password store.")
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
                            Layout.fillWidth: true
                            text: accountRow.modelData.name
                            elide: Text.ElideRight
                            color: Material.primaryTextColor
                            font.family: App.settings.font
                            font.pointSize: 11
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.serviceName(accountRow.modelData.service)
                            color: Material.secondaryTextColor
                            font.family: App.settings.font
                            font.pointSize: 9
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

        Row {
            spacing: 10

            Button {
                objectName: "accountsAddTwitch"
                text: qsTr("Add Twitch account")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_twitch.svg"
                icon.color: root.twitchColor
                font.family: App.settings.font
                onClicked: {
                    twitchLogin.start()
                    twitchDialog.open()
                }
            }
            Button {
                objectName: "accountsAddHomeAssistant"
                text: qsTr("Add Home Assistant server")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_home.svg"
                font.family: App.settings.font
                onClicked: homeAssistantDialog.open()
            }
            Button {
                objectName: "accountsAddBambuLab"
                text: qsTr("Add Bambu Lab printer")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_3d_printer.svg"
                font.family: App.settings.font
                onClicked: {
                    bambuLabLogin.startDiscovery()
                    bambuLabDialog.open()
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

    component AccountDialog: Dialog {
        anchors.centerIn: Overlay.overlay
        width: 460
        modal: true
        font.family: App.settings.font
        Overlay.modal: SPCore.ModalBackgroundBlur {
            sourceItem: root.modalSource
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
