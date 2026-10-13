// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// Compact system dashboard: CPU and memory load up top, then GPU, the main
// drives and the network addresses as one-line rows.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 380
    readonly property real designHeight: 280
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)
    readonly property color warnColor: Material.color(Material.Red, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade600)
    readonly property int maxVolumes: 3
    // Rebuilt from sysInfo.storage, see refreshVolumes().
    property var volumes: []

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(v) {
        return Math.round(v * root.scaleFactor)
    }

    function fontPx(v) {
        return Math.max(1, Math.round(v * root.scaleFactor))
    }

    function formatBytes(bytes) {
        const units = ["B", "KB", "MB", "GB", "TB", "PB"]
        let value = bytes
        let unit = 0
        while (value >= 1024 && unit < units.length - 1) {
            value /= 1024
            unit++
        }
        return value.toFixed(value >= 100 || unit === 0 ? 0 : 1) + " " + units[unit]
    }

    function uptimeText() {
        const u = sysInfo.uptime
        if (u.years > 0)
            return u.years + "y " + u.days + "d"
        if (u.days > 0)
            return u.days + "d " + u.hours + "h " + u.minutes + "m"
        if (u.hours > 0)
            return u.hours + "h " + u.minutes + "m"
        return u.minutes + "m"
    }

    // Vendors usually repeat themselves in the model name ("Apple" +
    // "Apple M1"), so only prefix the vendor when the name lacks it.
    function gpuText() {
        const vendor = sysInfo.gpu.vendor
        const name = sysInfo.gpu.name.trim()
        const knownVendor = vendor !== "" && vendor !== "Unknown"
        if (name === "")
            return knownVendor ? vendor : qsTr("Unknown")
        if (!knownVendor || name.toLowerCase().startsWith(vendor.toLowerCase()))
            return name
        return vendor + " " + name
    }

    // The address list holds every interface (VPNs, bridges, link-local), so
    // prefer a regular private LAN address and fall back to the first one.
    function primaryLocalIp() {
        const list = ipAddress.privateIpV4AddressList
        const lan = list.filter(a => /^(192\.168\.|10\.|172\.(1[6-9]|2\d|3[01])\.)/.test(a))
        if (lan.length > 0)
            return lan[0]
        const usable = list.filter(a => !a.startsWith("169.254.") && !a.startsWith("127."))
        return usable.length > 0 ? usable[0] : ""
    }

    // The backend reports "UNKNOWN" until (or unless) the lookup succeeds.
    function publicIp() {
        const ip = ipAddress.publicIpV4Address.trim()
        return ip === "UNKNOWN" ? "" : ip
    }

    function refreshVolumes() {
        const model = sysInfo.storage
        const out = []
        for (let i = 0; i < model.rowCount(); i++) {
            const idx = model.index(i, 0)
            const total = model.data(idx, Storage.StorageRole.BytesTotal)
            const isRoot = model.data(idx, Storage.StorageRole.IsRoot)
            // Mounted installer images and other read-only media are noise;
            // the macOS system volume is read-only too, but it is the root.
            if (total <= 0 || (model.data(idx, Storage.StorageRole.IsReadOnly) && !isRoot))
                continue
            const displayName = model.data(idx, Storage.StorageRole.DisplayName)
            out.push({
                "name": displayName !== "" ? displayName : model.data(idx, Storage.StorageRole.Name),
                "total": total,
                "available": model.data(idx, Storage.StorageRole.BytesAvailable),
                "isRoot": isRoot
            })
        }
        // System drive first, then the largest drives.
        out.sort((a, b) => (b.isRoot - a.isRoot) || (b.total - a.total))
        root.volumes = out.slice(0, root.maxVolumes)
    }

    SysInfo {
        id: sysInfo
    }

    IpAddress {
        id: ipAddress
    }

    Connections {
        target: sysInfo.storage
        function onModelReset() {
            root.refreshVolumes()
        }
        function onRowsInserted() {
            root.refreshVolumes()
        }
        function onDataChanged() {
            root.refreshVolumes()
        }
    }

    // Free space changes slowly.
    Timer {
        interval: 30000
        running: true
        repeat: true
        onTriggered: sysInfo.storage.refresh()
    }

    Component.onCompleted: refreshVolumes()

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(8)

            Label {
                text: qsTr("System")
                opacity: 0.6
                font.pixelSize: root.fontPx(12)
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Label {
                objectName: "uptimeLabel"
                text: qsTr("Up %1").arg(root.uptimeText())
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(16)

            LoadStat {
                objectName: "cpuStat"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                title: qsTr("CPU")
                value: sysInfo.cpu.usage
                detail: sysInfo.cpu.name !== "" ? sysInfo.cpu.name : qsTr("%1 threads").arg(sysInfo.cpu.threadCount)
            }
            LoadStat {
                objectName: "ramStat"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                title: qsTr("Memory")
                value: sysInfo.ram.usage
                detail: sysInfo.ram.totalPhysicalMemory > 0 ? root.formatBytes(sysInfo.ram.usedPhysicalMemory) + " / " + root.formatBytes(sysInfo.ram.totalPhysicalMemory) : ""
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(1, root.px(1))
            color: root.trackColor
        }

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: root.px(12)
            rowSpacing: root.px(6)

            MetaKey {
                text: qsTr("GPU")
            }
            Label {
                objectName: "gpuLabel"
                text: root.gpuText()
                font.pixelSize: root.fontPx(13)
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Repeater {
                model: root.volumes
                delegate: VolumeRow {
                    required property var modelData
                    required property int index
                    Layout.columnSpan: 2
                    Layout.fillWidth: true
                    keyText: index === 0 ? qsTr("Disk") : ""
                    volume: modelData
                }
            }

            MetaKey {
                text: qsTr("IP")
            }
            Label {
                objectName: "ipLabel"
                readonly property string localIp: root.primaryLocalIp()
                readonly property string publicIp: root.publicIp()
                text: {
                    if (localIp === "" && publicIp === "")
                        return qsTr("Offline")
                    if (publicIp === "")
                        return localIp
                    if (localIp === "")
                        return publicIp
                    return localIp + "  ·  " + publicIp
                }
                font.pixelSize: root.fontPx(13)
                elide: Text.ElideRight
                Layout.fillWidth: true
            }
        }

        Item {
            Layout.fillHeight: true
        }
    }

    component MetaKey: Label {
        opacity: 0.55
        font.pixelSize: root.fontPx(11)
        Layout.preferredWidth: root.px(40)
    }

    component Bar: Rectangle {
        id: bar
        property real fraction: 0
        property color fillColor: Material.accent

        implicitHeight: root.px(4)
        radius: height / 2
        color: root.trackColor

        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: bar.width * Math.max(0, Math.min(1, bar.fraction))
            radius: height / 2
            color: bar.fillColor
            Behavior on width {
                NumberAnimation {
                    duration: 400
                    easing.type: Easing.OutCubic
                }
            }
        }
    }

    component LoadStat: ColumnLayout {
        id: stat
        property string title
        // Percent, negative while unknown.
        property real value: -1
        property string detail

        spacing: root.px(4)

        Label {
            text: stat.title
            opacity: 0.6
            font.pixelSize: root.fontPx(12)
            font.weight: Font.DemiBold
        }
        Label {
            text: stat.value < 0 ? "–" : Math.round(stat.value) + "%"
            font.pixelSize: root.fontPx(28)
            font.weight: Font.Medium
        }
        Bar {
            Layout.fillWidth: true
            fraction: stat.value / 100
            fillColor: stat.value >= 90 ? root.warnColor : Material.accent
        }
        Label {
            text: stat.detail
            opacity: 0.55
            font.pixelSize: root.fontPx(11)
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
    }

    component VolumeRow: RowLayout {
        id: row
        property string keyText
        property var volume
        readonly property real used: volume.total > 0 ? (volume.total - volume.available) / volume.total : 0

        spacing: root.px(12)

        MetaKey {
            text: row.keyText
        }
        Label {
            text: row.volume.name
            font.pixelSize: root.fontPx(13)
            elide: Text.ElideRight
            Layout.preferredWidth: root.px(96)
        }
        Bar {
            Layout.fillWidth: true
            fraction: row.used
            fillColor: row.used >= 0.9 ? root.warnColor : Material.accent
        }
        Label {
            text: qsTr("%1 free").arg(root.formatBytes(row.volume.available))
            opacity: 0.55
            font.pixelSize: root.fontPx(11)
            horizontalAlignment: Text.AlignRight
            Layout.preferredWidth: root.px(64)
        }
    }
}
