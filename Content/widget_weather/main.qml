// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import ScreenPlayWeather
import ScreenPlayCore as Core

// Daily forecast for one city: today large, the following days in a row.
// Click the city name to change it; it is remembered between sessions.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 380
    readonly property real designHeight: 250
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Plain JS objects copied from weatherApi.days, see collectForecast().
    property var forecast: []
    readonly property var today: forecast.length > 0 ? forecast[0] : null
    property bool failed: false
    property bool editingCity: false

    implicitWidth: designWidth
    implicitHeight: designHeight

    function px(value) {
        return Math.round(value * root.scaleFactor)
    }

    function fontPx(value) {
        return Math.max(1, Math.round(value * root.scaleFactor))
    }

    // ScreenPlayWeather appends a new batch of days on every update and never
    // clears the list, so only the batch after the last day 0 is current.
    function collectForecast() {
        const days = weatherApi.days
        let start = 0
        for (let i = 0; i < days.length; ++i) {
            if (days[i].day === 0)
                start = i
        }
        const result = []
        const now = new Date()
        for (let i = start; i < days.length; ++i) {
            const d = days[i]
            let date = new Date(d.dateTime)
            // The plugin's date format does not match open-meteo's plain
            // dates, so fall back to counting from today.
            if (isNaN(date.getTime()))
                date = new Date(now.getFullYear(), now.getMonth(), now.getDate() + d.day)
            result.push({
                "date": date,
                "code": d.weatherCode,
                "min": d.temperature_2m_min,
                "max": d.temperature_2m_max,
                "precipitation": d.precipitationSum
            })
        }
        return result
    }

    function loadCity(city) {
        root.forecast = []
        root.failed = false
        if (city === "")
            return
        // setCity ignores an unchanged name; clearing first forces a refetch,
        // e.g. when retrying after a network error.
        if (weatherApi.city === city)
            weatherApi.city = ""
        weatherApi.city = city
        timeout.restart()
    }

    function commitCity(text) {
        root.editingCity = false
        const city = text.trim()
        if (city === "" || city === settings.city)
            return
        settings.city = city
        root.loadCity(city)
    }

    // WMO weather interpretation codes, https://open-meteo.com/en/docs
    // mapped to https://erikflowers.github.io/weather-icons/
    function iconName(code) {
        switch (code) {
        case 0:
            return "day-sunny"
        case 1:
            return "day-sunny-overcast"
        case 2:
            return "day-cloudy"
        case 3:
            return "cloudy"
        case 45:
        case 48:
            return "fog"
        case 51:
        case 53:
        case 55:
            return "sprinkle"
        case 56:
        case 57:
            return "sleet"
        case 61:
        case 63:
            return "rain"
        case 65:
            return "rain-wind"
        case 66:
        case 67:
            return "rain-mix"
        case 71:
        case 73:
        case 75:
            return "snow"
        case 77:
            return "snowflake-cold"
        case 80:
        case 81:
        case 82:
            return "showers"
        case 85:
        case 86:
            return "snow-wind"
        case 95:
            return "thunderstorm"
        case 96:
            return "storm-showers"
        case 99:
            return "hail"
        }
        return "na"
    }

    function iconSource(code) {
        return "qrc:/qt/qml/ScreenPlayWeather/assets/icons/wi-" + iconName(code) + ".svg"
    }

    function conditionName(code) {
        switch (code) {
        case 0:
            return qsTr("Clear sky")
        case 1:
            return qsTr("Mainly clear")
        case 2:
            return qsTr("Partly cloudy")
        case 3:
            return qsTr("Overcast")
        case 45:
            return qsTr("Fog")
        case 48:
            return qsTr("Freezing fog")
        case 51:
            return qsTr("Light drizzle")
        case 53:
            return qsTr("Drizzle")
        case 55:
            return qsTr("Heavy drizzle")
        case 56:
            return qsTr("Light freezing drizzle")
        case 57:
            return qsTr("Freezing drizzle")
        case 61:
            return qsTr("Light rain")
        case 63:
            return qsTr("Rain")
        case 65:
            return qsTr("Heavy rain")
        case 66:
            return qsTr("Light freezing rain")
        case 67:
            return qsTr("Freezing rain")
        case 71:
            return qsTr("Light snow")
        case 73:
            return qsTr("Snow")
        case 75:
            return qsTr("Heavy snow")
        case 77:
            return qsTr("Snow grains")
        case 80:
            return qsTr("Light showers")
        case 81:
            return qsTr("Showers")
        case 82:
            return qsTr("Heavy showers")
        case 85:
            return qsTr("Snow showers")
        case 86:
            return qsTr("Heavy snow showers")
        case 95:
            return qsTr("Thunderstorm")
        case 96:
            return qsTr("Thunderstorm, hail")
        case 99:
            return qsTr("Thunderstorm, heavy hail")
        }
        return qsTr("Unknown")
    }

    function degrees(value) {
        return Math.round(value) + "°"
    }

    Settings {
        id: settings
        location: StandardPaths.writableLocation(StandardPaths.AppConfigLocation) + "/widget_weather.ini"
        property string city: ""
    }

    ScreenPlayWeather {
        id: weatherApi
        onReady: {
            timeout.stop()
            root.failed = false
            root.forecast = root.collectForecast()
        }
    }

    // The plugin reports no error for an unknown city or a failed request,
    // it just never becomes ready.
    Timer {
        id: timeout
        interval: 15000
        onTriggered: root.failed = root.forecast.length === 0
    }

    Component.onCompleted: loadCity(settings.city)

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: root.px(16)
        spacing: root.px(12)

        // City name, click to edit.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: root.px(20)
            visible: settings.city !== "" || root.editingCity

            Text {
                objectName: "weatherCity"
                anchors.verticalCenter: parent.verticalCenter
                width: Math.min(implicitWidth, parent.width)
                visible: !root.editingCity
                text: settings.city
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
                anchors.fill: parent
                visible: root.editingCity
            }
        }

        StateMessage {
            visible: settings.city === "" && !root.editingCity
            title: qsTr("No city set")
            hint: qsTr("Pick a city to see its forecast")
            actionText: qsTr("Set city")
            actionObjectName: "weatherSetCity"
            onActionTriggered: root.editingCity = true
        }

        StateMessage {
            visible: settings.city !== "" && root.forecast.length === 0
            busy: !root.failed
            title: root.failed ? qsTr("No forecast for this city") : qsTr("Loading forecast…")
            hint: root.failed ? qsTr("Check the name or your connection") : ""
            actionText: root.failed ? qsTr("Try again") : ""
            actionObjectName: "weatherRetry"
            onActionTriggered: root.loadCity(settings.city)
        }

        // Today, centred. Layouts stretch by default, so opt out explicitly.
        RowLayout {
            Layout.fillWidth: false
            Layout.alignment: Qt.AlignHCenter
            visible: root.today !== null
            spacing: root.px(16)

            Core.ColorImage {
                Layout.preferredWidth: root.px(64)
                Layout.preferredHeight: root.px(64)
                sourceSize: Qt.size(root.px(64), root.px(64))
                fillMode: Image.PreserveAspectFit
                color: Material.accent
                source: root.today ? root.iconSource(root.today.code) : ""
            }

            ColumnLayout {
                Layout.fillWidth: false
                spacing: root.px(2)

                Row {
                    spacing: root.px(8)
                    Text {
                        id: todayMax
                        text: root.today ? root.degrees(root.today.max) : ""
                        color: Material.foreground
                        font.pixelSize: root.fontPx(36)
                        font.weight: Font.Light
                        font.features: {
                            "tnum": 1
                        }
                    }
                    Text {
                        anchors.baseline: todayMax.baseline
                        text: root.today ? root.degrees(root.today.min) : ""
                        color: Material.foreground
                        opacity: 0.55
                        font.pixelSize: root.fontPx(18)
                        font.features: {
                            "tnum": 1
                        }
                    }
                }

                Text {
                    text: root.today ? root.conditionName(root.today.code) : ""
                    color: Material.foreground
                    font.pixelSize: root.fontPx(14)
                }

                Text {
                    visible: root.today !== null && root.today.precipitation > 0
                    text: root.today ? qsTr("%1 mm precipitation").arg(Number(root.today.precipitation).toLocaleString(Qt.locale(), "f", 1)) : ""
                    color: Material.foreground
                    opacity: 0.55
                    font.pixelSize: root.fontPx(12)
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(1, root.px(1))
            visible: root.forecast.length > 1
            color: Qt.alpha(Material.foreground, 0.1)
        }

        // The following days.
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.forecast.length > 1
            spacing: 0

            Repeater {
                model: root.forecast.slice(1, 7)

                // Its Texts fill the width: a nested layout only grows past its
                // implicit size when one of its children fills.
                ColumnLayout {
                    id: dayColumn
                    required property var modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.alignment: Qt.AlignTop
                    spacing: root.px(4)

                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: dayColumn.modelData.date.toLocaleDateString(Qt.locale(), "ddd")
                        color: Material.foreground
                        opacity: 0.6
                        font.pixelSize: root.fontPx(12)
                        font.weight: Font.DemiBold
                    }
                    Core.ColorImage {
                        Layout.alignment: Qt.AlignHCenter
                        Layout.preferredWidth: root.px(28)
                        Layout.preferredHeight: root.px(28)
                        sourceSize: Qt.size(root.px(28), root.px(28))
                        fillMode: Image.PreserveAspectFit
                        color: Qt.alpha(Material.foreground, 0.85)
                        source: root.iconSource(dayColumn.modelData.code)
                    }
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: root.degrees(dayColumn.modelData.max)
                        color: Material.foreground
                        font.pixelSize: root.fontPx(14)
                        font.weight: Font.Medium
                        font.features: {
                            "tnum": 1
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        horizontalAlignment: Text.AlignHCenter
                        text: root.degrees(dayColumn.modelData.min)
                        color: Material.foreground
                        opacity: 0.55
                        font.pixelSize: root.fontPx(12)
                        font.features: {
                            "tnum": 1
                        }
                    }
                }
            }
        }

        // Keeps today top aligned when there is no forecast row below it.
        Item {
            Layout.fillHeight: true
            visible: root.today !== null && root.forecast.length <= 1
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
            objectName: "weatherCityInput"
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
                text: qsTr("City name")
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

    // Centred status line with an optional hint and a text action. The texts
    // fill the width so the layout stretches across the widget.
    component StateMessage: ColumnLayout {
        id: message
        property alias title: titleText.text
        property alias hint: hintText.text
        property alias actionText: actionLabel.text
        property alias actionObjectName: actionLabel.objectName
        property bool busy: false
        signal actionTriggered

        Layout.fillWidth: true
        Layout.fillHeight: true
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
            wrapMode: Text.WordWrap
            color: Material.foreground
            font.pixelSize: root.fontPx(14)
            font.weight: Font.Medium
        }
        Text {
            id: hintText
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            visible: text !== ""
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
