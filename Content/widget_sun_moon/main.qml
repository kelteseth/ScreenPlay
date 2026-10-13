// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Shapes
import ScreenPlayWeather

// Sunrise, sunset, day length and the moon phase. ScreenPlayWeather is only
// used to turn the city name into coordinates; everything else is computed
// locally with the standard sunrise equation, so nothing is fetched per day.
// The moon phase needs no location and is shown even without a city.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 360
    readonly property real designHeight: 240
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property date now: new Date()
    readonly property bool located: geo.latitude !== 0 || geo.longtitude !== 0
    readonly property var sun: located ? sunTimes(now, geo.latitude, geo.longtitude) : null
    readonly property var moon: moonPhase(now)
    property bool editingCity: false
    property bool notFound: false

    // Follows the host's theme, including the System setting.
    readonly property bool dark: Material.foreground.hslLightness > 0.5

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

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
        const names = [qsTr("New moon"), qsTr("Waxing crescent"), qsTr("First quarter"), qsTr("Waxing gibbous"), qsTr("Full moon"), qsTr("Waning gibbous"), qsTr("Last quarter"), qsTr("Waning crescent")]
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
            return qsTr("24h")
        if (sun.polarNight)
            return qsTr("0h")
        const minutes = Math.round((sun.sunset - sun.sunrise) / 60000)
        return Math.floor(minutes / 60) + "h " + (minutes % 60) + "m"
    }

    function loadCity(city) {
        root.notFound = false
        // Drop the previous city's coordinates so its times are not shown
        // while the new name is being looked up.
        geo.latitude = 0
        geo.longtitude = 0
        if (city === "")
            return
        if (geo.city === city)
            geo.city = ""
        geo.city = city
        lookupTimeout.restart()
    }

    function commitCity(text) {
        root.editingCity = false
        const city = text.trim()
        if (city === "" || city === settings.city)
            return
        settings.city = city
        root.loadCity(city)
    }

    Settings {
        id: settings
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/widget_sun_moon.ini"
        property string city: ""
    }

    ScreenPlayWeather {
        id: geo
    }

    // The geocoder reports nothing for an unknown city, it just never
    // delivers coordinates.
    Timer {
        id: lookupTimeout
        interval: 15000
        onTriggered: root.notFound = !root.located
    }

    Timer {
        interval: 60000
        running: true
        repeat: true
        onTriggered: root.now = new Date()
    }

    Component.onCompleted: loadCity(settings.city)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        // City (click to edit) and today's date.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(20)

            Text {
                objectName: "sunMoonCityLabel"
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width - dateText.width - root.px(12))
                visible: !root.editingCity
                text: settings.city !== "" ? settings.city : qsTr("Sun & Moon")
                elide: Text.ElideRight
                color: Material.foreground
                opacity: cityArea.containsMouse ? 0.9 : 0.6
                font.pixelSize: root.fontPx(13)
                font.weight: Font.DemiBold
                font.underline: cityArea.containsMouse

                MouseArea {
                    id: cityArea
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.editingCity = true
                }
            }

            CityInput {
                anchors.left: parent.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                width: parent.width - dateText.width - root.px(12)
                visible: root.editingCity
            }

            Text {
                id: dateText
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                text: root.now.toLocaleDateString(Qt.locale(), "ddd d MMM")
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(12)
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: root.px(16)

            // Sun: the arc once located, otherwise a short status. The
            // preferred widths split the row 60 / 40 with the moon; a plain
            // Item has no implicit width and would otherwise get nothing.
            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 3

                SunPath {
                    anchors.fill: parent
                    visible: root.located
                }

                StateMessage {
                    anchors.fill: parent
                    visible: !root.located && settings.city === ""
                    title: qsTr("Sunrise & sunset")
                    hint: qsTr("Set your city to see them")
                    actionText: root.editingCity ? "" : qsTr("Set city")
                    actionObjectName: "sunMoonSetCity"
                    onActionTriggered: root.editingCity = true
                }

                StateMessage {
                    anchors.fill: parent
                    visible: !root.located && settings.city !== ""
                    busy: !root.notFound
                    title: root.notFound ? qsTr("City not found") : qsTr("Finding city…")
                    hint: root.notFound ? qsTr("Check the name or your connection") : ""
                    actionText: root.notFound ? qsTr("Try again") : ""
                    actionObjectName: "sunMoonRetry"
                    onActionTriggered: root.loadCity(settings.city)
                }
            }

            Rectangle {
                Layout.fillHeight: true
                Layout.preferredWidth: Math.max(1, root.px(1))
                color: Qt.alpha(Material.foreground, 0.1)
            }

            // Moon.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 2
                spacing: root.px(4)

                Item {
                    Layout.fillHeight: true
                }
                MoonDisc {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: root.px(52)
                    Layout.preferredHeight: root.px(52)
                    Layout.bottomMargin: root.px(8)
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: root.moon.name
                    wrapMode: Text.WordWrap
                    color: Material.foreground
                    font.pixelSize: root.fontPx(13)
                    font.weight: Font.Medium
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    text: qsTr("%1% lit").arg(Math.round(root.moon.illumination * 100))
                    color: Material.foreground
                    opacity: 0.55
                    font.pixelSize: root.fontPx(12)
                    font.features: {
                        "tnum": 1
                    }
                }
                Item {
                    Layout.fillHeight: true
                }
            }
        }
    }

    // The sun's path from sunrise to sunset with its current position, and
    // sunrise / day length / sunset underneath.
    component SunPath: ColumnLayout {
        spacing: root.px(8)

        Item {
            id: arcArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            readonly property real progress: {
                if (!root.sun)
                    return -1
                if (!root.sun.sunrise)
                    return root.sun.polarDay ? 0.5 : -1
                return (root.now - root.sun.sunrise) / (root.sun.sunset - root.sun.sunrise)
            }
            readonly property real dotRadius: root.px(6)
            readonly property real radius: Math.max(1, Math.min(width / 2 - dotRadius * 2, height - dotRadius * 2))
            readonly property real cx: width / 2
            readonly property real cy: height - Math.max(1, root.px(1))
            readonly property real lineWidth: Math.max(1, root.px(2))

            Shape {
                id: arcShape

                // ShapePath is not an Item, so Material's attached theme does
                // not reach it; read the colours here instead.
                readonly property color foreground: Material.foreground
                readonly property color accent: Material.accent

                anchors.fill: parent
                preferredRendererType: Shape.CurveRenderer

                // Horizon.
                ShapePath {
                    strokeColor: Qt.alpha(arcShape.foreground, 0.1)
                    strokeWidth: Math.max(1, root.px(1))
                    fillColor: "transparent"
                    startX: 0
                    startY: arcArea.cy
                    PathLine {
                        x: arcArea.width
                        y: arcArea.cy
                    }
                }
                ShapePath {
                    strokeColor: Qt.alpha(arcShape.foreground, 0.15)
                    strokeWidth: arcArea.lineWidth
                    strokeStyle: ShapePath.DashLine
                    dashPattern: [2, 3]
                    fillColor: "transparent"
                    PathAngleArc {
                        centerX: arcArea.cx
                        centerY: arcArea.cy
                        radiusX: arcArea.radius
                        radiusY: arcArea.radius
                        startAngle: 180
                        sweepAngle: 180
                    }
                }
                // The part of the day already passed.
                ShapePath {
                    strokeColor: arcArea.progress > 0 ? arcShape.accent : "transparent"
                    strokeWidth: arcArea.lineWidth
                    fillColor: "transparent"
                    capStyle: ShapePath.RoundCap
                    PathAngleArc {
                        centerX: arcArea.cx
                        centerY: arcArea.cy
                        radiusX: arcArea.radius
                        radiusY: arcArea.radius
                        startAngle: 180
                        sweepAngle: 180 * Math.max(0, Math.min(arcArea.progress, 1))
                    }
                }
            }

            Rectangle {
                readonly property real angle: Math.PI + Math.PI * arcArea.progress
                visible: arcArea.progress >= 0 && arcArea.progress <= 1
                x: arcArea.cx + arcArea.radius * Math.cos(angle) - width / 2
                y: arcArea.cy + arcArea.radius * Math.sin(angle) - height / 2
                width: arcArea.dotRadius * 2
                height: width
                radius: width / 2
                color: Material.accent
                border.width: root.px(3)
                border.color: Qt.alpha(Material.accent, 0.3)
            }

            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.bottom: parent.bottom
                anchors.bottomMargin: root.px(6)
                text: qsTr("Noon %1").arg(root.timeText(root.sun ? root.sun.noon : null))
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: root.fontPx(11)
                font.features: {
                    "tnum": 1
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 0
            SunValue {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                alignment: Text.AlignLeft
                label: qsTr("Sunrise")
                value: root.timeText(root.sun ? root.sun.sunrise : null)
            }
            SunValue {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                alignment: Text.AlignHCenter
                label: root.sun && root.sun.polarDay ? qsTr("Polar day") : root.sun && root.sun.polarNight ? qsTr("Polar night") : qsTr("Daylight")
                value: root.dayLengthText()
            }
            SunValue {
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                alignment: Text.AlignRight
                label: qsTr("Sunset")
                value: root.timeText(root.sun ? root.sun.sunset : null)
            }
        }
    }

    component SunValue: ColumnLayout {
        id: sunValue
        property alias label: labelText.text
        property alias value: valueText.text
        property int alignment: Text.AlignHCenter
        spacing: 0
        Text {
            id: valueText
            Layout.fillWidth: true
            horizontalAlignment: sunValue.alignment
            color: Material.foreground
            font.pixelSize: root.fontPx(15)
            font.weight: Font.Medium
            font.features: {
                "tnum": 1
            }
        }
        Text {
            id: labelText
            Layout.fillWidth: true
            horizontalAlignment: sunValue.alignment
            color: Material.foreground
            opacity: 0.55
            font.pixelSize: root.fontPx(11)
        }
    }

    // Lit half of the disc (right while waxing, left while waning), closed by
    // the terminator: a half ellipse whose x radius runs from r (new moon,
    // nothing lit) through 0 (quarter) to -r (full moon).
    component MoonDisc: Canvas {
        readonly property real phase: root.moon.phase
        readonly property bool dark: root.dark
        onPhaseChanged: requestPaint()
        onDarkChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const r = width / 2
            ctx.translate(r, r)
            ctx.fillStyle = dark ? "#2a303c" : "#d5d9e0"
            ctx.beginPath()
            ctx.arc(0, 0, r, 0, 2 * Math.PI)
            ctx.fill()

            if (phase >= 0.5)
                ctx.scale(-1, 1)
            const k = r * Math.cos(2 * Math.PI * phase)
            ctx.fillStyle = dark ? "#e8e4d8" : "#f2c94c"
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

    // Compact inline editor: Enter or leaving the field saves, Escape cancels.
    component CityInput: Item {
        onVisibleChanged: {
            if (visible) {
                input.cancelled = false
                input.text = settings.city
                input.selectAll()
                input.forceActiveFocus()
            }
        }

        TextInput {
            id: input
            objectName: "sunMoonCity"
            property bool cancelled: false
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            color: Material.foreground
            selectionColor: Qt.alpha(Material.accent, 0.4)
            selectedTextColor: Material.foreground
            font.pixelSize: root.fontPx(13)
            font.weight: Font.DemiBold
            clip: true
            Keys.onEscapePressed: {
                cancelled = true
                root.editingCity = false
            }
            onEditingFinished: {
                if (!cancelled && root.editingCity)
                    root.commitCity(text)
            }

            Text {
                anchors.fill: parent
                visible: input.text === ""
                text: qsTr("Your city")
                color: Material.foreground
                opacity: 0.4
                font: input.font
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: Math.max(1, root.px(1))
            color: Material.accent
        }
    }

    // Centred status line with an optional hint and a text action.
    component StateMessage: ColumnLayout {
        id: message
        property alias title: titleText.text
        property alias hint: hintText.text
        property alias actionText: actionLabel.text
        property alias actionObjectName: actionLabel.objectName
        property bool busy: false
        signal actionTriggered

        spacing: root.px(4)

        Item {
            Layout.fillHeight: true
        }
        BusyIndicator {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: root.px(28)
            Layout.preferredHeight: root.px(28)
            visible: message.busy
            running: visible
        }
        Text {
            id: titleText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            color: Material.foreground
            font.pixelSize: root.fontPx(14)
            font.weight: Font.Medium
        }
        Text {
            id: hintText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            visible: text !== ""
            wrapMode: Text.WordWrap
            color: Material.foreground
            opacity: 0.55
            font.pixelSize: root.fontPx(12)
        }
        Text {
            id: actionLabel
            Layout.alignment: Qt.AlignHCenter
            Layout.topMargin: root.px(4)
            visible: text !== ""
            color: Material.accent
            font.pixelSize: root.fontPx(13)
            font.weight: Font.DemiBold
            font.underline: actionArea.containsMouse

            MouseArea {
                id: actionArea
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: message.actionTriggered()
            }
        }
        Item {
            Layout.fillHeight: true
        }
    }
}
