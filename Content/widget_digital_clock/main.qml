import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Window

Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 250
    readonly property real designHeight: 150
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    function timeChanged() {
        var date = new Date
        var hours = ""
        var minutes = ""
        var seconds = ""
        if (date.getHours() < 10) {
            hours = "0" + date.getHours().toString()
        } else {
            hours = date.getHours().toString()
        }
        if (date.getMinutes() < 10) {
            minutes = "0" + date.getMinutes().toString()
        } else {
            minutes = date.getMinutes().toString()
        }
        if (date.getSeconds() < 10) {
            seconds = "0" + date.getSeconds().toString()
        } else {
            seconds = date.getSeconds().toString()
        }
        var days = ['Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday']
        var months = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December']
        var day = days[date.getDay()]
        var month = months[date.getMonth()]
        txtClock.text = hours + ":" + minutes + ":" + seconds
        txtDate.text = day + ", " + date.getDate() + " " + month + ", " + date.getFullYear()
    }

    Timer {
        interval: 100
        triggeredOnStart: true
        running: true
        repeat: true
        onTriggered: root.timeChanged()
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(20 * root.scaleFactor)
        Text {
            id: txtClock
            Layout.alignment: Qt.AlignHCenter
            font.pointSize: Math.max(1, Math.round(40 * root.scaleFactor))
            color: Material.foreground
            font.weight: Font.Light
            font.family: "monospace"
            horizontalAlignment: Text.AlignHCenter
        }
        Text {
            id: txtDate
            Layout.alignment: Qt.AlignHCenter
            font.pointSize: Math.max(1, Math.round(12 * root.scaleFactor))
            color: Material.color(Material.LightBlue)
            font.weight: Font.Light
            font.family: "monospace"
            horizontalAlignment: Text.AlignHCenter
        }
    }
}
