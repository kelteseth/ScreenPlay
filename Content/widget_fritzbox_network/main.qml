// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlayIntegrations

// The internet connection of a FRITZ!Box: how much of the line is in use
// right now, the external address and how many devices are online.
Item {
    id: root
    objectName: "fritzBoxNetwork"

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color okColor: Material.color(Material.Green, dark ? Material.Shade300 : Material.Shade600)
    readonly property color errorColor: Material.color(Material.Red, dark ? Material.Shade300 : Material.Shade600)
    readonly property color downColor: Material.accent
    readonly property color upColor: Material.color(Material.LightBlue, dark ? Material.Shade300 : Material.Shade700)
    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)

    readonly property bool connected: box.connectionState === FritzBox.ConnectionState.Connected
    // Set from the widget's settings in ScreenPlay; empty uses the only box.
    property string account: ""
    readonly property int boxAccounts: AccountStore.accounts.filter(account => account.service === "fritzbox").length
    readonly property var network: box.network
    readonly property bool hasNetwork: network.downstreamRate !== undefined
    readonly property bool online: network.online === true

    readonly property real designWidth: 360
    readonly property real designHeight: 220
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    // Internet lines are sold in bits per second, so the rates are shown that
    // way too. Returns [number, unit] so the unit can be set smaller.
    function splitRate(bytesPerSecond) {
        const bits = Math.max(0, bytesPerSecond ?? 0) * 8
        if (bits >= 1e9)
            return [(bits / 1e9).toFixed(2), "Gbit/s"]
        if (bits >= 1e6)
            return [(bits / 1e6).toFixed(bits < 1e7 ? 1 : 0), "Mbit/s"]
        return [(bits / 1e3).toFixed(0), "kbit/s"]
    }

    function rateText(bytesPerSecond) {
        const rate = splitRate(bytesPerSecond)
        return rate[0] + " " + rate[1]
    }

    function uptimeText(seconds) {
        if (seconds === undefined)
            return "–"
        const days = Math.floor(seconds / 86400)
        const hours = Math.floor(seconds % 86400 / 3600)
        if (days > 0)
            return qsTr("%1 d %2 h").arg(days).arg(hours)
        const minutes = Math.floor(seconds % 3600 / 60)
        return qsTr("%1 h %2 min").arg(hours).arg(minutes)
    }

    FritzBox {
        id: box
        accountId: root.account
        watchCalls: false
    }

    component Reading: ColumnLayout {
        property alias label: labelText.text
        property alias value: valueText.text
        property alias valueName: valueText.objectName
        Layout.fillWidth: true
        Layout.preferredWidth: 1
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

    component RateStat: ColumnLayout {
        id: stat
        property string label
        property string arrow
        property real rate
        property real maximum
        property color accent
        // The box keeps the last 100 seconds, so the graph starts full.
        property var samples: []
        property alias rateName: rateValue.objectName
        readonly property var parts: root.splitRate(rate)

        spacing: root.px(2)

        Text {
            text: stat.arrow + " " + stat.label
            color: stat.accent
            font.pixelSize: root.fontPx(12)
            font.weight: Font.DemiBold
        }
        Row {
            spacing: root.px(4)

            Text {
                id: rateValue
                text: stat.parts[0]
                color: Material.foreground
                font.pixelSize: root.fontPx(26)
                font.weight: Font.Medium
            }
            Text {
                text: stat.parts[1]
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.fontPx(11)
                anchors.baseline: rateValue.baseline
            }
        }
        // How much of the line is in use.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(3)
            radius: height / 2
            color: root.trackColor
            visible: stat.maximum > 0

            Rectangle {
                width: parent.width * Math.min(1, stat.rate / Math.max(1, stat.maximum))
                height: parent.height
                radius: height / 2
                color: stat.accent

                Behavior on width {
                    NumberAnimation {
                        duration: 400
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            visible: stat.maximum > 0
            text: qsTr("of %1").arg(root.rateText(stat.maximum))
            elide: Text.ElideRight
            color: Qt.alpha(Material.foreground, 0.5)
            font.pixelSize: root.fontPx(10)
        }
        Canvas {
            id: spark
            readonly property color trackColor: root.trackColor
            readonly property color accent: stat.accent

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: root.px(4)

            onAccentChanged: requestPaint()
            onTrackColorChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            Connections {
                target: stat
                function onSamplesChanged() {
                    spark.requestPaint()
                }
            }
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                ctx.fillStyle = spark.trackColor
                ctx.fillRect(0, height - 1, width, 1)
                const s = stat.samples
                if (s.length < 2)
                    return
                let max = 1
                for (let i = 0; i < s.length; i++)
                    max = Math.max(max, s[i])
                const h = height - 2
                ctx.beginPath()
                for (let j = 0; j < s.length; j++) {
                    const x = j / (s.length - 1) * width
                    const y = 1 + h - (s[j] / max) * h
                    if (j === 0)
                        ctx.moveTo(x, y)
                    else
                        ctx.lineTo(x, y)
                }
                ctx.strokeStyle = spark.accent
                ctx.lineWidth = Math.max(1, 1.5 * root.scaleFactor)
                ctx.lineJoin = "round"
                ctx.stroke()
                ctx.lineTo(width, height)
                ctx.lineTo(0, height)
                ctx.closePath()
                const grad = ctx.createLinearGradient(0, 0, 0, height)
                grad.addColorStop(0, Qt.alpha(spark.accent, 0.3))
                grad.addColorStop(1, Qt.alpha(spark.accent, 0.0))
                ctx.fillStyle = grad
                ctx.fill()
            }
        }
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
                color: root.connected ? (root.online ? root.okColor : root.errorColor) : Qt.alpha(Material.foreground, 0.3)
            }
            Text {
                objectName: "fritzBoxHeader"
                Layout.fillWidth: true
                text: {
                    const name = box.boxName !== "" ? box.boxName : qsTr("FRITZ!Box")
                    return root.connected || box.connectionState !== FritzBox.ConnectionState.Connecting ? name : qsTr("%1 · connecting…").arg(name)
                }
                elide: Text.ElideRight
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
            Text {
                objectName: "fritzBoxOnline"
                visible: root.hasNetwork && root.network.online !== undefined
                text: root.online ? qsTr("Online") : qsTr("Offline")
                color: root.online ? root.okColor : root.errorColor
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
            }
        }

        Text {
            objectName: "fritzBoxNote"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.hasNetwork
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            text: {
                if (box.connectionState === FritzBox.ConnectionState.Disconnected && box.errorString !== "")
                    return box.errorString
                if (box.connectionState === FritzBox.ConnectionState.NoAccount)
                    return root.boxAccounts > 1 ? qsTr("Pick a FRITZ!Box in this widget's settings in ScreenPlay ▸ Configure.") : qsTr("Add your FRITZ!Box in ScreenPlay ▸ Settings ▸ Accounts.")
                if (root.connected)
                    return qsTr("Waiting for the FRITZ!Box…")
                return box.errorString !== "" ? qsTr("%1. Retrying…").arg(box.errorString) : qsTr("Connecting…")
            }
            color: Qt.alpha(Material.foreground, 0.55)
            font.pixelSize: root.fontPx(12)
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.hasNetwork
            spacing: root.px(16)

            RateStat {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                rateName: "fritzBoxDownRate"
                label: qsTr("Download")
                arrow: "↓"
                rate: root.network.downstreamRate ?? 0
                maximum: root.network.downstreamMax ?? 0
                accent: root.downColor
                samples: root.network.downstreamHistory ?? []
            }
            RateStat {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                rateName: "fritzBoxUpRate"
                label: qsTr("Upload")
                arrow: "↑"
                rate: root.network.upstreamRate ?? 0
                maximum: root.network.upstreamMax ?? 0
                accent: root.upColor
                samples: root.network.upstreamHistory ?? []
            }
        }

        RowLayout {
            Layout.fillWidth: true
            visible: root.hasNetwork
            spacing: root.px(8)

            Reading {
                valueName: "fritzBoxExternalIp"
                label: qsTr("External IP")
                value: root.network.externalIp || "–"
            }
            Reading {
                valueName: "fritzBoxDevices"
                label: qsTr("Devices online")
                value: {
                    if (root.network.activeDevices === undefined)
                        return "–"
                    return qsTr("%1 · %2 Wi-Fi").arg(root.network.activeDevices).arg(root.network.wifiDevices ?? 0)
                }
            }
            Reading {
                valueName: "fritzBoxUptime"
                label: qsTr("Connected for")
                value: root.online ? root.uptimeText(root.network.uptime) : "–"
            }
        }
    }
}
