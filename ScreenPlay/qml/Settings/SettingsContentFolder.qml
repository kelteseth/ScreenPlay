// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

Item {
    id: root

    property string headline
    property string path
    property bool isChecked: true
    property string buttonText

    signal checkboxChanged(bool checked)
    signal buttonPressed

    width: parent.width
    implicitHeight: row.implicitHeight + 12

    RowLayout {
        id: row
        spacing: 12
        anchors {
            left: parent.left
            leftMargin: 12
            right: parent.right
            rightMargin: 20
            verticalCenter: parent.verticalCenter
        }

        CheckBox {
            objectName: root.objectName + "CheckBox"
            checked: root.isChecked
            onClicked: root.checkboxChanged(checked)
            Accessible.name: root.headline
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                Layout.fillWidth: true
                text: root.headline
                color: Material.foreground
                font.family: App.settings.font
                font.pointSize: 12
                wrapMode: Text.WordWrap
            }
            Text {
                Layout.fillWidth: true
                objectName: root.objectName + "Path"
                text: root.path
                color: Material.theme === Material.Light ? Qt.lighter(Material.foreground) : Qt.darker(Material.foreground)
                font.family: App.settings.font
                font.pointSize: 10
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
            }
        }
        Button {
            objectName: root.objectName + "Button"
            visible: root.buttonText !== ""
            text: root.buttonText
            onClicked: root.buttonPressed()
        }
    }
}
