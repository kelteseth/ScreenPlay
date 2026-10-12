// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Layouts

// Month calendar with ISO week numbers. Click the arrows to page through
// months, click the title to jump back to today.
//
// Built from plain Repeaters on purpose: QtQuick.Controls' MonthGrid,
// DayOfWeekRow and WeekNumberColumn lay out only part of the month when they
// are created by an asynchronous Loader, which is how ScreenPlayWidget loads
// every widget.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 360
    readonly property real designHeight: 340
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property date today: new Date()
    property int shownMonth: today.getMonth()
    property int shownYear: today.getFullYear()

    // Qt.DayOfWeek runs Monday = 1 .. Sunday = 7, Date.getDay() Sunday = 0 .. 6.
    readonly property int firstWeekday: Qt.locale().firstDayOfWeek % 7
    // Six rows always fit a month; the first starts on the locale's first
    // weekday on or before the 1st.
    readonly property date gridStart: {
        const first = new Date(shownYear, shownMonth, 1)
        const offset = (first.getDay() - firstWeekday + 7) % 7
        return new Date(shownYear, shownMonth, 1 - offset)
    }

    implicitWidth: designWidth
    implicitHeight: designHeight

    function showOffset(months) {
        const d = new Date(root.shownYear, root.shownMonth + months, 1)
        root.shownMonth = d.getMonth()
        root.shownYear = d.getFullYear()
    }

    function cellDate(index) {
        return new Date(gridStart.getFullYear(), gridStart.getMonth(), gridStart.getDate() + index)
    }

    // ISO 8601: a week belongs to the year its Thursday falls in.
    function isoWeek(rowStart) {
        const thursday = new Date(rowStart.getFullYear(), rowStart.getMonth(), rowStart.getDate() + (4 - rowStart.getDay() + 7) % 7)
        const yearStart = new Date(thursday.getFullYear(), 0, 1)
        return Math.floor(Math.round((thursday - yearStart) / 86400000) / 7) + 1
    }

    function sameDay(a, b) {
        return a.getDate() === b.getDate() && a.getMonth() === b.getMonth() && a.getFullYear() === b.getFullYear()
    }

    // Keeps the today highlight right when the widget runs past midnight.
    Timer {
        interval: 60000
        running: true
        repeat: true
        onTriggered: {
            const now = new Date()
            if (!root.sameDay(now, root.today))
                root.today = now
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#12151c"
        radius: Math.round(12 * root.scaleFactor)
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(18 * root.scaleFactor)
        spacing: Math.round(8 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true

            NavArrow {
                text: "‹"
                onClicked: root.showOffset(-1)
            }
            Text {
                objectName: "calendarTitle"
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: new Date(root.shownYear, root.shownMonth, 1).toLocaleDateString(Qt.locale(), "MMMM yyyy")
                color: "white"
                font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
                font.weight: Font.DemiBold
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.shownMonth = root.today.getMonth()
                        root.shownYear = root.today.getFullYear()
                    }
                }
            }
            NavArrow {
                text: "›"
                onClicked: root.showOffset(1)
            }
        }

        // A week-number column plus seven day columns, and a header row plus
        // six week rows, all the same height.
        Item {
            id: body
            Layout.fillWidth: true
            Layout.fillHeight: true

            readonly property real weekColumnWidth: Math.round(26 * root.scaleFactor)
            readonly property real cellWidth: (width - weekColumnWidth) / 7
            readonly property real cellHeight: height / 7

            Repeater {
                model: 7
                delegate: Text {
                    required property int index
                    x: body.weekColumnWidth + index * body.cellWidth
                    width: body.cellWidth
                    height: body.cellHeight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: Qt.locale().dayName((root.firstWeekday + index) % 7, Locale.ShortFormat)
                    color: "#88ffffff"
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
            }

            Repeater {
                model: 6
                delegate: Text {
                    required property int index
                    y: (index + 1) * body.cellHeight
                    width: body.weekColumnWidth
                    height: body.cellHeight
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    text: root.isoWeek(root.cellDate(index * 7))
                    color: "#55ffffff"
                    font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                }
            }

            Repeater {
                model: 42
                delegate: Item {
                    id: cell
                    required property int index
                    readonly property date date: root.cellDate(index)
                    readonly property bool isToday: root.sameDay(date, root.today)

                    x: body.weekColumnWidth + (index % 7) * body.cellWidth
                    y: (Math.floor(index / 7) + 1) * body.cellHeight
                    width: body.cellWidth
                    height: body.cellHeight

                    Rectangle {
                        anchors.centerIn: parent
                        width: Math.min(parent.width, parent.height) * 0.9
                        height: width
                        radius: width / 2
                        color: "#ff8f00"
                        visible: cell.isToday
                    }
                    Text {
                        anchors.centerIn: parent
                        text: cell.date.getDate()
                        color: cell.isToday ? "#12151c" : (cell.date.getMonth() === root.shownMonth ? "white" : "#44ffffff")
                        font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
                        font.weight: cell.isToday ? Font.Bold : Font.Normal
                    }
                }
            }
        }
    }

    component NavArrow: Text {
        signal clicked

        color: "#cfd8e3"
        font.pixelSize: Math.max(1, Math.round(26 * root.scaleFactor))
        Layout.preferredWidth: Math.round(28 * root.scaleFactor)
        horizontalAlignment: Text.AlignHCenter
        MouseArea {
            anchors.fill: parent
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }
}
