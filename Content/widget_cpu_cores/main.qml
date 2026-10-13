// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlaySysInfo

// Per-core CPU load. SysInfo.cpu.perCoreUsage is a list with one entry per
// logical processor, so a Repeater gives a live bar chart without any
// per-frame work in QML.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 340
    readonly property real designHeight: 200
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    readonly property int coreCount: sys.cpu.perCoreUsage.length
    readonly property color trackColor: Qt.alpha(Material.foreground, 0.1)
    readonly property color hotColor: Material.color(Material.Red, Material.theme === Material.Dark ? Material.Shade300 : Material.Shade600)
    // The first load sample needs a full tick, so wait a moment before
    // calling per-core data unavailable.
    property bool settled: false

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

    SysInfo {
        id: sys
    }

    Timer {
        interval: 3000
        running: true
        onTriggered: root.settled = true
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(12)

            ColumnLayout {
                Layout.fillWidth: true
                spacing: root.px(2)

                Label {
                    text: qsTr("CPU")
                    opacity: 0.6
                    font.pixelSize: root.fontPx(12)
                    font.weight: Font.DemiBold
                }
                Label {
                    objectName: "cpuNameLabel"
                    text: sys.cpu.name !== "" ? sys.cpu.name : qsTr("Processor")
                    font.pixelSize: root.fontPx(13)
                    elide: Text.ElideRight
                    Layout.fillWidth: true
                }
            }
            Label {
                objectName: "cpuTotalLabel"
                text: Math.round(sys.cpu.usage) + "%"
                color: root.loadColor(sys.cpu.usage)
                font.pixelSize: root.fontPx(28)
                font.weight: Font.Medium
                Layout.alignment: Qt.AlignBottom
            }
        }

        Item {
            id: chart
            // Columns shrink with the core count; labels only fit while the
            // columns are wide enough to hold them.
            readonly property real gap: root.coreCount > 0 ? Math.min(root.px(6), width / root.coreCount * 0.3) : 0
            readonly property real columnWidth: root.coreCount > 0 ? (width - gap * (root.coreCount - 1)) / root.coreCount : 0
            readonly property bool showPercent: columnWidth >= root.px(22)
            readonly property bool showIndex: columnWidth >= root.px(12)

            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.coreCount > 0

            Row {
                anchors.fill: parent
                spacing: chart.gap

                Repeater {
                    // Use the core count (stable) as the model so delegates
                    // persist across updates and the bars animate from their
                    // last value instead of being recreated at 0 every tick.
                    model: root.coreCount
                    delegate: ColumnLayout {
                        id: core
                        required property int index
                        readonly property real usage: sys.cpu.perCoreUsage[index] ?? 0

                        width: chart.columnWidth
                        height: chart.height
                        spacing: root.px(4)

                        Label {
                            text: Math.round(core.usage)
                            visible: chart.showPercent
                            opacity: 0.6
                            font.pixelSize: root.fontPx(10)
                            font.features: {
                                "tnum": 1
                            }
                            Layout.alignment: Qt.AlignHCenter
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            radius: Math.min(width / 2, root.px(3))
                            color: root.trackColor

                            Rectangle {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.bottom: parent.bottom
                                height: Math.max(parent.radius * 2, parent.height * Math.min(1, core.usage / 100))
                                radius: parent.radius
                                color: root.loadColor(core.usage)
                                Behavior on height {
                                    NumberAnimation {
                                        duration: 250
                                        easing.type: Easing.OutQuad
                                    }
                                }
                            }
                        }
                        Label {
                            text: core.index + 1
                            visible: chart.showIndex
                            opacity: 0.55
                            font.pixelSize: root.fontPx(10)
                            Layout.alignment: Qt.AlignHCenter
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.coreCount === 0
            spacing: root.px(4)

            Item {
                Layout.fillHeight: true
            }
            Label {
                objectName: "cpuCoresEmptyLabel"
                text: root.settled ? qsTr("Per-core load unavailable") : qsTr("Reading CPU load…")
                opacity: 0.6
                font.pixelSize: root.fontPx(13)
                Layout.alignment: Qt.AlignHCenter
            }
            Label {
                visible: root.settled
                text: qsTr("This system does not report load per core")
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
                Layout.alignment: Qt.AlignHCenter
            }
            Item {
                Layout.fillHeight: true
            }
        }
    }
}
