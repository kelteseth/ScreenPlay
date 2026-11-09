// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// The print job, temperatures and loaded filament of a Bambu Lab printer on
// the local network. The job is drawn as the boat Bambu Lab uses for its test
// prints, built up layer by layer with the print's progress.
Item {
    id: root
    objectName: "bambuLab"

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color okColor: Material.color(Material.Green, dark ? Material.Shade300 : Material.Shade600)
    readonly property color warnColor: Material.color(Material.Amber, dark ? Material.Shade300 : Material.Shade700)
    readonly property color errorColor: Material.color(Material.Red, dark ? Material.Shade300 : Material.Shade600)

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
    readonly property bool hasJob: busy || status.state === "finished" || status.state === "failed"
    readonly property var trays: (status.trays ?? []).filter(tray => !tray.empty)
    readonly property var activeTray: trays.find(tray => tray.active) ?? null
    readonly property string finishTime: {
        if (status.state !== "printing" || status.remainingMinutes === undefined)
            return ""
        return new Date(Date.now() + status.remainingMinutes * 60000).toLocaleTimeString(Qt.locale(), Locale.ShortFormat)
    }
    // Layers track the printed height better than the percentage, which also
    // counts time.
    readonly property real fraction: {
        if (status.state === "finished")
            return 1
        if (!hasJob)
            return 0
        if (status.totalLayers > 0)
            return Math.min(1, Math.max(0, (status.layer ?? 0) / status.totalLayers))
        return Math.min(1, Math.max(0, (status.progress ?? 0) / 100))
    }
    readonly property color trayColor: activeTray && activeTray.color ? activeTray.color : Material.accent
    // Black filament on the dark theme or white on the light one would vanish
    // into the background, so keep its hue and move it into view.
    readonly property color filamentColor: {
        const c = trayColor
        if (dark && c.hslLightness < 0.35)
            return Qt.hsla(c.hslHue, c.hslSaturation, 0.45, 1)
        if (!dark && c.hslLightness > 0.8)
            return Qt.hsla(c.hslHue, c.hslSaturation, 0.6, 1)
        return c
    }

    // Side view of the boat, x from stern (0) to bow (1), y from the top of the
    // chimney (0) to the keel (1). Its box is 1.25 times as wide as high.
    readonly property var boat: [[0.04, 0.6], [0.02, 0.66], [0.06, 0.86], [0.14, 0.97], [0.24, 1], [0.7, 1], [0.84, 0.93], [0.94, 0.78], [1, 0.56], [0.93, 0.57], [0.82, 0.6], [0.66, 0.6], [0.62, 0.4], [0.58, 0.27], [0.52, 0.24], [0.34, 0.24], [0.34, 0.02], [0.26, 0.02], [0.26, 0.24], [0.2, 0.24], [0.18, 0.6]]
    readonly property real boatAspect: 1.25

    readonly property real designWidth: 360
    readonly property real designHeight: 250
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    // Left and right edge of the boat at height y, both 0..1.
    function boatSpan(y) {
        let left = 1
        let right = 0
        for (let i = 0; i < boat.length; ++i) {
            const a = boat[i]
            const b = boat[(i + 1) % boat.length]
            if ((a[1] <= y && b[1] > y) || (b[1] <= y && a[1] > y)) {
                const x = a[0] + (y - a[1]) / (b[1] - a[1]) * (b[0] - a[0])
                left = Math.min(left, x)
                right = Math.max(right, x)
            }
        }
        return left < right ? [left, right] : [0.4, 0.6]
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
        switch (state) {
        case "failed":
            return root.errorColor
        case "paused":
            return root.warnColor
        case "finished":
            return root.okColor
        case "preparing":
        case "printing":
            return Material.accent
        }
        return Qt.alpha(Material.foreground, 0.6)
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

    // Equal, fixed-width columns, so a changing temperature never shifts the
    // readings next to it.
    component Reading: ColumnLayout {
        property alias label: labelText.text
        property alias value: valueText.text
        // Share of the row; temperatures need more room than the fan.
        property real weight: 1
        Layout.fillWidth: true
        Layout.preferredWidth: weight
        spacing: 0

        Text {
            id: labelText
            Layout.fillWidth: true
            elide: Text.ElideRight
            color: Qt.alpha(Material.foreground, 0.5)
            font.pixelSize: root.fontPx(10)
        }
        Text {
            id: valueText
            Layout.fillWidth: true
            elide: Text.ElideRight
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
                color: root.connected ? root.okColor : Qt.alpha(Material.foreground, 0.3)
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

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.hasStatus
            spacing: root.px(12)

            // Takes whatever the printer leaves, so a longer time-left text
            // never pushes the printer around.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                spacing: root.px(2)

                Text {
                    objectName: "bambuLabJob"
                    Layout.fillWidth: true
                    text: root.hasJob ? (root.status.jobName || qsTr("Print job")) : qsTr("Ready to print")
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
                Item {
                    Layout.fillHeight: true
                }
                Text {
                    objectName: "bambuLabProgress"
                    visible: root.hasJob
                    text: root.status.state === "finished" ? "100%" : (root.status.progress ?? 0) + "%"
                    color: root.stateColor(root.status.state)
                    font.pixelSize: root.fontPx(34)
                    font.weight: Font.DemiBold
                }
                Text {
                    Layout.fillWidth: true
                    visible: root.busy && root.status.totalLayers > 0
                    text: qsTr("Layer %1 / %2").arg(root.status.layer ?? 0).arg(root.status.totalLayers ?? 0)
                    elide: Text.ElideRight
                    color: Qt.alpha(Material.foreground, 0.6)
                    font.pixelSize: root.fontPx(12)
                }
                Text {
                    objectName: "bambuLabRemaining"
                    Layout.fillWidth: true
                    visible: root.busy && text !== ""
                    text: root.finishTime === "" ? root.remainingText(root.status.remainingMinutes) : qsTr("%1 · done %2").arg(root.remainingText(root.status.remainingMinutes)).arg(root.finishTime)
                    elide: Text.ElideRight
                    color: Qt.alpha(Material.foreground, 0.6)
                    font.pixelSize: root.fontPx(12)
                }
            }

            ColumnLayout {
                Layout.preferredWidth: root.px(150)
                Layout.minimumWidth: Layout.preferredWidth
                Layout.maximumWidth: Layout.preferredWidth
                Layout.fillHeight: true
                spacing: root.px(6)

                Item {
                    id: stage
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    readonly property real plateHeight: root.px(4)
                    // Room above the boat for the toolhead on the last layers.
                    readonly property real headroom: root.px(14)
                    readonly property real boatHeight: Math.max(0, Math.min(height - plateHeight - headroom, width * 0.9 / root.boatAspect))
                    readonly property real boatWidth: boatHeight * root.boatAspect
                    readonly property real boatX: (width - boatWidth) / 2
                    readonly property real boatY: height - plateHeight - boatHeight
                    // Height of the layer being printed, 0..1 from the top.
                    readonly property real layerY: Math.min(0.995, Math.max(0.005, 1 - boatCanvas.fraction))
                    readonly property var span: root.boatSpan(layerY)
                    readonly property bool printing: root.status.state === "printing" || root.status.state === "preparing"
                    // Where the toolhead is along the current layer, 0..1.
                    property real sweep: 0

                    SequentialAnimation on sweep {
                        running: stage.printing && root.visible
                        loops: Animation.Infinite
                        NumberAnimation {
                            to: 1
                            duration: 1400
                            easing.type: Easing.InOutSine
                        }
                        NumberAnimation {
                            to: 0
                            duration: 1400
                            easing.type: Easing.InOutSine
                        }
                    }

                    Canvas {
                        id: boatCanvas
                        objectName: "bambuLabPrint"
                        anchors.fill: parent

                        property real fraction: root.fraction
                        readonly property color filament: root.filamentColor
                        readonly property color ghost: Qt.alpha(root.Material.foreground, 0.06)
                        readonly property color outline: Qt.alpha(root.Material.foreground, 0.2)
                        readonly property color plate: Qt.alpha(root.Material.foreground, 0.16)

                        Behavior on fraction {
                            NumberAnimation {
                                duration: 600
                                easing.type: Easing.OutCubic
                            }
                        }

                        onFractionChanged: requestPaint()
                        onFilamentChanged: requestPaint()
                        onGhostChanged: requestPaint()
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()

                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            const w = stage.boatWidth
                            const h = stage.boatHeight
                            const x0 = stage.boatX
                            const y0 = stage.boatY
                            if (w <= 0 || h <= 0)
                                return
                            const tracePath = () => {
                                ctx.beginPath()
                                root.boat.forEach((p, i) => {
                                    if (i === 0)
                                        ctx.moveTo(x0 + p[0] * w, y0 + p[1] * h)
                                    else
                                        ctx.lineTo(x0 + p[0] * w, y0 + p[1] * h)
                                })
                                ctx.closePath()
                                // Cabin window and porthole, cut out by the odd-even fill.
                                ctx.rect(x0 + 0.4 * w, y0 + 0.31 * h, 0.14 * w, 0.13 * h)
                                ctx.moveTo(x0 + 0.27 * w + 0.05 * h, y0 + 0.42 * h)
                                ctx.arc(x0 + 0.27 * w, y0 + 0.42 * h, 0.05 * h, 0, 2 * Math.PI)
                            }
                            ctx.fillRule = Qt.OddEvenFill

                            ctx.fillStyle = plate
                            ctx.beginPath()
                            ctx.roundedRect(x0 - 0.12 * w, y0 + h, 1.24 * w, stage.plateHeight, stage.plateHeight / 2, stage.plateHeight / 2)
                            ctx.fill()

                            tracePath()
                            ctx.fillStyle = ghost
                            ctx.fill()
                            ctx.lineWidth = 1
                            ctx.strokeStyle = outline
                            ctx.stroke()

                            if (fraction <= 0)
                                return
                            const top = y0 + h * (1 - fraction)
                            ctx.save()
                            ctx.beginPath()
                            ctx.rect(0, top, width, height)
                            ctx.clip()
                            tracePath()
                            ctx.fillStyle = filament
                            ctx.fill()
                            ctx.clip()

                            const shade = ctx.createLinearGradient(x0, 0, x0 + w, 0)
                            shade.addColorStop(0, Qt.rgba(1, 1, 1, 0.2))
                            shade.addColorStop(0.45, Qt.rgba(1, 1, 1, 0))
                            shade.addColorStop(1, Qt.rgba(0, 0, 0, 0.25))
                            ctx.fillStyle = shade
                            ctx.fillRect(x0, top, w, h)

                            ctx.strokeStyle = Qt.rgba(0, 0, 0, 0.18)
                            ctx.beginPath()
                            const layerStep = Math.max(2, root.px(3))
                            for (let y = y0 + h - layerStep; y > top; y -= layerStep) {
                                ctx.moveTo(x0, Math.round(y) + 0.5)
                                ctx.lineTo(x0 + w, Math.round(y) + 0.5)
                            }
                            ctx.stroke()
                            ctx.restore()
                        }
                    }

                    // The part of the current layer the nozzle has laid down.
                    Rectangle {
                        readonly property real startX: stage.boatX + stage.span[0] * stage.boatWidth
                        visible: stage.printing && boatCanvas.fraction > 0
                        x: startX
                        y: stage.boatY + stage.layerY * stage.boatHeight - height / 2
                        width: Math.max(0, toolhead.nozzleX - startX)
                        height: Math.max(1, root.px(2))
                        radius: height / 2
                        color: Qt.lighter(root.filamentColor, 1.3)
                    }

                    // The printer's frame: two uprights, a top bar and the gantry rail the
                    // toolhead rides on, which parks at the top while nothing prints.
                    Item {
                        id: frame
                        anchors.fill: parent
                        readonly property real post: Math.max(2, root.px(3))
                        readonly property color color: Qt.alpha(root.Material.foreground, 0.2)

                        Rectangle {
                            width: frame.post
                            height: parent.height
                            color: frame.color
                        }
                        Rectangle {
                            x: parent.width - width
                            width: frame.post
                            height: parent.height
                            color: frame.color
                        }
                        Rectangle {
                            width: parent.width
                            height: frame.post
                            color: frame.color
                        }
                        Rectangle {
                            objectName: "bambuLabGantry"
                            x: frame.post
                            y: (root.busy ? toolhead.y + root.px(4) : frame.post + root.px(2)) - height / 2
                            width: parent.width - 2 * frame.post
                            height: Math.max(2, root.px(3))
                            radius: height / 2
                            color: Qt.alpha(root.Material.foreground, 0.4)
                        }
                    }

                    Item {
                        id: toolhead
                        objectName: "bambuLabToolhead"
                        readonly property real nozzleX: stage.boatX + (stage.span[0] + (stage.span[1] - stage.span[0]) * stage.sweep) * stage.boatWidth
                        visible: root.busy
                        width: root.px(18)
                        height: root.px(13)
                        x: nozzleX - width / 2
                        y: stage.boatY + stage.layerY * stage.boatHeight - height

                        Rectangle {
                            width: parent.width
                            height: root.px(9)
                            radius: root.px(2)
                            color: Qt.alpha(root.Material.foreground, 0.85)
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: root.px(9)
                            width: root.px(4)
                            height: parent.height - y
                            color: Qt.alpha(root.Material.foreground, 0.85)
                        }
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: root.px(3)
                            width: root.px(8)
                            height: root.px(2)
                            radius: height / 2
                            color: root.filamentColor
                        }
                    }
                }

                Row {
                    objectName: "bambuLabTrays"
                    Layout.alignment: Qt.AlignHCenter
                    visible: root.trays.length > 0
                    spacing: root.px(6)

                    Repeater {
                        model: root.trays

                        delegate: Column {
                            id: tray
                            required property var modelData
                            spacing: root.px(2)

                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: root.px(16)
                                height: width
                                radius: width / 2
                                color: tray.modelData.color || "transparent"
                                border.width: tray.modelData.active ? root.px(2) : 1
                                border.color: tray.modelData.active ? root.Material.foreground : Qt.alpha(root.Material.foreground, 0.3)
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
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.hasStatus
            spacing: root.px(8)

            Reading {
                objectName: "bambuLabNozzle"
                label: qsTr("Nozzle")
                weight: 1.35
                value: root.temperatureText(root.status.nozzleTemperature, root.status.nozzleTarget)
            }
            Reading {
                label: qsTr("Bed")
                weight: 1.1
                value: root.temperatureText(root.status.bedTemperature, root.status.bedTarget)
            }
            Reading {
                visible: root.status.chamberTemperature !== undefined
                label: qsTr("Chamber")
                weight: 0.9
                value: root.temperatureText(root.status.chamberTemperature, undefined)
            }
            Reading {
                visible: root.status.fanSpeed !== undefined
                label: qsTr("Fan")
                weight: 0.7
                value: (root.status.fanSpeed ?? 0) + "%"
            }
            Reading {
                objectName: "bambuLabSpeed"
                visible: root.speedText(root.status.speedLevel) !== ""
                label: qsTr("Speed")
                value: root.speedText(root.status.speedLevel)
            }
        }
    }
}
