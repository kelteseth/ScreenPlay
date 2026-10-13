// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// Live download/upload throughput for the primary network interface.
// NetworkInterface already exposes bytes-per-second, so this widget just
// formats the numbers and keeps a short rolling history for the charts.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 360
    readonly property real designHeight: 200
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property color downColor: Material.accent
    // A calm blue that keeps enough contrast on both plates.
    readonly property color upColor: Material.color(Material.LightBlue, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade700)
    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(v) {
        return Math.round(v * root.scaleFactor)
    }

    function fontPx(v) {
        return Math.max(1, Math.round(v * root.scaleFactor))
    }

    // Returns [number, unit] so the unit can be set smaller than the value.
    function splitRate(bytesPerSec) {
        let v = Math.max(0, bytesPerSec)
        const units = ["B/s", "KB/s", "MB/s", "GB/s"]
        let i = 0
        while (v >= 1024 && i < units.length - 1) {
            v /= 1024
            i++
        }
        return [v.toFixed(v < 10 && i > 0 ? 1 : 0), units[i]]
    }

    NetworkInterface {
        id: net
        onStatsChanged: {
            downGraph.push(net.downloadSpeed)
            upGraph.push(net.uploadSpeed)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(6)

            Label {
                text: qsTr("Network")
                opacity: 0.6
                font.pixelSize: root.fontPx(12)
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Rectangle {
                objectName: "networkStatusDot"
                implicitWidth: root.px(6)
                implicitHeight: implicitWidth
                radius: width / 2
                color: net.isActive ? Material.color(Material.Green, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade600) : Qt.alpha(Material.foreground, 0.3)
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                objectName: "networkInterfaceLabel"
                text: net.name !== "" ? (net.isActive ? net.name : qsTr("%1 · offline").arg(net.name)) : qsTr("No connection")
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
                elide: Text.ElideRight
                Layout.maximumWidth: root.px(160)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.px(16)

            SpeedStat {
                objectName: "downloadStat"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                label: qsTr("Download")
                arrow: "↓"
                rate: root.splitRate(net.downloadSpeed)
                accent: root.downColor
                graph: downGraph
            }
            SpeedStat {
                objectName: "uploadStat"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                label: qsTr("Upload")
                arrow: "↑"
                rate: root.splitRate(net.uploadSpeed)
                accent: root.upColor
                graph: upGraph
            }
        }
    }

    // Tiny ring buffers backing the charts.
    component History: QtObject {
        property var samples: []
        function push(v) {
            const arr = samples.slice()
            arr.push(v)
            if (arr.length > 60)
                arr.shift()
            // Reassign a new array so the samplesChanged property signal fires.
            samples = arr
        }
    }
    History {
        id: downGraph
    }
    History {
        id: upGraph
    }

    component SpeedStat: ColumnLayout {
        id: stat
        property string label
        property string arrow
        property var rate: ["0", "B/s"]
        property color accent
        property History graph

        spacing: root.px(2)

        Label {
            text: stat.arrow + " " + stat.label
            color: stat.accent
            font.pixelSize: root.fontPx(12)
            font.weight: Font.DemiBold
        }
        Row {
            spacing: root.px(4)
            Label {
                id: rateValue
                text: stat.rate[0]
                font.pixelSize: root.fontPx(28)
                font.weight: Font.Medium
            }
            Label {
                text: stat.rate[1]
                opacity: 0.6
                font.pixelSize: root.fontPx(12)
                anchors.baseline: rateValue.baseline
            }
        }
        Canvas {
            id: spark
            readonly property color trackColor: root.trackColor
            readonly property color accent: stat.accent

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: root.px(6)

            onAccentChanged: requestPaint()
            onTrackColorChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            Connections {
                target: stat.graph
                function onSamplesChanged() {
                    spark.requestPaint()
                }
            }
            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                // Baseline so an idle link still reads as a chart.
                ctx.fillStyle = spark.trackColor
                ctx.fillRect(0, height - 1, width, 1)
                const s = stat.graph.samples
                if (s.length < 2)
                    return
                let max = 1
                for (let i = 0; i < s.length; i++)
                    max = Math.max(max, s[i])
                // Keep 1px headroom so the stroke is never clipped at the top.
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
                // Fade the accent down to transparent instead of a flat block.
                const grad = ctx.createLinearGradient(0, 0, 0, height)
                grad.addColorStop(0, Qt.alpha(spark.accent, 0.3))
                grad.addColorStop(1, Qt.alpha(spark.accent, 0.0))
                ctx.fillStyle = grad
                ctx.fill()
            }
        }
    }
}
