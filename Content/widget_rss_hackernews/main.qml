// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQml.XmlListModel

// Hacker News stories from hnrss.org. Pick a feed in the header, click a
// story to open it, click its meta line to open the comments.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 380
    readonly property real designHeight: 440
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Ticks once a minute so the "3h ago" labels stay current.
    property real now: Date.now()
    property int feedIndex: 0

    readonly property var feeds: [
        {
            "name": "Top",
            "url": "https://hnrss.org/frontpage"
        },
        {
            "name": "Best",
            "url": "https://hnrss.org/best"
        },
        // Plain /newest is mostly zero-point posts; this keeps the ones
        // that took off.
        {
            "name": "New",
            "url": "https://hnrss.org/newest?points=100"
        },
        {
            "name": "Jobs",
            "url": "https://hnrss.org/jobs"
        }
    ]

    implicitWidth: designWidth
    implicitHeight: designHeight

    function reload() {
        const source = rssModel.source
        rssModel.source = ""
        rssModel.source = source
    }

    Timer {
        interval: 60 * 1000
        running: true
        repeat: true
        onTriggered: root.now = Date.now()
    }

    Timer {
        interval: 15 * 60 * 1000
        running: true
        repeat: true
        onTriggered: root.reload()
    }

    XmlListModel {
        id: rssModel
        source: root.feeds[root.feedIndex].url
        query: "/rss/channel/item"

        XmlListModelRole {
            name: "title"
            elementName: "title"
        }
        XmlListModelRole {
            name: "link"
            elementName: "link"
        }
        XmlListModelRole {
            name: "commentsLink"
            elementName: "comments"
        }
        XmlListModelRole {
            name: "description"
            elementName: "description"
        }
        XmlListModelRole {
            name: "pubDate"
            elementName: "pubDate"
        }
    }

    ColumnLayout {
        anchors.fill: parent
        // The rows carry their own 8px inset for the hover highlight, so the
        // outer margin is 8 and the header adds the other 8.
        anchors.margins: Math.round(8 * root.scaleFactor)
        anchors.topMargin: Math.round(16 * root.scaleFactor)
        spacing: Math.round(4 * root.scaleFactor)

        RowLayout {
            Layout.fillWidth: true
            Layout.leftMargin: Math.round(8 * root.scaleFactor)
            Layout.rightMargin: Math.round(4 * root.scaleFactor)
            spacing: Math.round(12 * root.scaleFactor)

            Text {
                objectName: "hnHeader"
                text: "Hacker News"
                color: Material.foreground
                opacity: 0.6
                font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
                font.weight: Font.DemiBold
            }

            Item {
                Layout.fillWidth: true
            }

            Repeater {
                model: root.feeds
                delegate: Text {
                    id: tab
                    required property var modelData
                    required property int index
                    readonly property bool current: index === root.feedIndex

                    objectName: "hnFeedTab" + modelData.name
                    text: modelData.name
                    color: current ? Material.accent : Material.foreground
                    opacity: current ? 1 : (tabArea.containsMouse ? 0.85 : 0.5)
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                    font.weight: current ? Font.DemiBold : Font.Normal

                    MouseArea {
                        id: tabArea
                        anchors.fill: parent
                        anchors.margins: -Math.round(4 * root.scaleFactor)
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.feedIndex = tab.index
                    }
                }
            }

            Text {
                objectName: "hnReloadButton"
                text: "↻"
                color: Material.foreground
                opacity: reloadArea.containsMouse ? 0.85 : 0.5
                font.pixelSize: Math.max(1, Math.round(15 * root.scaleFactor))

                MouseArea {
                    id: reloadArea
                    anchors.fill: parent
                    anchors.margins: -Math.round(4 * root.scaleFactor)
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.reload()
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list
                objectName: "hnList"
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: rssModel
                visible: count > 0
                delegate: PostDelegate {
                    width: ListView.view.width
                    scaleFactor: root.scaleFactor
                    now: root.now
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width - Math.round(32 * root.scaleFactor)
                visible: list.count === 0
                spacing: Math.round(8 * root.scaleFactor)

                BusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.round(32 * root.scaleFactor)
                    Layout.preferredHeight: Layout.preferredWidth
                    visible: rssModel.status === XmlListModel.Loading
                    running: visible
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    visible: rssModel.status !== XmlListModel.Loading
                    text: rssModel.status === XmlListModel.Error ? "Could not load Hacker News" : "No stories right now"
                    color: Material.foreground
                    opacity: 0.55
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
                Text {
                    objectName: "hnRetry"
                    Layout.alignment: Qt.AlignHCenter
                    visible: rssModel.status === XmlListModel.Error
                    text: "Try again"
                    color: Material.accent
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                    font.weight: Font.DemiBold

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -Math.round(6 * root.scaleFactor)
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.reload()
                    }
                }
            }
        }
    }
}
