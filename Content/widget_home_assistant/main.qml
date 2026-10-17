// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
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
    // Set from the widget's settings in ScreenPlay; empty uses the only server.
    property string account: ""
    readonly property int serverAccounts: AccountStore.accounts.filter(account => account.service === "homeassistant").length
    // A missing account or a rejected token needs the user in ScreenPlay;
    // anything else is retried, so the list stays up while reconnecting.
    readonly property bool needsSetup: homeAssistant.connectionState === HomeAssistant.ConnectionState.NoAccount || homeAssistant.connectionState === HomeAssistant.ConnectionState.Disconnected
    // Set from the widget's settings in ScreenPlay: entity ids like
    // light.kitchen, or area.<area_id> for a whole area.
    property list<string> entities: []
    readonly property list<string> entityIds: entities.map(id => id.trim().toLowerCase()).filter((id, i, all) => id.includes(".") && all.indexOf(id) === i)
    readonly property var rows: entityIds.map(entityId => homeAssistant.states.find(state => state.entityId === entityId) ?? {
            entityId: entityId,
            name: entityId,
            domain: entityId.split(".")[0],
            state: "",
            unit: ""
        })

    readonly property real pad: 16
    readonly property real headerHeight: 20
    readonly property real rowHeight: 40
    readonly property int maxRows: 8
    readonly property real footerHeight: 28

    // Design size this widget was laid out for. Every hard-coded dimension is
    // multiplied by scaleFactor so the widget stays proportional when the user
    // resizes it. The height follows the entity list, which scrolls after
    // maxRows.
    readonly property real designWidth: 360
    readonly property real designHeight: {
        if (needsSetup)
            return 180
        return 2 * pad + headerHeight + 8 + Math.max(1, Math.min(entityIds.length, maxRows)) * rowHeight + 8 + footerHeight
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

    HomeAssistant {
        id: homeAssistant
        objectName: "homeAssistantSource"
        accountId: root.account
        entities: root.entityIds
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
                objectName: "homeAssistantAccountNote"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: {
                    if (homeAssistant.connectionState === HomeAssistant.ConnectionState.Disconnected && homeAssistant.errorString !== "")
                        return homeAssistant.errorString
                    if (root.serverAccounts > 1)
                        return qsTr("Pick a Home Assistant server in this widget's settings in ScreenPlay ▸ Configure.")
                    return qsTr("Add your Home Assistant server in ScreenPlay ▸ Settings ▸ Accounts.")
                }
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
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
                text: qsTr("Add entities in this widget's settings in ScreenPlay ▸ Configure")
                elide: Text.ElideRight
                color: root.Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
            }

            delegate: MouseArea {
                id: row
                required property var modelData
                required property int index

                readonly property bool unavailable: modelData.state === "unavailable"
                // Waiting for the server to answer a press, which a slow
                // device can take a minute for.
                readonly property bool busy: homeAssistant.busyEntities.includes(modelData.entityId)
                property bool wantedOn

                objectName: "homeAssistantEntity" + index
                width: ListView.view.width
                height: root.px(root.rowHeight)
                hoverEnabled: true

                Rectangle {
                    anchors.fill: parent
                    radius: root.px(6)
                    color: Qt.alpha(root.Material.foreground, 0.06)
                    visible: row.containsMouse
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: root.px(8)
                    anchors.rightMargin: root.px(4)
                    spacing: root.px(8)

                    Text {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: row.unavailable ? 0.45 : 1
                        font.pixelSize: root.fontPx(13)
                    }
                    Text {
                        Layout.maximumWidth: root.px(140)
                        visible: !root.isAction(row.modelData.domain)
                        text: row.busy ? "…" : root.stateText(row.modelData)
                        elide: Text.ElideRight
                        color: root.Material.foreground
                        opacity: 0.6
                        font.pixelSize: root.fontPx(12)
                    }
                    Switch {
                        objectName: "homeAssistantToggle" + row.index
                        Layout.preferredHeight: root.px(32)
                        visible: root.isToggle(row.modelData.domain)
                        enabled: root.connected && !row.unavailable && row.modelData.state !== ""
                        padding: 0
                        Material.accent: root.brand
                        checked: root.isOn(row.modelData.state)
                        // Sends the position the user picked rather than a toggle,
                        // because a slow device can report a stale state. Toggling
                        // breaks the binding, so put it back: the press shows until
                        // the server answered, then the state it reports.
                        onToggled: {
                            row.wantedOn = checked
                            homeAssistant.setOn(row.modelData.entityId, checked)
                            checked = Qt.binding(() => row.busy ? row.wantedOn : root.isOn(row.modelData.state))
                        }
                    }
                    ToolButton {
                        objectName: "homeAssistantRun" + row.index
                        Layout.preferredHeight: root.px(28)
                        visible: root.isAction(row.modelData.domain)
                        enabled: root.connected && !row.unavailable
                        padding: 0
                        text: row.modelData.domain === "scene" ? qsTr("Activate") : qsTr("Run")
                        font.pixelSize: root.fontPx(12)
                        Material.foreground: root.brand
                        onClicked: homeAssistant.toggle(row.modelData.entityId)
                    }
                }
            }
        }

        Text {
            objectName: "homeAssistantError"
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
