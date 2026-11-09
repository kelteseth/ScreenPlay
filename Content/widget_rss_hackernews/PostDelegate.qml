// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// One story: rank, title, then points, comments and age. The row opens the
// story, the meta line opens the HN discussion.
MouseArea {
    id: root

    required property string title
    required property string link
    required property string commentsLink
    required property string description
    required property string pubDate
    required property int index

    // Set by the list so the delegate scales with the widget.
    property real scaleFactor: 1
    property real now: Date.now()

    readonly property bool isLast: ListView.view ? index === ListView.view.count - 1 : false
    readonly property real pad: Math.round(8 * scaleFactor)
    // hnrss puts the counts into the HTML description as
    // "<p>Points: 426</p>" and "<p># Comments: 342</p>". Job posts have
    // neither, so the parts are left out instead of showing N/A.
    readonly property int points: parseCount(description, /Points:\s*(\d+)/)
    readonly property int comments: parseCount(description, /# Comments:\s*(\d+)/)
    readonly property string meta: {
        const parts = []
        if (points >= 0)
            parts.push(points + (points === 1 ? " point" : " points"))
        if (comments >= 0)
            parts.push(comments + (comments === 1 ? " comment" : " comments"))
        const age = relativeTime(parseRfc822(pubDate), now)
        if (age !== "")
            parts.push(age)
        return parts.join(" · ")
    }

    objectName: "hnItem" + index
    implicitHeight: row.implicitHeight + 2 * Math.round(10 * scaleFactor)
    hoverEnabled: true
    cursorShape: Qt.PointingHandCursor
    onClicked: Qt.openUrlExternally(root.link)

    function parseCount(raw, pattern) {
        const m = pattern.exec(raw)
        return m ? Number(m[1]) : -1
    }

    // RSS dates look like "Mon, 12 Oct 2026 21:40:18 +0000".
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

    RowLayout {
        id: row
        anchors {
            left: parent.left
            right: parent.right
            verticalCenter: parent.verticalCenter
            leftMargin: root.pad
            rightMargin: root.pad
        }
        spacing: Math.round(8 * root.scaleFactor)

        Text {
            Layout.alignment: Qt.AlignTop
            // Wide enough for two digits, so titles line up down the list.
            Layout.preferredWidth: Math.round(18 * root.scaleFactor)
            horizontalAlignment: Text.AlignRight
            text: root.index + 1
            color: root.Material.foreground
            opacity: 0.4
            font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
            font.weight: Font.Medium
        }

        ColumnLayout {
            Layout.fillWidth: true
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

            Text {
                id: metaText
                Layout.fillWidth: true
                visible: root.meta !== ""
                text: root.meta
                elide: Text.ElideRight
                color: metaArea.containsMouse ? root.Material.accent : root.Material.foreground
                opacity: metaArea.containsMouse ? 1 : 0.55
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))

                MouseArea {
                    id: metaArea
                    objectName: "hnCommentsLink" + root.index
                    // Only the drawn text, not the empty space after it.
                    width: Math.min(metaText.contentWidth, metaText.width)
                    height: metaText.height
                    enabled: root.commentsLink !== ""
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: Qt.openUrlExternally(root.commentsLink)
                }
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
