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

// Settings ▸ Accounts: the Twitch accounts and Home Assistant servers widgets
// can use. Logging in happens only here; a widget picks one of these.
SettingsPage {
    id: root
    objectName: "settingsAccounts"

    property Item modalSource
    // Twitch purple, darker on the light theme so it keeps its contrast. The
    // logo SVG has no colour of its own.
    readonly property color twitchColor: Material.theme === Material.Dark ? "#a970ff" : "#772ce8"

    function serviceName(service: string): string {
        return service === "twitch" ? qsTr("Twitch") : qsTr("Home Assistant")
    }

    function serviceIcon(service: string): string {
        return service === "twitch" ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_twitch.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_home.svg"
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
            text: qsTr("Widgets that show Twitch streams or control your smart home use these accounts. With one account of a kind, widgets use it on their own; with several, you pick one in the widget's settings on the Configure page. Logins are kept in your system's password store.")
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
