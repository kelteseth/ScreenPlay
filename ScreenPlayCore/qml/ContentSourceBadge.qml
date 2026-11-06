// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls.Material

/*!
    \qmltype ContentSourceBadge
    \brief Tells a read-only Workshop download apart from the user's own,
           editable copy of an item.
*/
HoverIconBadge {
    id: root

    required property bool readOnly

    iconSource: root.readOnly ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_lock.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_edit.svg"
    label: root.readOnly ? qsTr("Workshop · read only") : qsTr("Local · editable")
    backgroundColor: root.readOnly ? Qt.rgba(0, 0, 0, 0.5) : Material.color(Material.Green, Material.Shade800)
}
