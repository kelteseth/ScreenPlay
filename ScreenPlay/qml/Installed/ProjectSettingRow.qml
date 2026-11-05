// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

// One setting in the list of the ProjectSettingsEditor, drawn like the control
// the user gets, so the effect of an edit shows right away.
Item {
    id: root

    required property var editor
    required property var setting
    required property string indexSuffix

    readonly property bool selected: editor.selectedSetting === setting
    readonly property string title: editor.revision >= 0 ? (setting.text !== "" ? setting.text : setting.name) : ""
    readonly property string previewType: editor.revision >= 0 ? setting.type : ""
    readonly property bool hasError: editor.errors[setting.uid] !== undefined

    implicitHeight: 40
    objectName: "editSettingRow_" + indexSuffix

    Rectangle {
        anchors.fill: parent
        color: root.selected ? Qt.alpha(Material.accent, 0.16) : mouseArea.containsMouse ? Qt.alpha(Material.foreground, 0.05) : "transparent"
    }
    Rectangle {
        visible: root.selected
        width: 3
        height: parent.height
        color: Material.accent
    }

    RowLayout {
        anchors {
            fill: parent
            leftMargin: 28
            rightMargin: 16
        }
        spacing: 8

        Rectangle {
            visible: root.hasError
            Layout.preferredWidth: 8
            Layout.preferredHeight: 8
            radius: 4
            color: Material.color(Material.Red)
        }
        Label {
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: 24
            text: root.title
            elide: Text.ElideRight
            verticalAlignment: Text.AlignVCenter
            font.family: App.settings.font
            font.pixelSize: 14
        }
        Loader {
            Layout.fillWidth: root.previewType === "slider"
            Layout.preferredWidth: root.previewType === "slider" ? 1 : implicitWidth
            Layout.preferredHeight: 24
            Layout.maximumWidth: 150
            sourceComponent: {
                switch (root.previewType) {
                case "slider":
                    return sliderPreview
                case "bool":
                    return boolPreview
                case "color":
                    return colorPreview
                }
                return textPreview
            }
        }
    }

    // Above the preview controls: a click selects, it doesn't change the value.
    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        onClicked: root.editor.select(root.setting)
    }

    Component {
        id: sliderPreview

        RowLayout {
            spacing: 4

            Slider {
                Layout.fillWidth: true
                Layout.preferredHeight: 24
                padding: 0
                from: root.editor.revision >= 0 ? root.editor.parseNumber(root.setting.from) || 0 : 0
                to: root.editor.revision >= 0 ? root.editor.parseNumber(root.setting.to) || 0 : 0
                value: root.editor.revision >= 0 ? root.editor.parseNumber(root.setting.sliderValue) || 0 : 0
            }
            Label {
                // A fixed width, or sliders would start at a different x per value.
                Layout.preferredWidth: 36
                Layout.preferredHeight: 24
                text: root.editor.revision >= 0 ? root.setting.sliderValue : ""
                elide: Text.ElideRight
                horizontalAlignment: Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                color: Material.secondaryTextColor
                font.family: App.settings.font
                font.pixelSize: 13
            }
        }
    }

    Component {
        id: boolPreview

        CheckBox {
            // Exactly the box, so its right edge lines up with the other previews.
            implicitWidth: 18
            implicitHeight: 24
            padding: 0
            spacing: 0
            checked: root.editor.revision >= 0 && root.setting.boolValue
        }
    }

    Component {
        id: colorPreview

        Rectangle {
            implicitWidth: 28
            implicitHeight: 24
            radius: 3
            border.width: 1
            border.color: Material.dividerColor
            color: root.editor.revision >= 0 && !root.hasError ? root.setting.colorValue : "transparent"
        }
    }

    Component {
        id: textPreview

        Label {
            width: Math.min(implicitWidth, 140)
            elide: Text.ElideRight
            horizontalAlignment: Text.AlignRight
            verticalAlignment: Text.AlignVCenter
            color: Material.secondaryTextColor
            font.family: App.settings.font
            font.pixelSize: 13
            text: {
                if (root.editor.revision < 0)
                    return ""
                switch (root.previewType) {
                case "file":
                    return root.setting.fileValue !== "" ? root.setting.fileValue : qsTr("No file")
                case "text":
                    return root.setting.textValue
                case "list":
                    return qsTr("%1 entries").arg(root.setting.listValue.split("\n").filter(entry => entry.trim() !== "").length)
                case "account":
                    return root.editor.serviceLabel(root.setting.service)
                }
                return root.previewType
            }
        }
    }
}
