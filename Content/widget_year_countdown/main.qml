// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material

// How much is left of the current hour, day, week, month and year. Every row
// binds to one `now` property, so a single timer keeps them all in step.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 280
    readonly property real designHeight: 228
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property date now: new Date()

    readonly property date hourStart: new Date(now.getFullYear(), now.getMonth(), now.getDate(), now.getHours())
    readonly property date dayStart: new Date(now.getFullYear(), now.getMonth(), now.getDate())
    // Qt.DayOfWeek runs Monday = 1 .. Sunday = 7, Date.getDay() Sunday = 0 .. 6.
    readonly property date weekStart: {
        const offset = (now.getDay() - Qt.locale().firstDayOfWeek % 7 + 7) % 7
        return new Date(now.getFullYear(), now.getMonth(), now.getDate() - offset)
    }
    readonly property date monthStart: new Date(now.getFullYear(), now.getMonth(), 1)
    readonly property date yearStart: new Date(now.getFullYear(), 0, 1)

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    // Share of [start, end) already gone, 0..1.
    function elapsed(start, end) {
        return Math.max(0, Math.min(1, (now - start) / (end - start)))
    }

    Timer {
        interval: 1000
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(10)

        CountdownRow {
            readonly property date end: new Date(root.hourStart.getTime() + 3600000)
            value: Math.ceil((end - root.now) / 60000)
            label: value === 1 ? qsTr("minute left this hour") : qsTr("minutes left this hour")
            progress: root.elapsed(root.hourStart, end)
        }
        CountdownRow {
            readonly property date end: new Date(root.dayStart.getFullYear(), root.dayStart.getMonth(), root.dayStart.getDate() + 1)
            value: Math.floor((end - root.now) / 3600000)
            label: value === 1 ? qsTr("hour left today") : qsTr("hours left today")
            progress: root.elapsed(root.dayStart, end)
        }
        CountdownRow {
            readonly property date end: new Date(root.weekStart.getFullYear(), root.weekStart.getMonth(), root.weekStart.getDate() + 7)
            // Whole days after today, matching the month and year rows.
            value: Math.round((end - root.dayStart) / 86400000) - 1
            label: value === 1 ? qsTr("day left this week") : qsTr("days left this week")
            progress: root.elapsed(root.weekStart, end)
        }
        CountdownRow {
            readonly property date end: new Date(root.now.getFullYear(), root.now.getMonth() + 1, 1)
            value: Math.round((end - root.dayStart) / 86400000) - 1
            label: (value === 1 ? qsTr("day left in %1") : qsTr("days left in %1")).arg(Qt.locale().standaloneMonthName(root.now.getMonth(), Locale.LongFormat))
            progress: root.elapsed(root.monthStart, end)
        }
        CountdownRow {
            readonly property date end: new Date(root.now.getFullYear() + 1, 0, 1)
            value: Math.round((end - root.dayStart) / 86400000) - 1
            label: (value === 1 ? qsTr("day left in %1") : qsTr("days left in %1")).arg(root.now.getFullYear())
            progress: root.elapsed(root.yearStart, end)
        }

        Item {
            Layout.fillHeight: true
        }
    }

    // Bold remaining value, what it counts, and how much of the span is gone.
    component CountdownRow: ColumnLayout {
        id: row
        property int value: 0
        property string label
        property real progress: 0

        Layout.fillWidth: true
        spacing: root.px(4)

        RowLayout {
            Layout.fillWidth: true
            spacing: root.px(6)

            Text {
                Layout.alignment: Qt.AlignBaseline
                text: row.value
                color: Material.foreground
                font.pixelSize: root.px(16)
                font.weight: Font.DemiBold
                font.features: {
                    "tnum": 1
                }
            }
            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBaseline
                text: row.label
                color: Qt.alpha(Material.foreground, 0.6)
                font.pixelSize: root.px(12)
                elide: Text.ElideRight
            }
            Text {
                Layout.alignment: Qt.AlignBaseline
                text: Math.floor(row.progress * 100) + "%"
                color: Qt.alpha(Material.foreground, 0.55)
                font.pixelSize: root.px(11)
                font.features: {
                    "tnum": 1
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(4)
            radius: height / 2
            color: Qt.alpha(Material.foreground, 0.1)

            Rectangle {
                width: parent.width * row.progress
                height: parent.height
                radius: height / 2
                color: Material.accent
            }
        }
    }
}
