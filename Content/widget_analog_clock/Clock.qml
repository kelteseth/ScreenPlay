// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material

// One city: an analog face drawn from plain items (no images, so it stays
// sharp at any size), plus the city name, its time and how far it is from
// local time.
Item {
    id: clock

    required property string city
    // Standard time offset from UTC, in minutes.
    required property int baseOffset
    // Daylight saving rule: "eu", "us" or "" for none.
    required property string dst
    required property date now

    readonly property int offset: baseOffset + (inDst(now) ? 60 : 0)
    // The city's wall clock, kept in the UTC fields so the machine's own
    // time zone never leaks in.
    readonly property date wall: new Date(now.getTime() + offset * 60000)
    readonly property int hours: wall.getUTCHours()
    readonly property int minutes: wall.getUTCMinutes()
    readonly property int seconds: wall.getUTCSeconds()
    readonly property bool night: hours < 6 || hours >= 20

    readonly property bool dark: Material.theme === Material.Dark
    readonly property color faceColor: night ? (dark ? "#0b0e14" : "#2a303d") : (dark ? "#252b37" : "#ffffff")
    readonly property color inkColor: (dark || night) ? "#e8ebf2" : "#1c2029"
    readonly property real faceSize: Math.max(1, Math.min(width * 0.8, height * 0.62))

    width: ListView.view ? ListView.view.width / Math.max(1, Math.floor(ListView.view.width / 180)) : 180
    height: ListView.view ? ListView.view.height : 260

    function nthSundayUtc(year, month, n, hourUtc) {
        const firstDay = new Date(Date.UTC(year, month, 1)).getUTCDay()
        const day = 1 + (7 - firstDay) % 7 + (n - 1) * 7
        return Date.UTC(year, month, day, hourUtc)
    }

    function lastSundayUtc(year, month, hourUtc) {
        const last = new Date(Date.UTC(year, month + 1, 0))
        return Date.UTC(year, month, last.getUTCDate() - last.getUTCDay(), hourUtc)
    }

    function inDst(date) {
        const t = date.getTime()
        const year = date.getUTCFullYear()
        if (dst === "eu")
            return t >= lastSundayUtc(year, 2, 1) && t < lastSundayUtc(year, 9, 1)
        if (dst === "us") {
            // 02:00 local standard time in March, 02:00 local daylight time in November.
            const start = nthSundayUtc(year, 2, 2, 2) - baseOffset * 60000
            const end = nthSundayUtc(year, 10, 1, 2) - (baseOffset + 60) * 60000
            return t >= start && t < end
        }
        return false
    }

    // "Today +6h", "Tomorrow +9h", or just "Today" for the local zone.
    function relativeLabel() {
        const localOffset = -now.getTimezoneOffset()
        const local = new Date(now.getTime() + localOffset * 60000)
        const days = Math.round((Date.UTC(wall.getUTCFullYear(), wall.getUTCMonth(), wall.getUTCDate()) - Date.UTC(local.getUTCFullYear(), local.getUTCMonth(), local.getUTCDate())) / 86400000)
        const day = days > 0 ? qsTr("Tomorrow") : days < 0 ? qsTr("Yesterday") : qsTr("Today")
        const diff = offset - localOffset
        if (diff === 0)
            return day
        const h = Math.floor(Math.abs(diff) / 60)
        const m = Math.abs(diff) % 60
        return day + "  " + (diff > 0 ? "+" : "−") + h + (m ? ":" + String(m).padStart(2, "0") : "") + "h"
    }

    Item {
        id: face

        width: clock.faceSize
        height: width
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.round((clock.height - clock.faceSize * 1.5) / 2)

        Rectangle {
            anchors.fill: parent
            anchors.margins: -border.width
            radius: width / 2
            color: "transparent"
            border.width: Math.max(1, face.width * 0.02)
            border.color: Qt.alpha(clock.inkColor, 0.12)
        }

        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: clock.faceColor

            Behavior on color {
                ColorAnimation {
                    duration: 600
                }
            }
        }

        Repeater {
            model: 60

            Item {
                id: tick

                required property int index
                readonly property bool major: index % 5 === 0

                anchors.fill: parent
                rotation: index * 6

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: face.width * 0.05
                    width: Math.max(1, face.width * (tick.major ? 0.022 : 0.009))
                    height: face.width * (tick.major ? 0.085 : 0.04)
                    radius: width / 2
                    color: clock.inkColor
                    opacity: tick.major ? 0.9 : 0.3
                    antialiasing: true
                }
            }
        }

        // Sun by day, crescent moon by night, under the hands.
        Item {
            width: face.width * 0.08
            height: width
            anchors.horizontalCenter: parent.horizontalCenter
            y: face.height * 0.68

            Rectangle {
                anchors.fill: parent
                radius: width / 2
                color: clock.night ? "#e8ebf2" : "#ffb300"
            }

            Rectangle {
                visible: clock.night
                width: parent.width
                height: width
                x: parent.width * 0.32
                y: -parent.width * 0.18
                radius: width / 2
                color: clock.faceColor
            }
        }

        Hand {
            length: 0.27
            thickness: 0.05
            color: clock.inkColor
            angle: (clock.hours % 12) * 30 + clock.minutes * 0.5
        }

        Hand {
            length: 0.4
            thickness: 0.034
            color: clock.inkColor
            angle: clock.minutes * 6 + clock.seconds * 0.1
        }

        Hand {
            length: 0.43
            tail: 0.1
            thickness: 0.014
            color: Material.accent
            angle: clock.seconds * 6
        }

        Rectangle {
            anchors.centerIn: parent
            width: face.width * 0.06
            height: width
            radius: width / 2
            color: Material.accent
            border.width: Math.max(1, face.width * 0.012)
            border.color: clock.faceColor
        }
    }

    Column {
        anchors.top: face.bottom
        anchors.topMargin: clock.faceSize * 0.1
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: clock.faceSize * 0.02

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: clock.city
            color: Material.foreground
            font.pixelSize: Math.max(1, Math.round(clock.faceSize * 0.11))
            font.weight: Font.DemiBold
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: Qt.formatTime(new Date(2000, 0, 1, clock.hours, clock.minutes), Qt.locale().timeFormat(Locale.ShortFormat))
            color: Material.foreground
            opacity: 0.85
            font.pixelSize: Math.max(1, Math.round(clock.faceSize * 0.095))
        }

        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: clock.relativeLabel()
            color: Material.foreground
            opacity: 0.5
            font.pixelSize: Math.max(1, Math.round(clock.faceSize * 0.07))
        }
    }

    // A hand pivoting on the face centre. length and tail are fractions of
    // the face width, measured from the centre.
    component Hand: Rectangle {
        id: hand

        property real length
        property real tail: 0.06
        property real thickness
        property real angle

        width: Math.max(1, face.width * thickness)
        height: face.width * (length + tail)
        radius: width / 2
        antialiasing: true
        x: (face.width - width) / 2
        y: face.height / 2 - face.width * length
        transform: Rotation {
            origin.x: hand.width / 2
            origin.y: face.width * hand.length
            angle: hand.angle

            Behavior on angle {
                SpringAnimation {
                    spring: 3
                    damping: 0.3
                    modulus: 360
                }
            }
        }
    }
}
