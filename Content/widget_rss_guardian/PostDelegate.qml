// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

Item {
    id: root

    // Set by the list so the delegate scales with the widget.
    property real scaleFactor: 1

    implicitHeight: Math.round(80 * scaleFactor)
    implicitWidth: Math.round(300 * scaleFactor)

    property string published
    property string rights
    property string updated
    property string category
    property string title
    property string link
    property string mediaContent
    onMediaContentChanged: {
        print("src")
        const src = parseItem(model.mediaContent, 'url="', '"')
        print("src", src)
        //img.source = src;
    }

    function parseItem(raw, startTag, endTag) {
        var startIdx = raw.indexOf(startTag) + startTag.length
        var endIdx = raw.indexOf(endTag, startIdx)
        return raw.substring(startIdx, endIdx)
    }

    RowLayout {
        anchors.fill: parent
        Image {
            id: img
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
        Text {
            Layout.fillHeight: true
            Layout.fillWidth: true
            font.pointSize: Math.max(1, Math.round(12 * root.scaleFactor))
            wrapMode: Text.Wrap
            text: model.title
            height: Math.round(20 * root.scaleFactor)
            color: Material.foreground
        }
    }
    MouseArea {
        anchors.fill: parent
        onClicked: {
            print(model.category)
            print(model.mediaContent)
            //Qt.openUrlExternally(model.link);
        }
    }
}
