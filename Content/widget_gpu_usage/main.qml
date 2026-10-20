// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// GPU load over the last minute, plus one row per graphics adapter with its
// own load and video memory. GPU.usage is the busiest adapter, so a game on
// the discrete GPU shows even while the integrated one drives the desktop.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 340
    readonly property real designHeight: 220
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property int historyLength: 60
    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)
    readonly property color hotColor: Material.color(Material.Red, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade600)
    // Oldest first, one sample per second.
    property list<real> history: []
    // The first load sample needs a full tick, so wait a moment before
    // calling GPU load unavailable.
    property bool settled: false
    // The adapter with the most video memory, normally the discrete GPU. Its
    // name comes from the OS (DXGI, IOKit), which reads better than the chip
    // code names GPU.name can carry.
    readonly property var primary: {
        let best = null
        for (const adapter of gpu.gpus) {
            if (!best || adapter.memoryTotal > best.memoryTotal)
                best = adapter
        }
        return best
    }

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(v) {
        return Math.round(v * root.scaleFactor)
    }

    function fontPx(v) {
        return Math.max(1, Math.round(v * root.scaleFactor))
    }

    // Accent for normal load, easing into a muted red only near saturation.
    function loadColor(percent) {
        const t = Math.max(0, Math.min(1, (percent - 75) / 25))
        return Qt.tint(Material.accent, Qt.alpha(root.hotColor, t))
    }

    function formatBytes(bytes) {
        const gib = bytes / (1024 * 1024 * 1024)
        if (gib >= 1)
            return gib.toFixed(gib >= 10 ? 0 : 1) + " GB"
        return Math.round(bytes / (1024 * 1024)) + " MB"
    }

    GPU {
        id: gpu
    }

    // Sampled on a timer rather than on loadChanged: the GPU type only
    // notifies on change, and an idle GPU must still scroll the chart.
    Timer {
        interval: gpu.tickRate
        running: true
        repeat: true
        onTriggered: {
            if (!gpu.hasUsage)
                return
            const next = root.history.slice(Math.max(0, root.history.length - root.historyLength + 1))
            next.push(gpu.usage)
            root.history = next
        }
    }

    Timer {
        interval: 3000
        running: true
        onTriggered: root.settled = true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(10)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: root.px(2)

                Label {
                    text: qsTr("GPU")
                    opacity: 0.6
                    font.pixelSize: root.fontPx(12)
                    font.weight: Font.DemiBold
                }
                Label {
                    objectName: "gpuNameLabel"
                    text: {
                        if (root.primary && root.primary.name !== "")
                            return root.primary.name
                        return gpu.name.trim() !== "" ? gpu.name.trim() : qsTr("Graphics")
                    }
                    font.pixelSize: root.fontPx(13)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
                Label {
                    objectName: "gpuMemoryLabel"
                    visible: gpu.gpus.length === 1 && (root.primary?.memoryTotal ?? 0) > 0
                    text: visible ? qsTr("%1 / %2 video memory").arg(root.formatBytes(root.primary.memoryUsed)).arg(root.formatBytes(root.primary.memoryTotal)) : ""
                    opacity: 0.55
                    font.pixelSize: root.fontPx(11)
                    font.features: {
                        "tnum": 1
                    }
                }
            }
            Label {
                objectName: "gpuUsageLabel"
                text: gpu.hasUsage ? Math.round(gpu.usage) + "%" : "–"
                color: gpu.hasUsage ? root.loadColor(gpu.usage) : Material.foreground
                font.pixelSize: root.fontPx(28)
                font.weight: Font.Medium
                Layout.alignment: Qt.AlignBottom
            }
        }

        Item {
            id: chart
            readonly property real gap: Math.max(1, root.px(2))
            readonly property real columnWidth: (width - gap * (root.historyLength - 1)) / root.historyLength

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: gpu.hasUsage

            Row {
                anchors.fill: parent
                spacing: chart.gap

                Repeater {
                    // A fixed slot count keeps the delegates alive; each slot
                    // reads its sample right-aligned so new values enter on
                    // the right and the chart scrolls left.
                    model: root.historyLength
                    delegate: Rectangle {
                        id: slot
                        required property int index
                        readonly property int sample: index - (root.historyLength - root.history.length)
                        readonly property real usage: sample >= 0 ? root.history[sample] : 0

                        width: chart.columnWidth
                        height: chart.height
                        radius: Math.min(width / 2, root.px(2))
                        color: root.trackColor

                        Rectangle {
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            visible: slot.sample >= 0
                            height: Math.max(parent.radius * 2, parent.height * Math.min(1, slot.usage / 100))
                            radius: parent.radius
                            color: root.loadColor(slot.usage)
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !gpu.hasUsage
            spacing: root.px(4)

            Item {
                Layout.fillHeight: true
            }
            Label {
                objectName: "gpuEmptyLabel"
                text: root.settled ? qsTr("GPU load unavailable") : qsTr("Reading GPU load…")
                opacity: 0.6
                font.pixelSize: root.fontPx(13)
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                visible: root.settled
                text: qsTr("This GPU driver does not report its load")
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
                Layout.alignment: Qt.AlignHCenter
            }
            Item {
                Layout.fillHeight: true
            }
        }

        // One GPU is already described by the header.
        Repeater {
            model: gpu.gpus.length > 1 ? gpu.gpus : []
            delegate: AdapterRow {
                required property var modelData
                Layout.fillWidth: true
                adapter: modelData
            }
        }
    }

    component AdapterRow: RowLayout {
        id: row
        property var adapter
        readonly property bool hasMemory: adapter.memoryTotal > 0

        spacing: root.px(10)

        Label {
            text: row.adapter.name
            font.pixelSize: root.fontPx(11)
            opacity: 0.8
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Label {
            text: row.hasMemory ? root.formatBytes(row.adapter.memoryUsed) + " / " + root.formatBytes(row.adapter.memoryTotal) : ""
            visible: row.hasMemory
            opacity: 0.55
            font.pixelSize: root.fontPx(11)
            font.features: {
                "tnum": 1
            }
        }
        Label {
            text: row.adapter.hasUsage ? Math.round(row.adapter.usage) + "%" : "–"
            opacity: 0.8
            font.pixelSize: root.fontPx(11)
            font.features: {
                "tnum": 1
            }
            horizontalAlignment: Text.AlignRight
            Layout.preferredWidth: root.px(30)
        }
    }
}
