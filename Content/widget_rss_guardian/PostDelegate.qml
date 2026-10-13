// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// One headline: title, then section and age. Opens the article on click.
MouseArea {
    id: root

    required property string title
    required property string link
    required property string pubDate
    required property int index

    // Set by the list so the delegate scales with the widget.
    property real scaleFactor: 1
    property real now: Date.now()

    readonly property bool isLast: ListView.view ? index === ListView.view.count - 1 : false
    readonly property real pad: Math.round(8 * scaleFactor)
    readonly property string section: sectionFromLink(link)
    readonly property string age: relativeTime(parseRfc822(pubDate), now)

    objectName: "guardianItem" + index
    implicitHeight: column.implicitHeight + 2 * Math.round(10 * scaleFactor)
    hoverEnabled: true
    cursorShape: Qt.PointingHandCursor
    onClicked: Qt.openUrlExternally(root.link)

    // The feed has no section field, but every article URL starts with it:
    // theguardian.com/<section>/2026/oct/09/slug
    function sectionFromLink(url) {
        const parts = url.split("/")
        if (parts.length < 4 || parts[3] === "")
            return ""
        const names = {
            "commentisfree": "Opinion",
            "us-news": "US news",
            "uk-news": "UK news",
            "australia-news": "Australia news"
        }
        const slug = parts[3]
        if (names[slug] !== undefined)
            return names[slug]
        const words = slug.replace(/-/g, " ")
        return words.charAt(0).toUpperCase() + words.slice(1)
    }

    // RSS dates look like "Fri, 09 Oct 2026 21:36:18 GMT". Parsed by hand
    // because the JS engine's fallback parser is picky about the zone name.
    function parseRfc822(text) {
        const m = /(\d{1,2})\s+([A-Za-z]{3})\s+(\d{4})\s+(\d{1,2}):(\d{2})(?::(\d{2}))?\s*([+-]\d{4})?/.exec(text)
        if (!m)
            return NaN
        const month = ["jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"].indexOf(m[2].toLowerCase())
        if (month < 0)
            return NaN
        let t = Date.UTC(Number(m[3]), month, Number(m[1]), Number(m[4]), Number(m[5]), Number(m[6] || 0))
        if (m[7]) {
            const sign = m[7].charAt(0) === "-" ? -1 : 1
            t -= sign * (Number(m[7].substr(1, 2)) * 60 + Number(m[7].substr(3, 2))) * 60000
        }
        return t
    }

    function relativeTime(ms, nowMs) {
        if (isNaN(ms))
            return ""
        const minutes = Math.max(0, Math.floor((nowMs - ms) / 60000))
        if (minutes < 1)
            return "just now"
        if (minutes < 60)
            return minutes + "m ago"
        if (minutes < 24 * 60)
            return Math.floor(minutes / 60) + "h ago"
        if (minutes < 7 * 24 * 60)
            return Math.floor(minutes / (24 * 60)) + "d ago"
        return new Date(ms).toLocaleDateString(Qt.locale(), "d MMM")
    }

    Rectangle {
        anchors.fill: parent
        radius: Math.round(6 * root.scaleFactor)
        color: Qt.alpha(root.Material.foreground, root.pressed ? 0.1 : 0.06)
        visible: root.containsMouse
    }

    ColumnLayout {
        id: column
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
            leftMargin: root.pad
            rightMargin: root.pad
        }
        spacing: Math.round(4 * root.scaleFactor)

        Text {
            Layout.fillWidth: true
            text: root.title
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: root.Material.foreground
            font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
            font.weight: Font.Medium
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Math.round(4 * root.scaleFactor)

            Text {
                visible: root.section !== ""
                text: root.section
                color: root.Material.accent
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
                font.weight: Font.DemiBold
            }
            Text {
                Layout.fillWidth: true
                visible: root.age !== ""
                text: (root.section !== "" ? "· " : "") + root.age
                elide: Text.ElideRight
                color: root.Material.foreground
                opacity: 0.55
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
            }
        }
    }

    // Hidden next to a hovered row so the line does not cut through the
    // highlight.
    Rectangle {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            leftMargin: root.pad
            rightMargin: root.pad
        }
        height: 1
        color: Qt.alpha(root.Material.foreground, 0.08)
        visible: !root.isLast && !root.containsMouse
    }
}
