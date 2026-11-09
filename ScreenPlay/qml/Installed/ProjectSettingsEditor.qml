// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay

// Edits the "properties" object of a project.json. See projectfile.md in the
// docs for the types and their fields.
ColumnLayout {
    id: root

    property url storageUrl
    // Shown above the list, for content that can't use its settings yet.
    property string notice

    // Numeric fields stay text until saved, so a half-typed "-" or "0." survives
    // and can be reported instead of being rounded away.
    property var groups: []
    property var errors: ({})
    property bool dirty: false
    // Groups and settings are plain JS objects edited in place, which QML can't
    // see. Bindings that read them depend on this as well.
    property int revision: 0
    readonly property bool valid: Object.keys(errors).length === 0
    // One of these is set: the inspector edits what is selected.
    property var selectedSetting: null
    property var selectedGroup: null

    property var skippedEntries: ({})
    property int lastUid: 0

    readonly property var typeChoices: [
        {
            "value": "slider",
            "label": qsTr("Slider")
        },
        {
            "value": "bool",
            "label": qsTr("Switch")
        },
        {
            "value": "color",
            "label": qsTr("Color")
        },
        {
            "value": "file",
            "label": qsTr("File")
        },
        {
            "value": "text",
            "label": qsTr("Text")
        },
        {
            "value": "list",
            "label": qsTr("List")
        },
        {
            "value": "account",
            "label": qsTr("Account")
        }
    ]
    readonly property var serviceChoices: [
        {
            "value": "twitch",
            "label": qsTr("Twitch")
        },
        {
            "value": "homeassistant",
            "label": qsTr("Home Assistant")
        },
        {
            "value": "bambulab",
            "label": qsTr("Bambu Lab")
        },
        {
            "value": "fritzbox",
            "label": qsTr("FRITZ!Box")
        }
    ]
    readonly property var managedFields: ["type", "text", "value", "from", "to", "stepSize", "placeholder", "suggestions", "account", "service"]

    function isObject(value) {
        return value !== null && typeof value === "object" && !Array.isArray(value)
    }

    function serviceLabel(service) {
        const choice = serviceChoices.find(entry => entry.value === service)
        return choice ? choice.label : service
    }

    function select(setting) {
        root.selectedGroup = null
        root.selectedSetting = setting
    }

    function selectGroup(group) {
        root.selectedSetting = null
        root.selectedGroup = group
    }

    function selectFirstError() {
        for (const group of root.groups) {
            if (root.errors[group.uid] !== undefined)
                return selectGroup(group)
            const setting = group.settings.find(entry => root.errors[entry.uid] !== undefined)
            if (setting)
                return select(setting)
        }
    }

    function isKnownType(type) {
        return typeChoices.some(choice => choice.value === type)
    }

    function nextUid() {
        root.lastUid += 1
        return root.lastUid
    }

    function makeSetting(name, raw) {
        const valueFor = (type, fallback) => raw.type === type && raw.value !== undefined ? raw.value : fallback
        const list = valueFor("list", [])
        return {
            "uid": nextUid(),
            "name": name,
            "raw": raw,
            "type": raw.type !== undefined ? String(raw.type) : "",
            "text": raw.text !== undefined ? String(raw.text) : "",
            "from": String(raw.from !== undefined ? raw.from : 0),
            "to": String(raw.to !== undefined ? raw.to : 100),
            "stepSize": String(raw.stepSize !== undefined ? raw.stepSize : 1),
            "sliderValue": String(valueFor("slider", 0)),
            "boolValue": valueFor("bool", false) === true,
            "colorValue": String(valueFor("color", "#ffffff")),
            "fileValue": String(valueFor("file", "")),
            "textValue": String(valueFor("text", "")),
            "listValue": Array.isArray(list) ? list.join("\n") : "",
            "accountValue": String(valueFor("account", "")),
            "placeholder": raw.placeholder !== undefined ? String(raw.placeholder) : "",
            "suggestions": raw.suggestions !== undefined ? String(raw.suggestions) : "",
            "account": raw.account !== undefined ? String(raw.account) : "",
            "service": raw.service !== undefined ? String(raw.service) : "twitch"
        }
    }

    function load(properties) {
        // Through JSON, so the rest of this file only sees plain JS objects and
        // arrays instead of wrapped QVariant ones.
        const source = JSON.parse(JSON.stringify(properties !== undefined ? properties : {}))
        const next = []
        const skipped = {}
        for (const groupName of Object.keys(source)) {
            if (!isObject(source[groupName])) {
                skipped[groupName] = source[groupName]
                continue
            }
            const group = {
                "uid": nextUid(),
                "name": groupName,
                "settings": [],
                "skipped": {}
            }
            for (const name of Object.keys(source[groupName])) {
                const entry = source[groupName][name]
                if (isObject(entry))
                    group.settings.push(makeSetting(name, entry))
                else
                    group.skipped[name] = entry
            }
            next.push(group)
        }
        root.skippedEntries = skipped
        root.groups = next
        root.dirty = false
        validate()
        select(next.length > 0 && next[0].settings.length > 0 ? next[0].settings[0] : null)
    }

    function settingNames() {
        return root.groups.reduce((names, group) => names.concat(group.settings.map(setting => setting.name)), [])
    }

    function uniqueName(prefix, taken, separator) {
        if (!taken.includes(prefix))
            return prefix
        let number = 2
        while (taken.includes(prefix + separator + number))
            number += 1
        return prefix + separator + number
    }

    function addGroup() {
        const name = uniqueName(qsTr("Settings group"), root.groups.map(group => group.name), " ")
        const group = {
            "uid": nextUid(),
            "name": name,
            "settings": [],
            "skipped": {}
        }
        root.groups = root.groups.concat([group])
        addSetting(group)
    }

    function removeGroup(group) {
        root.groups = root.groups.filter(other => other !== group)
        select(null)
        touch()
    }

    function addSetting(group) {
        const setting = makeSetting(uniqueName("setting", settingNames(), ""), {
            "type": "slider"
        })
        group.settings.push(setting)
        root.groups = root.groups.slice()
        select(setting)
        touch()
    }

    function removeSetting(setting) {
        const group = root.groups.find(other => other.settings.includes(setting))
        group.settings = group.settings.filter(other => other !== setting)
        root.groups = root.groups.slice()
        select(null)
        touch()
    }

    function touch() {
        root.dirty = true
        validate()
    }

    // Accepts a comma as well, since many keyboard layouts type one for decimals.
    function parseNumber(text) {
        const normalized = String(text).trim().replace(",", ".")
        return /^[+-]?(\d+(\.\d*)?|\.\d+)$/.test(normalized) ? Number(normalized) : NaN
    }

    function settingError(setting, group, takenNames) {
        if (setting.name === "")
            return qsTr("Needs a name.")
        if (!/^[a-z_][A-Za-z0-9_]*$/.test(setting.name))
            return qsTr("The name becomes a QML property: start with a lowercase letter, then only letters, digits or _.")
        if (takenNames.filter(name => name === setting.name).length > 1)
            return qsTr("Another setting already has this name. Names must be unique, even across groups.")

        switch (setting.type) {
        case "slider":
            const from = parseNumber(setting.from)
            const to = parseNumber(setting.to)
            const step = parseNumber(setting.stepSize)
            const value = parseNumber(setting.sliderValue)
            if ([from, to, step, value].some(Number.isNaN))
                return qsTr("From, to, step and value must be numbers.")
            if (from >= to)
                return qsTr("From must be lower than to.")
            if (step <= 0)
                return qsTr("Step must be above 0.")
            if (value < from || value > to)
                return qsTr("Value must be between from and to.")
            return ""
        case "color":
            return /^#([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(setting.colorValue.trim()) ? "" : qsTr("Enter a color like #ff9800.")
        case "file":
            return /^([\\/]|[A-Za-z]:)|(^|[\\/])\.\.([\\/]|$)/.test(setting.fileValue.trim()) ? qsTr("The file must be inside the item's folder.") : ""
        case "list":
            if (setting.suggestions !== "homeAssistantEntities")
                return ""
            return group.settings.some(other => other.type === "account" && other.name === setting.account.trim()) ? "" : qsTr("Enter the name of an account setting in this group.")
        }
        return ""
    }

    function validate() {
        const found = {}
        const takenNames = settingNames()
        const groupNames = root.groups.map(group => group.name.trim())
        for (const group of root.groups) {
            const name = group.name.trim()
            if (name === "")
                found[group.uid] = qsTr("Needs a name.")
            else if (groupNames.filter(other => other === name).length > 1)
                found[group.uid] = qsTr("Another settings group already has this name.")
            for (const setting of group.settings) {
                const error = settingError(setting, group, takenNames)
                if (error !== "")
                    found[setting.uid] = error
            }
        }
        root.errors = found
        root.revision += 1
    }

    function settingJson(setting) {
        if (!isKnownType(setting.type))
            return setting.raw

        const json = {}
        for (const key of Object.keys(setting.raw)) {
            if (!managedFields.includes(key))
                json[key] = setting.raw[key]
        }
        json.type = setting.type
        if (setting.text.trim() !== "")
            json.text = setting.text.trim()

        switch (setting.type) {
        case "slider":
            json.from = parseNumber(setting.from)
            json.to = parseNumber(setting.to)
            json.stepSize = parseNumber(setting.stepSize)
            json.value = parseNumber(setting.sliderValue)
            break
        case "bool":
            json.value = setting.boolValue
            break
        case "color":
            json.value = setting.colorValue.trim()
            break
        case "file":
            json.value = setting.fileValue.trim()
            break
        case "text":
            json.value = setting.textValue
            if (setting.placeholder !== "")
                json.placeholder = setting.placeholder
            break
        case "list":
            json.value = setting.listValue.split("\n").map(entry => entry.trim()).filter(entry => entry !== "")
            if (setting.placeholder !== "")
                json.placeholder = setting.placeholder
            if (setting.suggestions !== "")
                json.suggestions = setting.suggestions
            if (setting.suggestions === "homeAssistantEntities")
                json.account = setting.account.trim()
            break
        case "account":
            json.service = setting.service
            json.value = setting.accountValue
            break
        }
        return json
    }

    function toProperties() {
        const properties = Object.assign({}, root.skippedEntries)
        for (const group of root.groups) {
            const settings = Object.assign({}, group.skipped)
            for (const setting of group.settings)
                settings[setting.name] = settingJson(setting)
            if (Object.keys(settings).length > 0)
                properties[group.name.trim()] = settings
        }
        return properties
    }

    spacing: 12

    Label {
        Layout.fillWidth: true
        visible: root.notice !== ""
        text: root.notice
        wrapMode: Text.WordWrap
        color: Material.color(Material.Orange)
        font.family: App.settings.font
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        spacing: 20

        Pane {
            Layout.preferredWidth: 340
            Layout.fillHeight: true
            padding: 0
            // Keeps the square group header off the rounded corners.
            topPadding: 8
            background: SettingsCardBackground {}

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Label {
                    objectName: "editSettingsEmpty"
                    Layout.fillWidth: true
                    Layout.margins: 16
                    visible: root.groups.length === 0
                    text: qsTr("This item offers no settings yet. Add one to let people change how it looks or behaves.")
                    wrapMode: Text.WordWrap
                    color: Material.secondaryTextColor
                    font.family: App.settings.font
                    font.pixelSize: 14
                }

                ScrollView {
                    id: scrollView

                    objectName: "editSettingsList"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    contentWidth: availableWidth
                    ScrollBar.vertical.objectName: "editSettingsScrollBar"
                    ScrollBar.vertical.policy: ScrollBar.AlwaysOn

                    ColumnLayout {
                        // The scroll bar floats above the content and would cover the add buttons.
                        width: scrollView.availableWidth - scrollView.ScrollBar.vertical.width
                        spacing: 0

                        Repeater {
                            model: root.groups

                            delegate: ColumnLayout {
                                id: groupDelegate

                                required property int index
                                // Not modelData: that is a copy for a JS array model,
                                // and edits must reach the object that gets saved.
                                readonly property var group: root.groups[index]

                                Layout.fillWidth: true
                                spacing: 0

                                Item {
                                    readonly property string groupName: root.revision >= 0 ? groupDelegate.group.name : ""

                                    Layout.fillWidth: true
                                    Layout.topMargin: groupDelegate.index === 0 ? 0 : 16
                                    implicitHeight: 40

                                    MouseArea {
                                        objectName: "editSettingGroup_" + groupDelegate.index
                                        anchors.fill: parent
                                        onClicked: root.selectGroup(groupDelegate.group)
                                    }
                                    Rectangle {
                                        anchors.fill: parent
                                        color: root.selectedGroup === groupDelegate.group ? Qt.alpha(Material.accent, 0.16) : Qt.alpha(Material.foreground, 0.08)
                                    }
                                    RowLayout {
                                        anchors {
                                            fill: parent
                                            leftMargin: 16
                                            rightMargin: 4
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: parent.parent.groupName !== "" ? parent.parent.groupName : qsTr("Unnamed settings group")
                                            elide: Text.ElideRight
                                            color: root.errors[groupDelegate.group.uid] !== undefined ? Material.color(Material.Red) : Material.foreground
                                            verticalAlignment: Text.AlignVCenter
                                            font.family: App.settings.font
                                            font.pixelSize: 14
                                            font.weight: Font.DemiBold
                                        }
                                        ToolButton {
                                            id: addSettingButton
                                            objectName: "editSettingAdd_" + groupDelegate.index

                                            Layout.preferredWidth: 28
                                            Layout.preferredHeight: 28
                                            padding: 0
                                            topInset: 0
                                            bottomInset: 0
                                            leftInset: 0
                                            rightInset: 0
                                            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
                                            icon.width: 14
                                            icon.height: 14
                                            background: Rectangle {
                                                radius: width / 2
                                                color: addSettingButton.down ? Qt.alpha(Material.foreground, 0.24) : addSettingButton.hovered ? Qt.alpha(Material.foreground, 0.14) : "transparent"
                                            }
                                            ToolTip.delay: 500
                                            ToolTip.visible: hovered
                                            ToolTip.text: qsTr("Add a setting to this group")
                                            onClicked: root.addSetting(groupDelegate.group)
                                        }
                                    }
                                }

                                Repeater {
                                    model: groupDelegate.group.settings

                                    delegate: ProjectSettingRow {
                                        required property int index

                                        Layout.fillWidth: true
                                        editor: root
                                        setting: groupDelegate.group.settings[index]
                                        indexSuffix: groupDelegate.index + "_" + index
                                    }
                                }
                            }
                        }
                    }
                }

                Button {
                    objectName: "editSettingGroupAdd"
                    Layout.topMargin: 4
                    Layout.bottomMargin: 4
                    Layout.leftMargin: 4
                    leftPadding: 12
                    flat: true
                    text: qsTr("Add settings group")
                    icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
                    icon.width: 14
                    icon.height: 14
                    font.family: App.settings.font
                    onClicked: root.addGroup()
                }
            }
        }

        Pane {
            Layout.fillWidth: true
            Layout.fillHeight: true
            padding: 20
            background: SettingsCardBackground {}

            ColumnLayout {
                anchors.fill: parent
                // Through a Repeater, so each selection gets a fresh inspector.
                Repeater {
                    model: root.selectedSetting ? [root.selectedSetting.uid] : []

                    delegate: ProjectSettingInspector {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        editor: root
                        setting: root.selectedSetting
                    }
                }

                Repeater {
                    model: root.selectedGroup ? [root.selectedGroup.uid] : []

                    delegate: ColumnLayout {
                        id: groupInspector

                        readonly property var group: root.selectedGroup

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 10

                        RowLayout {
                            spacing: 12

                            Label {
                                Layout.preferredWidth: 120
                                text: qsTr("Name")
                                color: Material.secondaryTextColor
                                font.family: App.settings.font
                                font.pixelSize: 14
                            }
                            TextField {
                                objectName: "editSettingGroupName"
                                Layout.fillWidth: true
                                selectByMouse: true
                                text: groupInspector.group.name
                                font.family: App.settings.font
                                onTextEdited: {
                                    groupInspector.group.name = text
                                    root.touch()
                                }
                            }
                        }
                        Label {
                            readonly property string error: root.errors[groupInspector.group.uid] !== undefined ? root.errors[groupInspector.group.uid] : ""

                            Layout.fillWidth: true
                            visible: error !== ""
                            text: error
                            wrapMode: Text.WordWrap
                            color: Material.color(Material.Red)
                            font.family: App.settings.font
                            font.pixelSize: 13
                        }
                        Item {
                            Layout.fillHeight: true
                        }
                        Button {
                            objectName: "editSettingGroupRemove"
                            Layout.alignment: Qt.AlignRight
                            flat: true
                            text: qsTr("Remove settings group")
                            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_delete.svg"
                            icon.width: 16
                            icon.height: 16
                            font.family: App.settings.font
                            onClicked: root.removeGroup(groupInspector.group)
                        }
                    }
                }

                Label {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !root.selectedSetting && !root.selectedGroup
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    wrapMode: Text.WordWrap
                    text: root.groups.length > 0 ? qsTr("Pick a setting to edit it.") : qsTr("Add a settings group to get started.")
                    color: Material.secondaryTextColor
                    font.family: App.settings.font
                    font.pixelSize: 14
                }
            }
        }
    }
}
