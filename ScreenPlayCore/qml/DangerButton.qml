// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

/*!
    \qmltype DangerButton
    \brief Flat red button with an X for actions that close, remove or reset
           something. Use it for every such button so they all look the same.
*/
Button {
    flat: true
    icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_close.svg"
    icon.width: 14
    icon.height: 14
    // The light red used on the dark theme is too faint on white.
    Material.foreground: Material.color(Material.Red, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade700)
}
