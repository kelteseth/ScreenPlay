// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// Shows and switches the Home Assistant entities on your list. Lights,
// switches and the like get a toggle, scenes and scripts a run button, and
// sensors show their value.
Item {
    id: root
    objectName: "homeAssistant"

    readonly property color brand: "#18bcf2"
    readonly property bool connected: homeAssistant.connectionState === HomeAssistant.ConnectionState.Connected
    // A rejected token or a logout leaves the connection closed for good;
    // anything else is retried, so the list stays up while reconnecting.
    readonly property bool needsSetup: homeAssistant.serverUrl === "" || homeAssistant.connectionState === HomeAssistant.ConnectionState.Disconnected
    readonly property list<string> entities: settings.entities.split(",").filter(id => id !== "")
    readonly property string filter: input.text.trim().toLowerCase()
    readonly property var suggestions: filter === "" ? [] : homeAssistant.availableEntities.filter(entity => !entities.includes(entity.entityId) && (entity.entityId.includes(filter) || entity.name.toLowerCase().includes(filter))).slice(0, 20)
    readonly property var rows: filter === "" ? entities.map(entityId => homeAssistant.states.find(state => state.entityId === entityId) ?? {
            entityId: entityId,
            name: entityId,
            domain: entityId.split(".")[0],
            state: "",
            unit: ""
        }) : suggestions

    readonly property real pad: 16
    readonly property real headerHeight: 20
    readonly property real rowHeight: 40
    readonly property int maxRows: 8
    readonly property real footerHeight: 72

    // Design size this widget was laid out for. Every hard-coded dimension is
    // multiplied by scaleFactor so the widget stays proportional when the user
    // resizes it. The height follows the entity list, which scrolls after
    // maxRows.
    readonly property real designWidth: 360
    readonly property real designHeight: {
        if (needsSetup)
            return 300
        return 2 * pad + headerHeight + 8 + Math.max(1, Math.min(entities.length, maxRows)) * rowHeight + 8 + footerHeight
    }
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    function addEntity(entityId) {
        if (entityId === "" || root.entities.includes(entityId))
            return false
        settings.entities = root.entities.concat([entityId]).join(",")
        return true
    }

    function removeEntity(entityId) {
        settings.entities = root.entities.filter(other => other !== entityId).join(",")
    }

    function isToggle(domain) {
        return ["area", "light", "switch", "fan", "input_boolean", "automation", "siren", "humidifier", "cover", "lock", "media_player"].includes(domain)
    }

    function isAction(domain) {
        return ["scene", "script", "button", "input_button"].includes(domain)
    }

    function isOn(state) {
        return ["on", "open", "opening", "locked", "playing", "paused", "idle"].includes(state)
    }

    function stateText(row) {
        if (row.state === "")
            return "…"
        if (row.domain === "area" && row.state !== "unavailable")
            return row.onCount > 0 ? qsTr("%1 of %2 on").arg(row.onCount).arg(row.memberCount) : qsTr("Off")
        const number = Number(row.state)
        let text = row.state
        if (row.state !== "" && isFinite(number) && !Number.isInteger(number))
            text = Math.abs(number) >= 100 ? number.toFixed(0) : number.toFixed(1)
        else if (row.unit === "")
            text = (text.charAt(0).toUpperCase() + text.slice(1)).replace(/_/g, " ")
        return row.unit === "" ? text : text + " " + row.unit
    }

    Settings {
        id: settings
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/widget_home_assistant.ini"
        // Comma separated: QSettings reads a one-entry list back as a plain
        // string.
        property string entities: ""
    }

    HomeAssistant {
        id: homeAssistant
        objectName: "homeAssistantSource"
        entities: root.entities
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(8)
        anchors.topMargin: root.px(root.pad)
        anchors.bottomMargin: root.px(root.pad)
        spacing: root.px(8)

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(root.headerHeight)
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            spacing: root.px(8)

            Rectangle {
                Layout.preferredWidth: root.px(8)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.connected ? root.brand : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "homeAssistantHeader"
                Layout.fillWidth: true
                text: root.connected || root.needsSetup ? qsTr("Home Assistant") : qsTr("Home Assistant · connecting…")
                elide: Text.ElideRight
                color: Material.foreground
                opacity: 0.6
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
            ToolButton {
                objectName: "homeAssistantLogout"
                Layout.preferredHeight: root.px(24)
                visible: !root.needsSetup
                padding: 0
                text: qsTr("Log out")
                font.pixelSize: root.fontPx(11)
                opacity: hovered ? 1 : 0.55
                onClicked: homeAssistant.logout()
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            visible: root.needsSetup
            spacing: root.px(8)

            Item {
                Layout.fillHeight: true
            }
            Text {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: qsTr("Connect to your Home Assistant server. Create a long-lived access token on your Home Assistant profile page, under Security.")
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
            }
            TextField {
                id: serverField
                objectName: "homeAssistantServer"
                Layout.fillWidth: true
                placeholderText: "http://homeassistant.local:8123"
                text: homeAssistant.serverUrl
                font.pixelSize: root.fontPx(13)
                Material.accent: root.brand
                onAccepted: tokenField.forceActiveFocus()
            }
            TextField {
                id: tokenField
                objectName: "homeAssistantToken"
                Layout.fillWidth: true
                placeholderText: qsTr("Access token")
                echoMode: TextInput.Password
                font.pixelSize: root.fontPx(13)
                Material.accent: root.brand
                onAccepted: connectButton.clicked()
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: root.px(8)

                Text {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    visible: homeAssistant.errorString !== ""
                    text: homeAssistant.errorString
                    color: Material.color(Material.Red)
                    font.pixelSize: root.fontPx(11)
                }
                Item {
                    Layout.fillWidth: true
                    visible: homeAssistant.errorString === ""
                }
                Button {
                    id: connectButton
                    objectName: "homeAssistantConnect"
                    highlighted: true
                    Material.accent: root.brand
                    font.pixelSize: root.fontPx(13)
                    text: homeAssistant.connectionState === HomeAssistant.ConnectionState.Connecting ? qsTr("Connecting…") : qsTr("Connect")
                    enabled: serverField.text.trim() !== "" && tokenField.text.trim() !== ""
                    onClicked: {
                        homeAssistant.connectToServer(serverField.text, tokenField.text)
                        tokenField.clear()
                    }
                }
            }
            Item {
                Layout.fillHeight: true
            }
        }

        ListView {
            objectName: "homeAssistantEntities"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.needsSetup
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            model: root.rows

            Text {
                anchors.fill: parent
                anchors.leftMargin: root.px(8)
                visible: root.rows.length === 0
                verticalAlignment: Text.AlignVCenter
                text: root.filter !== "" ? qsTr("No matching entity") : qsTr("Add the entities you want to see")
                elide: Text.ElideRight
                color: root.Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
            }

            delegate: MouseArea {
                id: row
                required property var modelData
                required property int index

                readonly property bool suggestion: root.filter !== ""
                readonly property bool unavailable: modelData.state === "unavailable"

                objectName: (suggestion ? "homeAssistantSuggestion" : "homeAssistantEntity") + index
                width: ListView.view.width
                height: root.px(root.rowHeight)
                hoverEnabled: true
                cursorShape: suggestion ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: {
                    if (suggestion && root.addEntity(modelData.entityId))
                        input.clear()
                }

                Rectangle {
                    anchors.fill: parent
                    radius: root.px(6)
                    color: Qt.alpha(root.Material.foreground, row.pressed && row.suggestion ? 0.1 : 0.06)
                    visible: row.containsMouse
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.px(8)
                    anchors.rightMargin: root.px(4)
                    spacing: root.px(8)

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.alignment: Qt.AlignVCenter
                        spacing: 0

                        Text {
                            Layout.fillWidth: true
                            text: row.modelData.name
                            elide: Text.ElideRight
                            color: root.Material.foreground
                            opacity: row.unavailable ? 0.45 : 1
                            font.pixelSize: root.fontPx(13)
                        }
                        Text {
                            Layout.fillWidth: true
                            visible: row.suggestion
                            text: row.modelData.domain === "area" ? qsTr("Area") : row.modelData.entityId
                            elide: Text.ElideRight
                            color: root.Material.foreground
                            opacity: 0.45
                            font.pixelSize: root.fontPx(10)
                        }
                    }
                    Text {
                        Layout.maximumWidth: root.px(140)
                        visible: !row.suggestion && !row.containsMouse && !root.isAction(row.modelData.domain)
                        text: root.stateText(row.modelData)
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: 0.6
                        font.pixelSize: root.fontPx(12)
                    }
                    Switch {
                        objectName: "homeAssistantToggle" + row.index
                        Layout.preferredHeight: root.px(32)
                        visible: !row.suggestion && root.isToggle(row.modelData.domain)
                        enabled: root.connected && !row.unavailable && row.modelData.state !== ""
                        padding: 0
                        Material.accent: root.brand
                        checked: root.isOn(row.modelData.state)
                        // Toggling breaks the binding. Put it back so the switch
                        // shows the state the server reports, not the click.
                        onToggled: {
                            homeAssistant.toggle(row.modelData.entityId)
                            checked = Qt.binding(() => root.isOn(row.modelData.state))
                        }
                    }
                    ToolButton {
                        objectName: "homeAssistantRun" + row.index
                        Layout.preferredHeight: root.px(28)
                        visible: !row.suggestion && root.isAction(row.modelData.domain)
                        enabled: root.connected && !row.unavailable
                        padding: 0
                        text: row.modelData.domain === "scene" ? qsTr("Activate") : qsTr("Run")
                        font.pixelSize: root.fontPx(12)
                        Material.foreground: root.brand
                        onClicked: homeAssistant.toggle(row.modelData.entityId)
                    }
                    ToolButton {
                        objectName: "homeAssistantRemove" + row.index
                        Layout.preferredWidth: root.px(28)
                        Layout.preferredHeight: root.px(28)
                        visible: !row.suggestion && row.containsMouse
                        padding: 0
                        text: "×"
                        font.pixelSize: root.fontPx(16)
                        onClicked: root.removeEntity(row.modelData.entityId)
                    }
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(36)
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            visible: !root.needsSetup

            TextInput {
                id: input
                objectName: "homeAssistantAdd"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                color: Material.foreground
                selectionColor: Qt.alpha(root.brand, 0.4)
                selectedTextColor: Material.foreground
                font.pixelSize: root.fontPx(13)
                clip: true
                Keys.onEscapePressed: clear()
                // Enter takes the first suggestion, or an entity id typed out
                // in full that the server has not reported yet.
                onAccepted: {
                    const entityId = root.suggestions.length > 0 ? root.suggestions[0].entityId : root.filter
                    if (entityId.includes(".") && root.addEntity(entityId))
                        clear()
                }

                Text {
                    anchors.fill: parent
                    visible: input.text === "" && !input.activeFocus
                    text: qsTr("+ Add entity")
                    color: Material.foreground
                    opacity: 0.45
                    font: input.font
                }
            }
            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.px(4)
                height: Math.max(1, root.px(1))
                color: input.activeFocus ? root.brand : Qt.alpha(Material.foreground, 0.15)
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(28)
            Layout.leftMargin: root.px(8)
            Layout.rightMargin: root.px(8)
            visible: !root.needsSetup
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            text: homeAssistant.errorString
            color: Material.color(Material.Red)
            font.pixelSize: root.fontPx(11)
        }
    }
}
