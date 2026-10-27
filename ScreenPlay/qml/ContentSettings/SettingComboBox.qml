// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// The Material insets make a ComboBox taller than a SettingRow.
ComboBox {
    textRole: "text"
    valueRole: "value"
    topInset: 0
    bottomInset: 0
    Layout.fillWidth: true
    Layout.preferredHeight: 38
    Layout.rightMargin: 10
}
