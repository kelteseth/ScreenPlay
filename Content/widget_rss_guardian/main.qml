// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQml.XmlListModel

// Latest headlines from a section of The Guardian, world news by default.
// Click a headline to open the article.
Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 380
    readonly property real designHeight: 420
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    // Ticks once a minute so the "2h ago" labels stay current.
    property real now: Date.now()
    // Set from the widget's settings in ScreenPlay: the part of a Guardian
    // address after theguardian.com/, like "world" or "uk/technology".
    property string section: "world"
    readonly property string sectionPath: section.trim().toLowerCase().replace(/^\/+|\/+$/g, "") || "world"

    implicitWidth: designWidth
    implicitHeight: designHeight

    function reload() {
        const source = feedModel.source
        feedModel.source = ""
        feedModel.source = source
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
        id: feedModel
        source: "https://www.theguardian.com/" + root.sectionPath + "/rss"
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

        Text {
            objectName: "guardianHeader"
            Layout.fillWidth: true
            Layout.leftMargin: Math.round(8 * root.scaleFactor)
            Layout.rightMargin: Math.round(8 * root.scaleFactor)
            text: "The Guardian"
            color: Material.foreground
            opacity: 0.6
            elide: Text.ElideRight
            font.pixelSize: Math.max(1, Math.round(13 * root.scaleFactor))
            font.weight: Font.DemiBold
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: list
                objectName: "guardianList"
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                model: feedModel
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
                    visible: feedModel.status === XmlListModel.Loading
                    running: visible
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    visible: feedModel.status !== XmlListModel.Loading
                    text: feedModel.status === XmlListModel.Error ? "Could not load the news feed" : "No headlines right now"
                    color: Material.foreground
                    opacity: 0.55
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
                Text {
                    objectName: "guardianRetry"
                    Layout.alignment: Qt.AlignHCenter
                    visible: feedModel.status === XmlListModel.Error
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
