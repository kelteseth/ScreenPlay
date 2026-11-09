// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl

Rectangle {
    radius: 5
    layer.enabled: true
    color: Material.theme === Material.Light ? "white" : Material.background

    layer.effect: ElevationEffect {
        elevation: 4
    }
}
