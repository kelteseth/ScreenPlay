// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore as SPCore

Popup {
    id: root

    property string contentTitle
    property url previewSource
    property bool unsubscribes: false
    property Item modalSource

    signal confirmed

    modal: true
    dim: true
    focus: true
    padding: 32
    width: 680
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    background: Rectangle {
        radius: 5
        color: Material.theme === Material.Dark ? Qt.darker(Material.backgroundColor) : Material.backgroundColor
        // Nearly the same color as the blurred page behind it.
        border.width: 1
        border.color: Material.dividerColor
    }

    Overlay.modal: SPCore.ModalBackgroundBlur {
        colorOverlayOpacity: .4
        blur: .6
        sourceItem: root.modalSource
        hideSource: root.hideModalSource
    }

    // Shows the page again during the exit animation, or it would stay hidden
    // behind the fading blur.
    property bool hideModalSource: true
    onAboutToHide: root.hideModalSource = false
    onAboutToShow: root.hideModalSource = true
    onOpened: btnCancel.forceActiveFocus()

    contentItem: ColumnLayout {
        spacing: 20

        Pane {
            Layout.fillWidth: true
            padding: 20
            background: SettingsCardBackground {}

            RowLayout {
                spacing: 20
                anchors {
                    left: parent.left
                    right: parent.right
                }

                Image {
                    Layout.preferredWidth: 256
                    Layout.preferredHeight: 144
                    Layout.alignment: Qt.AlignTop
                    source: root.previewSource
                    sourceSize.width: 512
                    fillMode: Image.PreserveAspectCrop
                    clip: true
                    Accessible.ignored: true
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignTop
                    spacing: 12

                    Label {
                        objectName: "removeContentHeadline"
                        Layout.fillWidth: true
                        text: root.contentTitle
                        textFormat: Text.PlainText
                        font.family: App.settings.font
                        font.pointSize: 14
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }

                    EffectRow {
                        icon: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_delete.svg"
                        text: root.unsubscribes ? qsTr("Deletes its files from this PC.") : qsTr("Deletes its files from this PC. This can't be undone.")
                    }

                    EffectRow {
                        visible: root.unsubscribes
                        icon: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_steam.svg"
                        text: qsTr("Unsubscribes you on Steam, so it doesn't download again. You can subscribe again in the Workshop.")
                    }
                }
            }
        }

        RowLayout {
            Layout.alignment: Qt.AlignRight
            spacing: 10

            Button {
                id: btnCancel
                objectName: "removeContentCancel"
                text: qsTr("Cancel")
                onClicked: root.close()
            }

            Button {
                objectName: "removeContentConfirm"
                text: root.unsubscribes ? qsTr("Unsubscribe and Remove") : qsTr("Remove")
                Material.background: Material.color(Material.Red, Material.Shade700)
                Material.foreground: "white"
                onClicked: {
                    root.close()
                    root.confirmed()
                }
            }
        }
    }

    component EffectRow: RowLayout {
        property alias icon: effectIcon.source
        property alias text: effectText.text

        Layout.fillWidth: true
        spacing: 12

        IconImage {
            id: effectIcon
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            Layout.alignment: Qt.AlignTop
            sourceSize: Qt.size(18, 18)
            color: Material.secondaryTextColor
        }

        Label {
            id: effectText
            Layout.fillWidth: true
            color: Material.secondaryTextColor
            font.family: App.settings.font
            wrapMode: Text.Wrap
        }
    }
}
