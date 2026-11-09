// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

// Matches the category headlines of the project.json settings.
Text {
    font.family: App.settings.font
    font.pointSize: 18
    color: Qt.darker(Material.foreground)
    verticalAlignment: Text.AlignVCenter
    Layout.preferredHeight: 50
}
