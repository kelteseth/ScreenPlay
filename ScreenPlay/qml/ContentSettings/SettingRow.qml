// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

// One compact settings line, label left and control right, laid out like the
// project.json rows of MonitorsProjectSettingItem so both line up in one list.
RowLayout {
    id: root

    property alias text: label.text

    spacing: 20
    Layout.fillWidth: true
    Layout.preferredHeight: 44

    Text {
        id: label
        font.family: App.settings.font
        font.pointSize: 12
        color: Material.foreground
        elide: Text.ElideRight
        Layout.preferredWidth: root.width * 0.4
        Layout.leftMargin: 25
    }
}
