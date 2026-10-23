// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlayIntegrations

// The print job, temperatures and loaded filament of a Bambu Lab printer on
// the local network.
Item {
    id: root
    objectName: "bambuLab"

    readonly property color brand: "#00ae42"
    readonly property bool connected: printer.connectionState === BambuLab.ConnectionState.Connected
    // Set from the widget's settings in ScreenPlay; empty uses the only printer.
    property string account: ""
    readonly property int printerAccounts: AccountStore.accounts.filter(account => account.service === "bambulab").length
    // A missing account or a refused access code needs the user in ScreenPlay;
    // anything else is retried.
    readonly property bool needsSetup: printer.connectionState === BambuLab.ConnectionState.NoAccount || printer.connectionState === BambuLab.ConnectionState.Disconnected
    readonly property var status: printer.status
    readonly property bool hasStatus: status.state !== undefined
    readonly property bool busy: ["preparing", "printing", "paused"].includes(status.state)
    readonly property var trays: (status.trays ?? []).filter(tray => !tray.empty)
    readonly property string finishTime: {
        if (status.state !== "printing" || status.remainingMinutes === undefined)
            return ""
        return new Date(Date.now() + status.remainingMinutes * 60000).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    }

    readonly property real designWidth: 360
    readonly property real designHeight: 200
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    function stateText(state) {
        switch (state) {
        case "idle":
            return qsTr("Idle")
        case "preparing":
            return qsTr("Preparing")
        case "printing":
            return qsTr("Printing")
        case "paused":
            return qsTr("Paused")
        case "finished":
            return qsTr("Finished")
        case "failed":
            return qsTr("Failed")
        }
        return "…"
    }

    function stateColor(state) {
        if (state === "failed")
            return Material.color(Material.Red, Material.Shade300)
        if (state === "paused")
            return Material.color(Material.Amber, Material.Shade400)
        return root.brand
    }

    function remainingText(minutes) {
        if (minutes === undefined)
            return ""
        if (minutes < 60)
            return qsTr("%1 min left").arg(minutes)
        return qsTr("%1 h %2 min left").arg(Math.floor(minutes / 60)).arg(minutes % 60)
    }

    function speedText(level) {
        switch (level) {
        case 1:
            return qsTr("Silent")
        case 2:
            return qsTr("Standard")
        case 3:
            return qsTr("Sport")
        case 4:
            return qsTr("Ludicrous")
        }
        return ""
    }

    function temperatureText(current, target) {
        if (current === undefined)
            return "–"
        if (target === undefined || target <= 0)
            return Math.round(current) + "°"
        return Math.round(current) + " / " + Math.round(target) + "°"
    }

    component Reading: ColumnLayout {
        property alias label: labelText.text
        property alias value: valueText.text
        spacing: 0

        Text {
            id: labelText
            color: Qt.alpha(Material.foreground, 0.5)
            font.pixelSize: root.fontPx(10)
        }
        Text {
            id: valueText
            color: Material.foreground
            font.pixelSize: root.fontPx(13)
        }
    }

    BambuLab {
        id: printer
        objectName: "bambuLabSource"
        accountId: root.account
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(8)

            Rectangle {
                Layout.preferredWidth: root.px(8)
                Layout.preferredHeight: Layout.preferredWidth
                radius: width / 2
                color: root.connected ? root.brand : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "bambuLabHeader"
                Layout.fillWidth: true
                text: {
                    const name = printer.printerName !== "" ? printer.printerName : qsTr("Bambu Lab")
                    return root.connected || root.needsSetup ? name : qsTr("%1 · connecting…").arg(name)
                }
                elide: Text.ElideRight
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "bambuLabState"
                visible: root.hasStatus
                text: root.stateText(root.status.state)
                color: root.stateColor(root.status.state)
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
        }

        Text {
            objectName: "bambuLabNote"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.hasStatus
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            text: {
                if (printer.connectionState === BambuLab.ConnectionState.Disconnected && printer.errorString !== "")
                    return printer.errorString
                if (printer.connectionState === BambuLab.ConnectionState.NoAccount)
                    return root.printerAccounts > 1 ? qsTr("Pick a printer in this widget's settings in ScreenPlay ▸ Configure.") : qsTr("Add your printer in ScreenPlay ▸ Settings ▸ Accounts.")
                if (root.connected)
                    return qsTr("Waiting for the printer…")
                return qsTr("The printer is off or not reachable. Retrying…")
            }
            color: Qt.alpha(Material.foreground, 0.55)
            font.pixelSize: root.fontPx(12)
        }

        ColumnLayout {
            Layout.fillWidth: true
            visible: root.hasStatus
            spacing: root.px(6)

            Text {
                objectName: "bambuLabJob"
                Layout.fillWidth: true
                text: root.busy || root.status.state === "finished" || root.status.state === "failed" ? (root.status.jobName || qsTr("Print job")) : qsTr("Ready to print")
                elide: Text.ElideMiddle
                color: Material.foreground
                font.pixelSize: root.fontPx(16)
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "bambuLabStage"
                Layout.fillWidth: true
                visible: root.status.stage !== "" && root.status.stage !== undefined
                text: root.status.stage ?? ""
                elide: Text.ElideRight
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.fontPx(11)
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: root.px(8)
                visible: root.busy || root.status.state === "finished"
                radius: height / 2
                color: Qt.alpha(Material.foreground, 0.1)

                Rectangle {
                    objectName: "bambuLabProgressBar"
                    width: parent.width * Math.min(1, Math.max(0, (root.status.progress ?? 0) / 100))
                    height: parent.height
                    radius: parent.radius
                    color: root.stateColor(root.status.state)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                visible: root.busy
                spacing: root.px(8)

                Text {
                    objectName: "bambuLabProgress"
                    text: (root.status.progress ?? 0) + "%"
                    color: Material.foreground
                    font.pixelSize: root.fontPx(12)
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    visible: root.status.totalLayers > 0
                    text: qsTr("Layer %1 / %2").arg(root.status.layer ?? 0).arg(root.status.totalLayers ?? 0)
                    elide: Text.ElideRight
                    color: Qt.alpha(Material.foreground, 0.6)
                    font.pixelSize: root.fontPx(12)
                }
                Text {
                    objectName: "bambuLabRemaining"
                    text: root.finishTime === "" ? root.remainingText(root.status.remainingMinutes) : qsTr("%1 · done %2").arg(root.remainingText(root.status.remainingMinutes)).arg(root.finishTime)
                    color: Qt.alpha(Material.foreground, 0.6)
                    font.pixelSize: root.fontPx(12)
                }
            }
        }

        Item {
            Layout.fillHeight: true
            visible: root.hasStatus
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.hasStatus
            spacing: root.px(12)

            ColumnLayout {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBottom
                spacing: root.px(10)

                RowLayout {
                    Layout.fillWidth: true
                    spacing: root.px(16)

                    Reading {
                        objectName: "bambuLabNozzle"
                        label: qsTr("Nozzle")
                        value: root.temperatureText(root.status.nozzleTemperature, root.status.nozzleTarget)
                    }
                    Reading {
                        label: qsTr("Bed")
                        value: root.temperatureText(root.status.bedTemperature, root.status.bedTarget)
                    }
                    Reading {
                        visible: root.status.chamberTemperature !== undefined
                        label: qsTr("Chamber")
                        value: root.temperatureText(root.status.chamberTemperature, undefined)
                    }
                    Reading {
                        visible: root.status.fanSpeed !== undefined
                        label: qsTr("Fan")
                        value: (root.status.fanSpeed ?? 0) + "%"
                    }
                    Reading {
                        objectName: "bambuLabSpeed"
                        visible: root.busy && root.speedText(root.status.speedLevel) !== ""
                        label: qsTr("Speed")
                        value: root.speedText(root.status.speedLevel)
                    }
                    Item {
                        Layout.fillWidth: true
                    }
                }

                Row {
                    objectName: "bambuLabTrays"
                    Layout.fillWidth: true
                    visible: root.trays.length > 0
                    spacing: root.px(8)

                    Repeater {
                        model: root.trays

                        delegate: Column {
                            id: tray
                            required property var modelData
                            spacing: root.px(2)

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: root.px(18)
                                height: width
                                radius: width / 2
                                color: tray.modelData.color || "transparent"
                                border.width: tray.modelData.active ? root.px(2) : 1
                                border.color: tray.modelData.active ? root.brand : Qt.alpha(root.Material.foreground, 0.3)
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: tray.modelData.type
                                color: Qt.alpha(root.Material.foreground, tray.modelData.active ? 0.9 : 0.55)
                                font.pixelSize: root.fontPx(9)
                            }
                        }
                    }
                }
            }

            Item {
                id: ring
                objectName: "bambuLabRing"
                Layout.preferredWidth: root.px(72)
                Layout.preferredHeight: root.px(72)
                Layout.alignment: Qt.AlignBottom
                readonly property real fraction: root.status.state === "finished" ? 1 : Math.min(1, Math.max(0, (root.status.progress ?? 0) / 100))
                readonly property real stroke: root.px(6)

                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer

                    ShapePath {
                        fillColor: "transparent"
                        strokeColor: Qt.alpha(root.Material.foreground, 0.1)
                        strokeWidth: ring.stroke
                        capStyle: ShapePath.RoundCap

                        PathAngleArc {
                            centerX: ring.width / 2
                            centerY: ring.height / 2
                            radiusX: (ring.width - ring.stroke) / 2
                            radiusY: radiusX
                            startAngle: -90
                            sweepAngle: 360
                        }
                    }
                    ShapePath {
                        fillColor: "transparent"
                        strokeColor: root.stateColor(root.status.state)
                        strokeWidth: ring.stroke
                        capStyle: ShapePath.RoundCap

                        PathAngleArc {
                            centerX: ring.width / 2
                            centerY: ring.height / 2
                            radiusX: (ring.width - ring.stroke) / 2
                            radiusY: radiusX
                            startAngle: -90
                            sweepAngle: 360 * (root.busy || root.status.state === "finished" || root.status.state === "failed" ? ring.fraction : 0)
                        }
                    }
                }
                Text {
                    anchors.centerIn: parent
                    text: {
                        if (root.status.state === "finished")
                            return "✓"
                        if (root.busy || root.status.state === "failed")
                            return Math.round(ring.fraction * 100) + "%"
                        return "–"
                    }
                    color: root.status.state === "finished" ? root.brand : Material.foreground
                    font.pixelSize: root.fontPx(root.status.state === "finished" ? 24 : 16)
                    font.weight: Font.DemiBold
                }
            }
        }
    }
}
