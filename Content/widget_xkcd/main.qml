// SPDX-License-Identifier: BSD-3-Clause
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Material
import QtQuick.Layouts

// The latest xkcd comic. Hover it for the alt text, click it to open it on
// xkcd.com, page through older ones with the controls under the title.
Item {
    id: root

    // Upper bound for the widget's own size; the comic is fitted inside it
    // with its aspect ratio kept, and the widget hugs the result.
    readonly property real budgetWidth: 360
    readonly property real budgetHeight: 340
    readonly property real minWidth: 260
    readonly property real pad: 16
    readonly property real titleLineHeight: 20
    readonly property real metaHeight: 18
    // Title (one or two lines) plus the meta row under it. The line count is
    // measured against the narrowest width instead of the live one, since the
    // width itself depends on this height through the comic's fit.
    readonly property int titleLines: titleMetrics.advanceWidth > minWidth - 2 * pad ? 2 : 1
    readonly property real headerHeight: titleLineHeight * titleLines + metaHeight + gap - 4
    readonly property real gap: 8
    readonly property real inset: 6

    // Size of the comic currently shown. Only updated once the new image has
    // loaded, so paging does not flash the widget to a placeholder size.
    property size comicSize: Qt.size(0, 0)
    readonly property real comicFit: comicSize.width > 0 && comicSize.height > 0 ? Math.min(1, (budgetWidth - 2 * pad - 2 * inset) / comicSize.width, (budgetHeight - 2 * pad - headerHeight - gap - 2 * inset) / comicSize.height) : 0

    // Design size this widget was laid out for. Every hard-coded dimension
    // below is multiplied by scaleFactor so the widget stays proportional
    // when the user resizes it.
    readonly property real designWidth: comicFit > 0 ? Math.max(minWidth, Math.round(comicSize.width * comicFit + 2 * pad + 2 * inset)) : 300
    readonly property real designHeight: comicFit > 0 ? Math.round(comicSize.height * comicFit + 2 * pad + headerHeight + gap + 2 * inset) : 240
    readonly property real scaleFactor: (width > 0 && height > 0) ? Math.min(width / designWidth, height / designHeight) : 1

    property var comic: null
    property int latestNum: 0
    property bool loading: false
    property bool failed: false

    implicitWidth: designWidth
    implicitHeight: designHeight

    // num <= 0 loads the latest comic.
    function load(num) {
        const url = num > 0 ? "https://xkcd.com/" + num + "/info.0.json" : "https://xkcd.com/info.0.json"
        const xhr = new XMLHttpRequest()
        xhr.onreadystatechange = function () {
            if (xhr.readyState !== XMLHttpRequest.DONE)
                return
            root.loading = false
            if (xhr.status !== 200) {
                root.failed = true
                return
            }
            try {
                const data = JSON.parse(xhr.responseText)
                if (num <= 0)
                    root.latestNum = data.num
                root.failed = false
                root.comic = data
            } catch (e) {
                root.failed = true
            }
        }
        root.loading = true
        xhr.open("GET", url)
        xhr.send()
    }

    function random() {
        if (root.latestNum <= 1)
            return
        let num = root.comic ? root.comic.num : 0
        // Comic 404 does not exist, on purpose.
        while (num === (root.comic ? root.comic.num : 0) || num === 404)
            num = 1 + Math.floor(Math.random() * root.latestNum)
        root.load(num)
    }

    Component.onCompleted: load(0)

    TextMetrics {
        id: titleMetrics
        text: titleText.text
        font.pixelSize: 14
        font.weight: Font.DemiBold
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Math.round(root.pad * root.scaleFactor)
        spacing: Math.round(root.gap * root.scaleFactor)

        Text {
            id: titleText
            objectName: "xkcdTitle"
            Layout.fillWidth: true
            Layout.preferredHeight: Math.round(root.titleLineHeight * root.titleLines * root.scaleFactor)
            verticalAlignment: Text.AlignVCenter
            text: root.comic ? root.comic.safe_title : "xkcd"
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            maximumLineCount: 2
            elide: Text.ElideRight
            color: Material.foreground
            font.pixelSize: Math.max(1, Math.round(14 * root.scaleFactor))
            font.weight: Font.DemiBold
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: -Math.round(4 * root.scaleFactor)
            Layout.preferredHeight: Math.round(root.metaHeight * root.scaleFactor)
            spacing: Math.round(8 * root.scaleFactor)

            Text {
                visible: root.comic !== null
                text: root.comic ? "#" + root.comic.num : ""
                color: Material.foreground
                opacity: 0.55
                font.pixelSize: Math.max(1, Math.round(11 * root.scaleFactor))
            }

            Item {
                Layout.fillWidth: true
            }
            Repeater {
                model: [
                    {
                        "name": "Prev",
                        "label": "‹",
                        "size": 18
                    },
                    {
                        "name": "Random",
                        "label": "Random",
                        "size": 11
                    },
                    {
                        "name": "Next",
                        "label": "›",
                        "size": 18
                    }
                ]
                delegate: Text {
                    id: navButton
                    required property var modelData

                    readonly property bool active: {
                        if (!root.comic || root.loading)
                            return false
                        if (modelData.name === "Prev")
                            return root.comic.num > 1
                        if (modelData.name === "Next")
                            return root.comic.num < root.latestNum
                        return root.latestNum > 1
                    }

                    objectName: "xkcd" + modelData.name + "Button"
                    text: modelData.label
                    color: Material.foreground
                    opacity: !active ? 0.2 : (navArea.containsMouse ? 0.9 : 0.55)
                    font.pixelSize: Math.max(1, Math.round(modelData.size * root.scaleFactor))

                    MouseArea {
                        id: navArea
                        anchors.fill: parent
                        anchors.margins: -Math.round(4 * root.scaleFactor)
                        enabled: navButton.active
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: {
                            if (navButton.modelData.name === "Prev") {
                                // xkcd has no comic 404, skip over it.
                                root.load(root.comic.num - 1 === 404 ? 403 : root.comic.num - 1)
                            } else if (navButton.modelData.name === "Next") {
                                root.load(root.comic.num + 1 === 404 ? 405 : root.comic.num + 1)
                            } else {
                                root.random()
                            }
                        }
                    }
                }
            }
        }

        Item {
            id: comicArea
            Layout.fillWidth: true
            Layout.fillHeight: true

            // Fit the comic into whatever space the user gave the widget.
            readonly property real innerInset: Math.round(root.inset * root.scaleFactor)
            readonly property real fit: root.comicSize.width > 0 && root.comicSize.height > 0 ? Math.max(0, Math.min((width - 2 * innerInset) / root.comicSize.width, (height - 2 * innerInset) / root.comicSize.height)) : 0

            // xkcd art is black line work on white; a white card keeps it
            // readable on the dark plate too.
            Rectangle {
                id: card
                objectName: "xkcdComic"
                anchors.centerIn: parent
                width: Math.round(root.comicSize.width * comicArea.fit) + 2 * comicArea.innerInset
                height: Math.round(root.comicSize.height * comicArea.fit) + 2 * comicArea.innerInset
                visible: comicArea.fit > 0 && !root.failed
                radius: Math.round(6 * root.scaleFactor)
                color: "white"
                // Dimmed while the next comic is on its way.
                opacity: root.loading || img.status === Image.Loading ? 0.6 : 1

                Image {
                    id: img
                    anchors.fill: parent
                    anchors.margins: comicArea.innerInset
                    source: root.comic ? root.comic.img : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    smooth: true
                    mipmap: true
                    onStatusChanged: {
                        if (status === Image.Ready)
                            root.comicSize = sourceSize
                        else if (status === Image.Error)
                            root.failed = true
                    }
                }

                MouseArea {
                    id: comicMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        if (root.comic)
                            Qt.openUrlExternally("https://xkcd.com/" + root.comic.num + "/")
                    }
                }

                // Placed inside the comic rather than beside it, because a
                // popup cannot leave the widget's small window.
                ToolTip {
                    id: altTip
                    objectName: "xkcdAltText"
                    parent: card
                    visible: comicMouse.containsMouse && root.comic !== null && root.comic.alt !== ""
                    delay: 600
                    text: root.comic ? root.comic.alt : ""
                    width: Math.min(implicitWidth, card.width - 2 * comicArea.innerInset)
                    x: (card.width - width) / 2
                    y: card.height - height - comicArea.innerInset
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
            }

            ColumnLayout {
                anchors.centerIn: parent
                width: parent.width
                visible: root.failed || (root.loading && root.comicSize.width === 0)
                spacing: Math.round(8 * root.scaleFactor)

                BusyIndicator {
                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: Math.round(32 * root.scaleFactor)
                    Layout.preferredHeight: Layout.preferredWidth
                    visible: root.loading
                    running: visible
                }
                Text {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    visible: root.failed && !root.loading
                    text: "Could not load the comic"
                    color: Material.foreground
                    opacity: 0.55
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                }
                Text {
                    objectName: "xkcdRetry"
                    Layout.alignment: Qt.AlignHCenter
                    visible: root.failed && !root.loading
                    text: "Try again"
                    color: Material.accent
                    font.pixelSize: Math.max(1, Math.round(12 * root.scaleFactor))
                    font.weight: Font.DemiBold

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -Math.round(6 * root.scaleFactor)
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.load(root.comic ? root.comic.num : 0)
                    }
                }
            }
        }
    }
}
