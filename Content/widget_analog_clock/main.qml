// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtQuick.Controls.Material

// World clock: swipe or use the arrows to page through the cities. Opens on
// the city closest to the local time zone.
Item {
    id: root

    property date now: new Date()

    implicitWidth: 640
    implicitHeight: 300

    // Page by whole cities. The ListView's origin moves as delegates are
    // created, so let it compute where the target city sits and animate there.
    function scrollBy(items) {
        clockview.userMoved = true
        const perPage = Math.max(1, Math.floor(clockview.width / 180))
        const first = clockview.indexAt(clockview.contentX + 1, 1)
        const target = Math.max(0, Math.min(clockview.count - perPage, first + items))
        const from = clockview.contentX
        clockview.positionViewAtIndex(target, ListView.Beginning)
        scroll.to = clockview.contentX
        clockview.contentX = from
        scroll.restart()
    }

    // One timer for every clock, so all second hands tick together.
    Timer {
        interval: 1000 - new Date().getMilliseconds()
        running: true
        repeat: true
        onTriggered: {
            root.now = new Date()
            interval = 1000 - root.now.getMilliseconds()
        }
    }

    ListView {
        id: clockview

        objectName: "clockView"

        anchors.fill: parent
        anchors.topMargin: 26
        anchors.leftMargin: 28
        anchors.rightMargin: 28
        orientation: ListView.Horizontal
        clip: true
        cacheBuffer: 2000
        snapMode: ListView.SnapToItem
        boundsBehavior: Flickable.StopAtBounds

        delegate: Clock {
            now: root.now
        }

        // West to east. baseOffset is standard time in minutes from UTC.
        model: ListModel {
            ListElement {
                city: "Los Angeles"
                baseOffset: -480
                dst: "us"
            }
            ListElement {
                city: "New York"
                baseOffset: -300
                dst: "us"
            }
            ListElement {
                city: "London"
                baseOffset: 0
                dst: "eu"
            }
            ListElement {
                city: "Oslo"
                baseOffset: 60
                dst: "eu"
            }
            ListElement {
                city: "Mumbai"
                baseOffset: 330
                dst: ""
            }
            ListElement {
                city: "Tokyo"
                baseOffset: 540
                dst: ""
            }
            ListElement {
                city: "Brisbane"
                baseOffset: 600
                dst: ""
            }
        }

        NumberAnimation {
            id: scroll

            target: clockview
            property: "contentX"
            duration: 350
            easing.type: Easing.OutCubic
        }

        // Until the user scrolls, keep the city closest to the local time
        // zone centred while the widget settles on its size.
        property bool userMoved: false
        readonly property int localIndex: {
            // Standard offsets are close enough to pick the city.
            const local = -new Date().getTimezoneOffset()
            let best = 0
            for (let i = 1; i < model.count; ++i) {
                if (Math.abs(model.get(i).baseOffset - local) < Math.abs(model.get(best).baseOffset - local))
                    best = i
            }
            return best
        }

        function centerLocal() {
            if (!userMoved && width > 0)
                positionViewAtIndex(localIndex, ListView.Center)
        }

        onWidthChanged: Qt.callLater(centerLocal)
        onCountChanged: Qt.callLater(centerLocal)
        onMovementStarted: userMoved = true
    }

    NavArrow {
        objectName: "clockPrevious"
        text: "‹"
        anchors.left: parent.left
        visible: !clockview.atXBeginning
        onClicked: root.scrollBy(-1)
    }

    NavArrow {
        objectName: "clockNext"
        text: "›"
        anchors.right: parent.right
        visible: !clockview.atXEnd
        onClicked: root.scrollBy(1)
    }

    component NavArrow: Text {
        signal clicked

        width: 28
        anchors.verticalCenter: clockview.verticalCenter
        horizontalAlignment: Text.AlignHCenter
        color: Material.foreground
        opacity: arrowArea.containsMouse ? 0.9 : 0.45
        font.pixelSize: 30

        MouseArea {
            id: arrowArea

            anchors.fill: parent
            anchors.margins: -8
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: parent.clicked()
        }
    }
}
