// SPDX-License-Identifier: BSD-3-Clause
import QtCore
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Controls
import ScreenPlayWeather

// Sunrise, sunset, day length and the moon phase. ScreenPlayWeather is only
// used to turn the city name into coordinates; everything else is computed
// locally with the standard sunrise equation, so nothing is fetched per day.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 420
    readonly property real designHeight: 300
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property date now: new Date()
    readonly property bool located: geo.latitude !== 0 || geo.longtitude !== 0
    readonly property var sun: located ? sunTimes(now, geo.latitude, geo.longtitude) : null
    readonly property var moon: moonPhase(now)

    readonly property bool dark: Material.theme === Material.Dark

    implicitWidth: designWidth
    implicitHeight: designHeight

    function toJulian(date) {
        return date.getTime() / 86400000 + 2440587.5
    }

    function fromJulian(j) {
        return new Date((j - 2440587.5) * 86400000)
    }

    // https://en.wikipedia.org/wiki/Sunrise_equation. sunrise and sunset stay
    // null during polar day or night.
    function sunTimes(date, latitude, longitude) {
        const j2000 = 2451545
        const rad = Math.PI / 180
        // Anchored at local noon so the nearest solar noon is always today's,
        // not tomorrow's once the evening passes the halfway point.
        const localNoon = new Date(date.getFullYear(), date.getMonth(), date.getDate(), 12)
        const n = Math.round(toJulian(localNoon) - j2000 - 0.0009 + longitude / 360)
        const meanNoon = j2000 + 0.0009 - longitude / 360 + n
        const anomaly = (357.5291 + 0.98560028 * (meanNoon - j2000)) % 360
        const m = anomaly * rad
        const center = 1.9148 * Math.sin(m) + 0.02 * Math.sin(2 * m) + 0.0003 * Math.sin(3 * m)
        const lambda = ((anomaly + center + 180 + 102.9372) % 360) * rad
        const transit = meanNoon + 0.0053 * Math.sin(m) - 0.0069 * Math.sin(2 * lambda)
        const declination = Math.asin(Math.sin(lambda) * Math.sin(23.4397 * rad))
        const phi = latitude * rad
        const cosHourAngle = (Math.sin(-0.833 * rad) - Math.sin(phi) * Math.sin(declination)) / (Math.cos(phi) * Math.cos(declination))

        const result = {
            "noon": fromJulian(transit),
            "sunrise": null,
            "sunset": null,
            "polarDay": cosHourAngle < -1,
            "polarNight": cosHourAngle > 1
        }
        if (result.polarDay || result.polarNight)
            return result
        const hourAngle = Math.acos(cosHourAngle) / rad
        result.sunrise = fromJulian(transit - hourAngle / 360)
        result.sunset = fromJulian(transit + hourAngle / 360)
        return result
    }

    function moonPhase(date) {
        const synodicMonth = 29.530588853
        // Reference new moon: 2000-01-06 18:14 UTC.
        const age = ((toJulian(date) - 2451550.26) % synodicMonth + synodicMonth) % synodicMonth
        const phase = age / synodicMonth
        const names = ["New moon", "Waxing crescent", "First quarter", "Waxing gibbous", "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"]
        return {
            "phase": phase,
            "illumination": (1 - Math.cos(2 * Math.PI * phase)) / 2,
            "name": names[Math.round(phase * 8) % 8]
        }
    }

    function timeText(date) {
        return date ? date.toLocaleTimeString(Qt.locale(), Locale.ShortFormat) : "—"
    }

    function dayLengthText() {
        if (!sun)
            return ""
        if (sun.polarDay)
            return "Sun does not set today"
        if (sun.polarNight)
            return "Sun does not rise today"
        const minutes = Math.round((sun.sunset - sun.sunrise) / 60000)
        return Math.floor(minutes / 60) + "h " + (minutes % 60) + "m of daylight"
    }

    Settings {
        id: settings
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/widget_sun_moon.ini"
        property string city: ""
    }

    ScreenPlayWeather {
        id: geo
        Component.onCompleted: {
            if (settings.city !== "")
                city = settings.city
        }
    }

    Timer {
        interval: 60000
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(20 * root.scaleFactor)
        spacing: Math.round(10 * root.scaleFactor)

        TextField {
            objectName: "sunMoonCity"
            Layout.fillWidth: true
            placeholderText: "Enter your city"
            text: settings.city
            font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
            onEditingFinished: {
                settings.city = text
                geo.city = text
            }
        }

        // The sun's path from sunrise to sunset, with its current position.
        Canvas {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.located

            readonly property real progress: {
                if (!root.sun)
                    return -1
                if (!root.sun.sunrise)
                    return root.sun.polarDay ? 0.5 : -1
                return (root.now - root.sun.sunrise) / (root.sun.sunset - root.sun.sunrise)
            }
            onProgressChanged: requestPaint()
            readonly property bool dark: root.dark
            onDarkChanged: requestPaint()
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()

            onPaint: {
                const ctx = getContext("2d")
                ctx.reset()
                const radius = Math.min(width / 2, height) * 0.9
                const cx = width / 2
                const cy = height - 2
                ctx.lineWidth = Math.max(1, 2 * root.scaleFactor)
                ctx.strokeStyle = root.dark ? "#33ffffff" : "#33000000"
                ctx.beginPath()
                ctx.arc(cx, cy, radius, Math.PI, 2 * Math.PI)
                ctx.stroke()
                if (progress > 0) {
                    ctx.strokeStyle = "#ff8f00"
                    ctx.beginPath()
                    ctx.arc(cx, cy, radius, Math.PI, Math.PI + Math.PI * Math.min(progress, 1))
                    ctx.stroke()
                }
                if (progress >= 0 && progress <= 1) {
                    const angle = Math.PI + Math.PI * progress
                    ctx.fillStyle = "#ffc947"
                    ctx.beginPath()
                    ctx.arc(cx + radius * Math.cos(angle), cy + radius * Math.sin(angle), Math.max(3, 8 * root.scaleFactor), 0, 2 * Math.PI)
                    ctx.fill()
                }
            }
        }

        Row {
            id: sunValues
            Layout.fillWidth: true
            visible: root.located
            SunValue {
                width: sunValues.width / 3
                label: "Sunrise"
                value: root.timeText(root.sun ? root.sun.sunrise : null)
            }
            SunValue {
                width: sunValues.width / 3
                label: "Noon"
                value: root.timeText(root.sun ? root.sun.noon : null)
            }
            SunValue {
                width: sunValues.width / 3
                label: "Sunset"
                value: root.timeText(root.sun ? root.sun.sunset : null)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Math.round(12 * root.scaleFactor)

            // Lit half of the disc (right while waxing, left while waning),
            // closed by the terminator: a half ellipse whose x radius runs from
            // r (new moon, nothing lit) through 0 (quarter) to -r (full moon).
            Canvas {
                Layout.preferredWidth: Math.round(34 * root.scaleFactor)
                Layout.preferredHeight: Layout.preferredWidth
                readonly property real phase: root.moon.phase
                onPhaseChanged: requestPaint()
                readonly property bool dark: root.dark
                onDarkChanged: requestPaint()
                onWidthChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.reset()
                    const r = width / 2
                    ctx.translate(r, r)
                    ctx.fillStyle = root.dark ? "#2a303c" : "#d5d9e0"
                    ctx.beginPath()
                    ctx.arc(0, 0, r, 0, 2 * Math.PI)
                    ctx.fill()

                    if (phase >= 0.5)
                        ctx.scale(-1, 1)
                    const k = r * Math.cos(2 * Math.PI * phase)
                    ctx.fillStyle = root.dark ? "#e8e4d8" : "#f2c94c"
                    ctx.beginPath()
                    ctx.arc(0, 0, r, -Math.PI / 2, Math.PI / 2, false)
                    const steps = 32
                    for (let i = 0; i <= steps; ++i) {
                        const t = Math.PI / 2 - Math.PI * i / steps
                        ctx.lineTo(k * Math.cos(t), r * Math.sin(t))
                    }
                    ctx.closePath()
                    ctx.fill()
                }
            }

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 0
                Text {
                    text: root.moon.name
                    color: Material.foreground
                    font.pixelSize: Math.max(1, Math.round(15 * root.scaleFactor))
                }
                Text {
                    text: Math.round(root.moon.illumination * 100) + "% illuminated"
                    color: Material.secondaryTextColor
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
            }

            Text {
                visible: root.located
                text: root.dayLengthText()
                color: Material.secondaryTextColor
                font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
            }
        }
    }

    component SunValue: Column {
        property alias label: labelText.text
        property alias value: valueText.text
        Text {
            id: valueText
            anchors.horizontalCenter: parent.horizontalCenter
            color: Material.foreground
            font.pixelSize: Math.max(1, Math.round(18 * root.scaleFactor))
        }
        Text {
            id: labelText
            anchors.horizontalCenter: parent.horizontalCenter
            color: Material.secondaryTextColor
            font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
        }
    }
}
