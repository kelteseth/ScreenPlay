// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Dialogs
import QtQuick.Layouts
import ScreenPlay

// All fields of the setting selected in the ProjectSettingsEditor. Created anew
// for each selection, so the fields only read the setting once.
ColumnLayout {
    id: root

    required property var editor
    required property var setting

    property string settingType: setting.type
    readonly property string error: editor.errors[setting.uid] !== undefined ? editor.errors[setting.uid] : ""
    readonly property int labelWidth: 120

    component FormLabel: Label {
        Layout.preferredWidth: root.labelWidth
        Layout.alignment: Qt.AlignVCenter
        verticalAlignment: Text.AlignVCenter
        color: Material.secondaryTextColor
        elide: Text.ElideRight
        font.family: App.settings.font
        font.pixelSize: 14
    }

    component Field: TextField {
        property string field

        Layout.fillWidth: true
        selectByMouse: true
        text: root.setting[field]
        font.family: App.settings.font
        onTextEdited: {
            root.setting[field] = text
            root.editor.touch()
        }
    }

    // No currentIndex binding, so picking an entry doesn't break it. ComboBox moves
    // to index 0 by itself on completion, which must not count as a pick.
    component Choice: ComboBox {
        property string selected
        property bool ready: false

        signal picked(string value)

        Layout.fillWidth: true
        textRole: "label"
        valueRole: "value"
        font.family: App.settings.font
        Component.onCompleted: {
            currentIndex = indexOfValue(selected)
            ready = true
        }
        onCurrentIndexChanged: {
            if (ready && currentIndex >= 0 && model[currentIndex].value !== selected)
                picked(model[currentIndex].value)
        }
    }

    spacing: 10

    ScrollView {
        id: fieldsView

        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        ScrollBar.vertical.policy: ScrollBar.AlwaysOn

        ColumnLayout {
            // The scroll bar floats above the content and would cover the fields.
            width: fieldsView.availableWidth - fieldsView.ScrollBar.vertical.width - 12
            spacing: 10

            GridLayout {
                Layout.fillWidth: true
                columns: 2
                columnSpacing: 12
                rowSpacing: 10

                FormLabel {
                    text: qsTr("Type")
                }
                Choice {
                    objectName: "editSettingType"
                    model: root.editor.typeChoices
                    selected: root.settingType
                    displayText: currentIndex >= 0 ? currentText : (root.settingType !== "" ? root.settingType : qsTr("No type"))
                    onPicked: value => {
                        root.setting.type = value
                        root.settingType = value
                        selected = value
                        root.editor.touch()
                    }
                }
                FormLabel {
                    text: qsTr("Label")
                }
                Field {
                    objectName: "editSettingLabel"
                    field: "text"
                }
                FormLabel {
                    text: qsTr("Name in code")
                }
                Field {
                    objectName: "editSettingName"
                    field: "name"
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.topMargin: 4
                Layout.bottomMargin: 4
                implicitHeight: 1
                color: Material.dividerColor
            }

            Loader {
                Layout.fillWidth: true
                sourceComponent: {
                    switch (root.settingType) {
                    case "slider":
                        return sliderFields
                    case "bool":
                        return boolFields
                    case "color":
                        return colorFields
                    case "file":
                        return fileFields
                    case "text":
                        return textFields
                    case "list":
                        return listFields
                    case "account":
                        return accountFields
                    }
                    return unknownFields
                }
            }

            Label {
                objectName: "editSettingError"
                Layout.fillWidth: true
                visible: root.error !== ""
                text: root.error
                wrapMode: Text.WordWrap
                color: Material.color(Material.Red)
                font.family: App.settings.font
                font.pixelSize: 13
            }
        }
    }

    Button {
        objectName: "editSettingRemove"
        Layout.alignment: Qt.AlignRight
        flat: true
        text: qsTr("Remove setting")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_delete.svg"
        icon.width: 16
        icon.height: 16
        font.family: App.settings.font
        onClicked: root.editor.removeSetting(root.setting)
    }

    Component {
        id: sliderFields

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            FormLabel {
                text: qsTr("Range")
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Field {
                    objectName: "editSettingFrom"
                    field: "from"
                }
                Label {
                    text: qsTr("to")
                    color: Material.secondaryTextColor
                    font.family: App.settings.font
                    font.pixelSize: 14
                }
                Field {
                    objectName: "editSettingTo"
                    field: "to"
                }
            }
            FormLabel {
                text: qsTr("Step")
            }
            Field {
                objectName: "editSettingStep"
                field: "stepSize"
            }
            FormLabel {
                text: qsTr("Starting value")
            }
            Field {
                objectName: "editSettingValue"
                field: "sliderValue"
            }
        }
    }

    Component {
        id: boolFields

        GridLayout {
            columns: 2
            columnSpacing: 12

            FormLabel {
                text: qsTr("Starts on")
            }
            RowLayout {
                Layout.fillWidth: true

                Switch {
                    objectName: "editSettingValue"
                    checked: root.setting.boolValue
                    onToggled: {
                        root.setting.boolValue = checked
                        root.editor.touch()
                    }
                }
                Item {
                    Layout.fillWidth: true
                }
            }
        }
    }

    Component {
        id: colorFields

        GridLayout {
            columns: 2
            columnSpacing: 12

            FormLabel {
                text: qsTr("Starting color")
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Field {
                    id: colorField

                    objectName: "editSettingValue"
                    field: "colorValue"
                }
                Button {
                    text: qsTr("Pick")
                    font.family: App.settings.font
                    onClicked: {
                        colorDialog.selectedColor = root.setting.colorValue
                        colorDialog.open()
                    }
                }
            }
            ColorDialog {
                id: colorDialog

                title: qsTr("Pick the starting color")
                onAccepted: {
                    root.setting.colorValue = selectedColor.toString()
                    colorField.text = root.setting.colorValue
                    root.editor.touch()
                }
            }
        }
    }

    Component {
        id: fileFields

        GridLayout {
            columns: 2
            columnSpacing: 12

            FormLabel {
                text: qsTr("Starting file")
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8

                Field {
                    id: fileField

                    objectName: "editSettingValue"
                    field: "fileValue"
                }
                Button {
                    text: qsTr("Browse")
                    font.family: App.settings.font
                    onClicked: fileDialog.open()
                }
            }
            FileDialog {
                id: fileDialog

                title: qsTr("Pick a file in the item's folder")
                currentFolder: root.editor.storageUrl
                onAccepted: {
                    // Outside the folder this is empty, and the file would be
                    // missing once the item is moved or uploaded.
                    const relative = App.util.projectRelativePath(root.editor.storageUrl, selectedFile)
                    root.setting.fileValue = relative !== "" ? relative : App.util.toLocal(selectedFile)
                    fileField.text = root.setting.fileValue
                    root.editor.touch()
                }
            }
        }
    }

    Component {
        id: textFields

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            FormLabel {
                text: qsTr("Starting text")
            }
            Field {
                objectName: "editSettingValue"
                field: "textValue"
            }
            FormLabel {
                text: qsTr("Hint when empty")
            }
            Field {
                objectName: "editSettingPlaceholder"
                field: "placeholder"
            }
        }
    }

    Component {
        id: listFields

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.fillWidth: false
                Layout.preferredWidth: root.labelWidth
                spacing: 0

                FormLabel {
                    text: qsTr("Starting entries")
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("One per line")
                    color: Material.secondaryTextColor
                    opacity: 0.7
                    font.family: App.settings.font
                    font.pixelSize: 12
                }
            }
            TextArea {
                objectName: "editSettingValue"
                Layout.fillWidth: true
                Layout.preferredHeight: 84
                text: root.setting.listValue
                font.family: App.settings.font
                onTextChanged: {
                    if (text === root.setting.listValue)
                        return
                    root.setting.listValue = text
                    root.editor.touch()
                }
            }
            FormLabel {
                text: qsTr("Hint when adding")
            }
            Field {
                objectName: "editSettingPlaceholder"
                field: "placeholder"
            }
            FormLabel {
                text: qsTr("Suggestions")
            }
            Choice {
                id: suggestionChoice

                objectName: "editSettingSuggestions"
                selected: root.setting.suggestions
                model: [
                    {
                        "value": "",
                        "label": qsTr("None")
                    },
                    {
                        "value": "timeZones",
                        "label": qsTr("Time zones")
                    },
                    {
                        "value": "homeAssistantEntities",
                        "label": qsTr("Home Assistant entities")
                    }
                ]
                onPicked: value => {
                    root.setting.suggestions = value
                    selected = value
                    root.editor.touch()
                }
            }
            FormLabel {
                visible: suggestionChoice.selected === "homeAssistantEntities"
                text: qsTr("Account setting")
            }
            Field {
                objectName: "editSettingAccountName"
                visible: suggestionChoice.selected === "homeAssistantEntities"
                field: "account"
            }
        }
    }

    Component {
        id: accountFields

        GridLayout {
            columns: 2
            columnSpacing: 12
            rowSpacing: 10

            FormLabel {
                text: qsTr("Service")
            }
            Choice {
                objectName: "editSettingService"
                selected: root.setting.service
                displayText: currentIndex >= 0 ? currentText : root.setting.service
                model: root.editor.serviceChoices
                onPicked: value => {
                    root.setting.service = value
                    selected = value
                    root.editor.touch()
                }
            }
            Item {
                Layout.preferredWidth: root.labelWidth
                Layout.preferredHeight: 1
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("People pick their account on the Configure page.")
                wrapMode: Text.WordWrap
                color: Material.secondaryTextColor
                font.family: App.settings.font
                font.pixelSize: 13
            }
        }
    }

    Component {
        id: unknownFields

        Label {
            text: qsTr("ScreenPlay doesn't know this type. It stays as it is unless you pick another one.")
            wrapMode: Text.WordWrap
            color: Material.secondaryTextColor
            font.family: App.settings.font
            font.pixelSize: 14
        }
    }
}
