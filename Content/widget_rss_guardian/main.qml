// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Particles
import QtQml.XmlListModel

Item {
    id: root
    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: 480
    readonly property real designHeight: 480
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    implicitWidth: designWidth
    implicitHeight: designHeight

    XmlListModel {
        id: feedModel
        source: "https://www.theguardian.com/world/rss"
        query: "/rss/channel/item"
        onStatusChanged: {
            if (status === XmlListModel.Error) {
                console.log("Error: " + errorString)
            }
        }

        XmlListModelRole {
            name: "title"
            elementName: "title"
        }
        XmlListModelRole {
            name: "link"
            elementName: "link"
        }
        XmlListModelRole {
            name: "description"
            elementName: "description"
        }
        XmlListModelRole {
            name: "category"
            elementName: "category"
            attributeName: "domain"
        }
        XmlListModelRole {
            name: "pubDate"
            elementName: "pubDate"
        }
        XmlListModelRole {
            name: "guid"
            elementName: "guid"
        }
        XmlListModelRole {
            name: "creator"
            elementName: "dc:creator"
        }
        XmlListModelRole {
            name: "date"
            elementName: "dc:date"
        }
        XmlListModelRole {
            name: "mediaContent"
            elementName: "media:content"
            attributeName: "url"
        }
    }

    ListView {
        id: list
        anchors.fill: parent
        anchors.margins: Math.round(10 * root.scaleFactor)
        anchors.topMargin: Math.round(20 * root.scaleFactor)
        spacing: Math.round(10 * root.scaleFactor)
        model: feedModel
        delegate: PostDelegate {
            width: root.width
            scaleFactor: root.scaleFactor
        }
    }
}
