// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Dialogs
import QtQml.Models
import ScreenPlay
import ScreenPlayCore as SPCore
import ScreenPlayIntegrations
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

Item {
    id: root

    required property string category
    required property string name
    required property bool isHeadline
    required property var value
    required property int index

    property int selectedMonitorIndex
    property bool timelineActive
    property int timelineIndex
    property string sectionIdentifier
    property var projectSettingsListmodelRef
    // Set for a widget's setting; the wallpaper fields above are unused then.
    property string widgetAppID
    // All of the widget's current settings, for a setting that depends on another one.
    property var widgetProperties: ({})

    readonly property string valueType: !isHeadline && value && typeof value === "object" && value["type"] ? value["type"] : ""
    // Text and list settings need the whole width, so their label goes on top.
    readonly property bool stacked: valueType === "text" || valueType === "list"
    // The account picked in the setting named by "account", whose server a
    // list setting asks for suggestions.
    readonly property string accountId: {
        const setting = valueType === "list" && value["account"] ? widgetProperties?.[category]?.[value["account"]] : undefined
        return setting && setting.value ? setting.value : ""
    }

    focus: true
    height: isHeadline ? 50 : stacked ? txtDescription.implicitHeight + 6 + control.height : 30

    Text {
        id: txtDescription

        text: root.name
        width: root.stacked ? root.width : root.widgetAppID !== "" ? root.width * 0.6 : root.width * 0.4
        elide: Text.ElideRight
        font.pointSize: root.isHeadline ? (root.widgetAppID !== "" ? 13 : 18) : (root.widgetAppID !== "" ? 11 : 12)
        font.family: App.settings.font
        font.weight: Font.Normal
        color: root.isHeadline ? Qt.darker(Material.foreground) : Material.foreground

        anchors {
            left: parent.left
            leftMargin: root.isHeadline || root.widgetAppID !== "" || root.stacked ? 0 : 25
            top: root.stacked ? parent.top : undefined
            verticalCenter: root.stacked ? undefined : parent.verticalCenter
        }
    }

    Item {
        id: control

        height: root.stacked ? (loader.item ? loader.item.implicitHeight : 0) : parent.height
        visible: !root.isHeadline
        Component.onCompleted: {
            if (root.isHeadline)
                return
            if (!root.value || typeof root.value !== "object") {
                console.warn(LoggingCategories.monitorProjectSettings, "Invalid value object for:", root.name)
                return
            }

            const valueType = root.value["type"]
            if (!valueType) {
                console.warn(LoggingCategories.monitorProjectSettings, "Missing type for:", root.name)
                return
            }

            console.log(LoggingCategories.monitorProjectSettings, "MonitorsProjectSettingItem:", valueType)

            switch (valueType) {
            case "slider":
                loader.sourceComponent = compSlider
                break
            case "bool":
                loader.sourceComponent = compCheckbox
                break
            case "color":
                loader.sourceComponent = compColorpicker
                break
            case "file":
                loader.sourceComponent = compFilepicker
                break
            case "account":
                loader.sourceComponent = compAccount
                break
            case "text":
                loader.sourceComponent = compText
                break
            case "list":
                loader.sourceComponent = compList
                break
            default:
                console.error(LoggingCategories.monitorProjectSettings, root.name, " has an invalid type:", valueType)
                break
            }
            if (root.value["text"])
                txtDescription.text = root.value["text"]
        }

        anchors {
            left: root.stacked ? parent.left : txtDescription.right
            leftMargin: root.stacked ? 0 : 20
            top: root.stacked ? txtDescription.bottom : undefined
            topMargin: 6
            right: parent.right
        }

        Loader {
            id: loader

            anchors.fill: parent
            anchors.rightMargin: 10

            onLoaded: {
                if (!root.value || typeof root.value !== "object")
                    return
                const valueType = root.value["type"]
                const loadedItem = item

                switch (valueType) {
                case "slider":
                    loadedItem.from = root.value["from"] !== undefined ? root.value["from"] : 0
                    loadedItem.to = root.value["to"] !== undefined ? root.value["to"] : 100
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : 0
                    loadedItem.stepSize = root.value["stepSize"] !== undefined ? root.value["stepSize"] : 1
                    loadedItem.settingName = root.name
                    loadedItem.loaded = true
                    break
                case "bool":
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : false
                    loadedItem.settingName = root.name
                    break
                case "color":
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : "#ffffff"
                    break
                case "file":
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : ""
                    break
                case "account":
                    loadedItem.service = root.value["service"] !== undefined ? root.value["service"] : ""
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : ""
                    loadedItem.settingName = root.name
                    break
                case "text":
                    loadedItem.value = root.value["value"] !== undefined ? root.value["value"] : ""
                    loadedItem.placeholder = root.value["placeholder"] !== undefined ? root.value["placeholder"] : ""
                    loadedItem.settingName = root.name
                    break
                case "list":
                    loadedItem.value = Array.isArray(root.value["value"]) ? root.value["value"] : []
                    loadedItem.placeholder = root.value["placeholder"] !== undefined ? root.value["placeholder"] : ""
                    loadedItem.source = root.value["suggestions"] !== undefined ? root.value["suggestions"] : ""
                    loadedItem.accountId = Qt.binding(() => root.accountId)
                    loadedItem.settingName = root.name
                    break
                }
            }

            Connections {
                function onSave(obj) {
                    console.log(LoggingCategories.monitorProjectSettings, "on save value:", root.index, root.name, root.category, obj.value)
                    if (root.widgetAppID !== "") {
                        if (!App.screenPlayManager.setWidgetValue(root.widgetAppID, root.name, obj.value, root.category))
                            InstantPopup.openErrorPopup(root, qsTr("Could not change %1").arg(root.name))
                        return
                    }
                    root.projectSettingsListmodelRef.setValueAtIndex(root.index, root.name, root.category, obj.value)

                    const monitorIndex = root.selectedMonitorIndex
                    const timelineIndex = root.timelineIndex
                    const sectionIdentifier = root.sectionIdentifier
                    const key = root.name
                    const value = obj.value

                    App.screenPlayManager.setValueAtMonitorTimelineIndex(monitorIndex, timelineIndex, sectionIdentifier, key, value, root.category).then(result => {
                        settingValue = false
                        if (!result.success) {
                            InstantPopup.openErrorPopup(root, result.message)
                        }
                    })
                }

                target: loader.item
            }
        }

        Component {
            id: compCheckbox

            Item {
                id: root

                property bool value
                property string settingName

                signal save(var value)

                anchors.fill: parent

                CheckBox {
                    id: checkbox

                    objectName: "settingCheckbox_" + root.settingName
                    checkable: true
                    checked: root.value
                    onToggled: {
                        let obj = {
                            "value": checkbox.checked,
                            "type": "checkBox"
                        }
                        root.save(obj)
                    }

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                }
            }
        }

        // An account from Settings ▸ Accounts. Empty means "the only one there
        // is", so with a single account there is nothing to pick.
        Component {
            id: compAccount

            Item {
                id: root

                property string value
                property string service
                property string settingName
                readonly property var accounts: AccountStore.accounts.filter(account => account.service === root.service)
                readonly property int selected: accounts.findIndex(account => account.id === root.value)
                // A removed account is not replaced on its own, so the widget
                // then needs a pick even with a single account left.
                readonly property bool onlyAccount: accounts.length === 1 && (value === "" || selected === 0)

                signal save(var value)

                anchors.fill: parent

                Text {
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.onlyAccount
                    text: root.onlyAccount ? root.accounts[0].name : ""
                    color: Material.secondaryTextColor
                    elide: Text.ElideLeft
                    width: Math.min(implicitWidth, parent.width)
                    font.family: App.settings.font
                }
                Button {
                    objectName: "settingAccountAdd_" + root.settingName
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    visible: root.accounts.length === 0
                    flat: true
                    text: qsTr("Add account")
                    font.family: App.settings.font
                    onClicked: App.uiAppStateSignals.setNavigation("Settings")
                }
                ComboBox {
                    objectName: "settingAccount_" + root.settingName
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.min(220, parent.width)
                    visible: root.accounts.length > 0 && !root.onlyAccount
                    model: root.accounts.map(account => account.name)
                    currentIndex: root.selected
                    displayText: currentIndex < 0 ? qsTr("Choose an account") : currentText
                    font.family: App.settings.font
                    onActivated: index => {
                        root.value = root.accounts[index].id
                        root.save({
                            "value": root.value,
                            "type": "account"
                        })
                    }
                }
            }
        }

        Component {
            id: compText

            Item {
                id: root

                property string value
                property string placeholder
                property string settingName

                signal save(var value)

                implicitHeight: textField.implicitHeight

                TextField {
                    id: textField

                    objectName: "settingText_" + root.settingName
                    width: parent.width
                    text: root.value
                    placeholderText: root.placeholder
                    font.family: App.settings.font
                    onEditingFinished: {
                        const text = textField.text.trim()
                        if (text === root.value)
                            return
                        root.value = text
                        root.save({
                            "value": text,
                            "type": "text"
                        })
                    }
                }
            }
        }

        // A field to add an entry, with matches from the suggestions source
        // below it, then the entries with a remove button each.
        Component {
            id: compList

            Item {
                id: root

                property var value: []
                property string placeholder
                property string settingName
                // "timeZones", "homeAssistantEntities" or "" for none.
                property string source
                property string accountId
                // Time zones only come from the list. An entity id can be typed
                // out in full before the server reports it.
                readonly property bool strict: source === "timeZones"
                readonly property var typedPattern: source === "homeAssistantEntities" ? /^[a-z_]+\.[a-z0-9_]+$/ : null
                readonly property var suggestions: {
                    if (source === "timeZones")
                        return SPCore.TimeZones.ids.map(id => ({
                                    "value": id,
                                    "name": id,
                                    "label": id
                                }))
                    if (source === "homeAssistantEntities" && server.object)
                        return server.object.availableEntities.map(entity => ({
                                    "value": entity.entityId,
                                    "name": entity.name,
                                    "label": entity.name + " · " + (entity.domain === "area" ? qsTr("Area") : entity.entityId)
                                }))
                    return []
                }
                // Follows only what the user types. Picking a match first puts
                // its label into the field, which must not filter the matches
                // away before onActivated reads the picked one.
                property var matches: []

                signal save(var value)

                implicitHeight: column.implicitHeight
                onSuggestionsChanged: updateMatches()

                function updateMatches() {
                    const query = input.text.trim().toLowerCase()
                    root.matches = query === "" ? [] : root.suggestions.filter(entry => !root.value.includes(entry.value) && (entry.value.toLowerCase().includes(query) || entry.name.toLowerCase().includes(query))).slice(0, 8)
                }

                function add(entry) {
                    const text = entry.trim()
                    if (text === "" || root.value.includes(text))
                        return
                    const suggested = root.suggestions.some(suggestion => suggestion.value === text)
                    if (!suggested && (root.strict || (root.typedPattern && !root.typedPattern.test(text))))
                        return
                    root.setValue(root.value.concat([text]))
                    input.text = ""
                    root.matches = []
                }

                function setValue(entries) {
                    root.value = entries
                    root.save({
                        "value": entries,
                        "type": "list"
                    })
                }

                function label(entry) {
                    const suggestion = root.suggestions.find(other => other.value === entry)
                    return suggestion && suggestion.name !== entry ? suggestion.name + " · " + entry : entry
                }

                // Only while this setting is shown, so the manager holds no
                // server connection otherwise.
                Instantiator {
                    id: server

                    active: root.source === "homeAssistantEntities"

                    HomeAssistant {
                        accountId: root.accountId
                    }
                }

                Column {
                    id: column

                    width: parent.width

                    SearchField {
                        id: input

                        objectName: "settingListInput_" + root.settingName
                        width: column.width
                        placeholderText: root.placeholder
                        font.family: App.settings.font
                        live: true
                        suggestionModel: root.matches
                        textRole: "label"
                        delegate: ItemDelegate {
                            required property var modelData
                            required property int index

                            objectName: "settingListMatch_" + root.settingName + "_" + index
                            width: ListView.view ? ListView.view.width : implicitWidth
                            text: modelData.label
                            highlighted: input.highlightedIndex === index
                            font.family: App.settings.font
                        }
                        onTextEdited: root.updateMatches()
                        onActivated: index => root.add(root.matches[index].value)
                        // Enter on a highlighted match is handled by onActivated.
                        onAccepted: {
                            if (input.highlightedIndex >= 0)
                                return
                            const query = input.text.trim().toLowerCase()
                            const exact = root.suggestions.find(entry => entry.value.toLowerCase() === query)
                            if (exact)
                                root.add(exact.value)
                            else if (root.matches.length > 0)
                                root.add(root.matches[0].value)
                            else
                                root.add(input.text)
                        }
                    }

                    Repeater {
                        model: root.value

                        delegate: RowLayout {
                            id: entryRow

                            required property string modelData
                            required property int index

                            width: column.width

                            Text {
                                Layout.fillWidth: true
                                text: root.label(entryRow.modelData)
                                elide: Text.ElideRight
                                color: Material.foreground
                                font.family: App.settings.font
                            }
                            ToolButton {
                                objectName: "settingListRemove_" + root.settingName + "_" + entryRow.index
                                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_close.svg"
                                icon.width: 12
                                icon.height: 12
                                onClicked: root.setValue(root.value.filter((entry, i) => i !== entryRow.index))
                            }
                        }
                    }
                }
            }
        }

        Component {
            id: compColorpicker

            Item {
                id: root

                property color value

                signal save(var value)

                anchors.fill: parent

                Button {
                    id: btnSetColor

                    text: qsTr("Set color")
                    onClicked: colorDialog.open()

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                }

                Rectangle {
                    id: rctPreviewColor

                    radius: 3
                    color: root.value
                    border.width: 1
                    border.color: "gray"
                    width: parent.height
                    height: parent.height

                    anchors {
                        right: btnSetColor.left
                        rightMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                }

                ColorDialog {
                    id: colorDialog

                    title: qsTr("Please choose a color")
                    onAccepted: {
                        rctPreviewColor.color = colorDialog.selectedColor
                        let obj = {
                            "value": colorDialog.selectedColor.toString(),
                            "type": "color"
                        }
                        root.save(obj)
                    }
                }
            }
        }

        Component {
            id: compFilepicker

            Item {
                id: root

                property string value

                signal save(var value)

                anchors.fill: parent

                Button {
                    id: btnSelectFile

                    text: qsTr("Select file")
                    onClicked: fileDialog.open()

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                }

                Text {
                    id: txtFilePath

                    text: root.value || qsTr("No file selected")
                    color: Material.foreground
                    elide: Text.ElideMiddle
                    font.family: App.settings.font

                    anchors {
                        left: parent.left
                        right: btnSelectFile.left
                        rightMargin: 20
                        verticalCenter: parent.verticalCenter
                    }
                }

                FileDialog {
                    id: fileDialog

                    title: qsTr("Please choose a file")
                    onAccepted: {
                        txtFilePath.text = fileDialog.selectedFile
                        let obj = {
                            "value": fileDialog.selectedFile,
                            "type": "file"
                        }
                        root.save(obj)
                    }
                }
            }
        }

        Component {
            id: compSlider

            Item {
                id: root

                property real from
                property real to
                property real value
                property real stepSize: 1
                property string settingName
                // from, to and value are set one by one on load, which makes the
                // slider clamp to values in between; none of those may be saved.
                property bool loaded: false
                readonly property int decimals: {
                    const step = String(root.stepSize)
                    return step.includes(".") ? step.length - step.indexOf(".") - 1 : 0
                }

                function format(value: real): string {
                    return value.toFixed(root.decimals)
                }

                signal save(var value)

                anchors.fill: parent

                Slider {
                    id: slider
                    objectName: "settingSlider_" + root.settingName

                    from: root.from
                    to: root.to
                    stepSize: root.stepSize
                    live: false
                    value: root.value

                    // With live off, value only changes on release; the label
                    // follows the handle meanwhile.
                    onMoved: {
                        const raw = root.from + slider.position * (root.to - root.from)
                        const snapped = root.stepSize > 0 ? root.from + Math.round((raw - root.from) / root.stepSize) * root.stepSize : raw
                        txtSliderValue.text = root.format(snapped)
                    }

                    onValueChanged: {
                        const value = parseFloat(root.format(slider.value))
                        if (!root.loaded)
                            return
                        txtSliderValue.text = root.format(value)
                        if (value === parseFloat(root.format(root.value)))
                            return
                        root.value = value
                        let obj = {
                            "from": root.from,
                            "to": root.to,
                            "value": value,
                            "type": "slider",
                            "stepSize": root.stepSize
                        }
                        root.save(obj)
                    }

                    anchors {
                        verticalCenter: parent.verticalCenter
                        right: txtSliderValue.left
                        rightMargin: 20
                        left: parent.left
                        leftMargin: 20
                    }
                }

                Text {
                    id: txtSliderValue
                    text: root.format(root.value)
                    color: Material.foreground
                    horizontalAlignment: Text.AlignRight
                    font.family: App.settings.font

                    anchors {
                        right: parent.right
                        verticalCenter: parent.verticalCenter
                    }
                }
            }
        }
    }
}
