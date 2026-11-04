// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore as SPCore

Popup {
    id: root

    property Item modalSource

    objectName: "installedContentMigrationPopup"
    visible: App.installedContentMigrator.running
    modal: true
    closePolicy: Popup.NoAutoClose
    width: 480
    padding: 24
    anchors.centerIn: Overlay.overlay

    Overlay.modal: SPCore.ModalBackgroundBlur {
        sourceItem: root.modalSource
    }

    contentItem: ColumnLayout {
        spacing: 12

        Label {
            Layout.fillWidth: true
            text: qsTr("Moving your content to its new folder")
            color: Material.accentColor
            font.pixelSize: 18
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Your own wallpapers and widgets now have their own folder, separate from Steam Workshop downloads. This only happens once.")
            color: Material.secondaryTextColor
            wrapMode: Text.WordWrap
        }
        ProgressBar {
            objectName: "installedContentMigrationProgress"
            Layout.fillWidth: true
            value: App.installedContentMigrator.progress
        }
        Label {
            Layout.fillWidth: true
            text: App.installedContentMigrator.currentItem
            color: Material.secondaryTextColor
            elide: Text.ElideMiddle
        }
    }
}
