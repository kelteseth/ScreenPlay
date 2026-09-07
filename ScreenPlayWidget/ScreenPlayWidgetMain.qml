import QtQuick
import QtQuick.Controls
import QtWebEngine
import ScreenPlayWidget
import ScreenPlayCore as SPCore

Item {
    id: root

    // Height of the drag bar shown while ScreenPlay is in edit mode. It is
    // overlaid on the widget instead of adding to the window, so toggling edit
    // mode never resizes or moves the widget.
    readonly property int chromeHeight: 26
    readonly property real radius: Widget.cornerRadius

    // Smallest a widget can be dragged down to, so it can never be resized
    // into something that cannot be grabbed again.
    readonly property int minSize: 60

    // Once the user has resized by hand we stop following the widget's own
    // implicit size, otherwise the next implicit change would undo the resize.
    property bool userResized: false

    // We must set a default size not not
    // trigger render errors.
    width: 200
    height: 100
    state: "out"
    opacity: 0

    function closeWidget() {
        // Send close message before starting the exit animation
        Widget.sendCloseMessage()
        Widget.setBackdropEnabled(false)
        animFadeOut.start()
    }

    Connections {
        target: Widget

        function onQmlExit() {
            // Send close message before starting the exit animation
            Widget.sendCloseMessage()
            Widget.setBackdropEnabled(false)
            loader.source = ""
            animFadeOut.start()
        }

        function onQmlSceneValueReceived(key, value) {
            var obj2 = 'import QtQuick; Item {Component.onCompleted: loader.item.' + key + ' = ' + value + '; }'
            var newObject = Qt.createQmlObject(obj2.toString(), root, "err")
            newObject.destroy(10000)
        }

        // Replace wallpaper with QML Scene
        function onReloadQML(oldType) {
            loader.sourceComponent = undefined
            loader.source = ""
            Widget.clearComponentCache()
            loader.source = Qt.resolvedUrl(Widget.projectSourceFileAbsolute)
        }
    }

    OpacityAnimator {
        id: animFadeOut

        from: 1
        to: 0
        target: root
        duration: 800
        easing.type: Easing.InOutQuad
        onFinished: Widget.destroyThis()
    }

    Rectangle {
        id: plate

        anchors.fill: parent
        radius: root.radius
        color: Qt.rgba(0, 0, 0, 0.2)

        Image {
            id: bgNoise

            source: "qrc:/qt/qml/ScreenPlayWidget/assets/image/noisy-texture-3.png"
            anchors.fill: parent
            fillMode: Image.Tile
            opacity: 0.05
        }
    }

    Loader {
        id: loader

        anchors.fill: parent
        asynchronous: true
        Component.onCompleted: {
            switch (Widget.type) {
            case SPCore.ContentTypes.InstalledType.QMLWidget:
                loader.source = Qt.resolvedUrl(Widget.projectSourceFileAbsolute)
                break
            case SPCore.ContentTypes.InstalledType.HTMLWidget:
                loader.sourceComponent = webViewComponent
                break
            }
        }
        onStatusChanged: {
            if (loader.status == Loader.Ready && loader.source !== "") {
                if (loader.item.implicitWidth === 0 || loader.item.implicitHeight === 0) {
                    print("Implicit size is 0, using root size")
                    loader.item.implicitWidth = root.width
                    loader.item.implicitHeight = root.height
                }

                // Resize to loaded widget size
                // Note: We must use implicit* here to not
                // break the set values.
                root.width = loader.item.implicitWidth
                root.height = loader.item.implicitHeight
                Widget.show()
                root.state = "in"
            }
        }
    }

    Connections {
        ignoreUnknownSignals: true
        target: loader.item

        // Some width do not know their implicit size,
        // see the xkcd example.
        function onImplicitWidthChanged() {
            if (root.userResized)
                return
            root.width = loader.item.implicitWidth
        }

        function onImplicitHeightChanged() {
            if (root.userResized)
                return
            root.height = loader.item.implicitHeight
        }
    }

    Component {
        id: webViewComponent

        WebEngineView {
            id: webView

            backgroundColor: "transparent"
            anchors.fill: parent
            onJavaScriptConsoleMessage: print(lineNumber, message)
            Component.onCompleted: {
                webView.url = Qt.resolvedUrl(Widget.sourcePath)
            }
        }
    }

    // Only exists while ScreenPlay is in edit mode. Outside of it the widget is
    // pure content: nothing is drawn over it and nothing swallows its clicks.
    Loader {
        id: chrome

        active: Widget.editMode
        anchors.fill: parent
        sourceComponent: chromeComponent
    }

    Component {
        id: chromeComponent

        Item {
            id: chromeRoot

            Rectangle {
                id: editOutline

                anchors.fill: parent
                radius: root.radius
                color: "transparent"
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.35)
            }

            Item {
                id: nav

                height: root.chromeHeight

                anchors {
                    top: parent.top
                    right: parent.right
                    left: parent.left
                }

                Rectangle {
                    anchors.fill: parent
                    color: Qt.rgba(0, 0, 0, 0.65)
                    topLeftRadius: root.radius
                    topRightRadius: root.radius
                }

                MouseArea {
                    id: dragArea

                    property point clickPos

                    anchors.fill: parent
                    cursorShape: dragArea.pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                    onPressed: function (mouse) {
                        dragArea.clickPos = Qt.point(mouse.x, mouse.y)
                    }
                    onPositionChanged: {
                        if (dragArea.pressed)
                            Widget.setPos(Widget.cursorPos().x - dragArea.clickPos.x, Widget.cursorPos().y - dragArea.clickPos.y)
                    }
                }

                Text {
                    anchors {
                        left: parent.left
                        leftMargin: 8
                        right: closeButton.left
                        rightMargin: 4
                        verticalCenter: parent.verticalCenter
                    }
                    text: qsTr("Drag to move · Save position in main app")
                    color: "white"
                    opacity: 0.8
                    elide: Text.ElideRight
                    font.pixelSize: 11
                }

                Item {
                    id: closeButton

                    width: 20
                    height: 20

                    anchors {
                        right: parent.right
                        rightMargin: 3
                        verticalCenter: parent.verticalCenter
                    }

                    Rectangle {
                        anchors.fill: parent
                        radius: 4
                        color: "white"
                        opacity: closeArea.containsMouse ? 0.2 : 0

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 120
                            }
                        }
                    }

                    SPCore.ColorImage {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        source: "qrc:/qt/qml/ScreenPlayWidget/assets/icons/baseline-close-24px.svg"
                        sourceSize: Qt.size(width, height)
                        color: "white"
                        opacity: closeArea.containsMouse ? 1 : 0.7

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 120
                            }
                        }
                    }

                    MouseArea {
                        id: closeArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.closeWidget()
                    }
                }
            }

            MouseArea {
                id: resizeArea

                // Cursor positions are global, so the widget can be resized
                // past the edge of its own window without losing the grab.
                property point startCursor
                property real startWidth
                property real startHeight

                width: 18
                height: 18
                cursorShape: Qt.SizeFDiagCursor

                anchors {
                    right: parent.right
                    bottom: parent.bottom
                }

                onPressed: {
                    resizeArea.startCursor = Widget.cursorPos()
                    resizeArea.startWidth = root.width
                    resizeArea.startHeight = root.height
                }
                onPositionChanged: {
                    if (!resizeArea.pressed)
                        return
                    var cursor = Widget.cursorPos()
                    root.userResized = true
                    root.width = Math.max(root.minSize, resizeArea.startWidth + (cursor.x - resizeArea.startCursor.x))
                    root.height = Math.max(root.minSize, resizeArea.startHeight + (cursor.y - resizeArea.startCursor.y))
                }

                // Three diagonal strokes, the usual corner grip.
                Repeater {
                    model: 3

                    Rectangle {
                        required property int index

                        width: 2
                        height: 5 + index * 4
                        radius: 1
                        color: "white"
                        opacity: 0.8
                        rotation: 45
                        x: resizeArea.width - 5 - index * 4
                        y: resizeArea.height - height / 2 - 3
                        transformOrigin: Item.Center
                    }
                }
            }
        }
    }

    states: [
        State {
            name: "in"

            PropertyChanges {
                target: root
                opacity: 1
            }
        }
    ]
    transitions: [
        Transition {
            from: "out"
            to: "in"

            PropertyAnimation {
                target: root
                duration: 250
                property: "opacity"
            }
        }
    ]
}
