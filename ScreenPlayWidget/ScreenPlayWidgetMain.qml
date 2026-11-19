import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Effects
import QtQuick.Shapes
import ScreenPlayWidget
import ScreenPlayCore as SPCore

Item {
    id: root

    objectName: "widgetRoot"

    // Height of the drag bar shown while ScreenPlay is in edit mode. It is
    // overlaid on the widget instead of adding to the window, so toggling edit
    // mode never resizes or moves the widget.
    readonly property int chromeHeight: 26
    readonly property real radius: Widget.cornerRadius

    // Propagates to the widget content, so its text and controls follow the
    // theme. System resolves to Light or Dark and tracks the OS live.
    Material.theme: {
        switch (Widget.theme) {
        case "Light":
            return Material.Light
        case "System":
            return Material.System
        }
        return Material.Dark
    }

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
    Material.accent: Material.color(Material.Orange)

    // The manager sends the saved settings as soon as the SDK connects, which
    // is usually before the asynchronous loader is done, so they wait here.
    property var pendingValues: ({})

    // Values arrive as strings over IPC; the widget's own property decides
    // what they become.
    function applyPendingValues() {
        const item = loader.status === Loader.Ready ? loader.item : null
        if (!item)
            return
        for (const key in root.pendingValues) {
            const value = root.pendingValues[key]
            if (!(key in item)) {
                console.warn("Widget has no property", key)
                continue
            }
            switch (typeof item[key]) {
            case "number":
                item[key] = Number(value)
                break
            case "boolean":
                item[key] = value === "true"
                break
            case "object":
                // A list setting arrives as a JSON array. Colors are objects
                // too and take their string as is.
                if (value.startsWith("[")) {
                    try {
                        item[key] = JSON.parse(value)
                    } catch (error) {
                        console.warn("Widget property", key, "got an invalid list:", value)
                    }
                } else {
                    item[key] = value
                }
                break
            default:
                item[key] = value
            }
        }
        root.pendingValues = {}
    }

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
            root.pendingValues[key] = value
            root.applyPendingValues()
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

    // Clips the plate and the widget content to the corner radius, so content
    // drawn to the window edge cannot show square corners over the rounded
    // backdrop.
    Item {
        id: content

        objectName: "widgetContent"

        anchors.fill: parent
        layer.enabled: root.radius > 0
        layer.effect: MultiEffect {
            maskEnabled: true
            maskSource: contentMask
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1
        }

        Rectangle {
            id: plate

            objectName: "widgetPlate"

            anchors.fill: parent
            radius: root.radius
            color: SPCore.Colors.widgetPlate(root.Material.theme === Material.Dark)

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
                    loader.source = Qt.resolvedUrl("qml/HtmlWidget.qml")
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
                    root.applyPendingValues()
                    Widget.show()
                    root.state = "in"
                }
            }
        }
    }

    Item {
        id: contentMask

        anchors.fill: parent
        visible: false
        layer.enabled: true
        layer.smooth: true

        Rectangle {
            anchors.fill: parent
            radius: root.radius
            color: "black"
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

            objectName: "widgetChrome"

            // Corners nested inside the rounded window stay concentric with
            // it: an element inset by d from the edge gets radius r - d. The
            // bar can be at most a pill (half its height), so for larger
            // window radii it moves further in instead.
            readonly property real navRadius: Math.min(root.chromeHeight / 2, Math.max(0, root.radius - 4))
            readonly property real navInset: Math.max(4, root.radius - navRadius)
            readonly property real closeInset: 3

            Rectangle {
                id: editOutline

                objectName: "widgetEditOutline"

                anchors.fill: parent
                radius: root.radius
                color: "transparent"
                border.width: 1
                border.color: Qt.rgba(1, 1, 1, 0.35)
            }

            Item {
                id: nav

                objectName: "widgetNav"

                height: root.chromeHeight

                anchors {
                    top: parent.top
                    right: parent.right
                    left: parent.left
                    margins: chromeRoot.navInset
                }

                Rectangle {
                    objectName: "widgetNavBackground"
                    anchors.fill: parent
                    color: Qt.rgba(0, 0, 0, 0.65)
                    radius: chromeRoot.navRadius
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
                        leftMargin: Math.max(8, chromeRoot.navRadius)
                        right: closeButton.left
                        rightMargin: 4
                        verticalCenter: parent.verticalCenter
                    }
                    text: qsTr("Drag to move · Finish in main app")
                    color: "white"
                    opacity: 0.8
                    elide: Text.ElideRight
                    font.pixelSize: 11
                }

                Rectangle {
                    id: closeButton

                    objectName: "widgetCloseButton"

                    width: root.chromeHeight - 2 * chromeRoot.closeInset
                    height: width
                    radius: Math.max(0, chromeRoot.navRadius - chromeRoot.closeInset)
                    color: closeArea.containsMouse ? Material.color(Material.Red) : Qt.rgba(1, 1, 1, 0.14)

                    anchors {
                        right: parent.right
                        rightMargin: chromeRoot.closeInset
                        verticalCenter: parent.verticalCenter
                    }

                    Behavior on color {
                        ColorAnimation {
                            duration: 120
                        }
                    }

                    SPCore.ColorImage {
                        anchors.centerIn: parent
                        width: 14
                        height: 14
                        source: "qrc:/qt/qml/ScreenPlayWidget/assets/icons/baseline-close-24px.svg"
                        sourceSize: Qt.size(width, height)
                        color: "white"
                    }

                    MouseArea {
                        id: closeArea

                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: root.closeWidget()

                        ToolTip.text: qsTr("Close this widget")
                        ToolTip.visible: closeArea.containsMouse
                    }
                }
            }

            MouseArea {
                id: resizeArea

                objectName: "widgetResizeGrip"

                // Cursor positions are global, so the widget can be resized
                // past the edge of its own window without losing the grab.
                property point startCursor
                property real startWidth
                property real startHeight

                // A bracket hugging the bottom-right corner, concentric with
                // the window's rounding (an L when the corners are square).
                readonly property real inset: 4
                readonly property real arcRadius: Math.max(0, root.radius - inset)
                readonly property real armLength: 8

                width: inset + arcRadius + armLength + 6
                height: width
                hoverEnabled: true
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

                Shape {
                    anchors.fill: parent
                    preferredRendererType: Shape.CurveRenderer
                    opacity: resizeArea.containsMouse || resizeArea.pressed ? 1 : 0.75

                    ShapePath {
                        id: grip

                        readonly property real edge: resizeArea.width - resizeArea.inset

                        strokeColor: "white"
                        strokeWidth: 3
                        fillColor: "transparent"
                        capStyle: ShapePath.RoundCap
                        startX: edge
                        startY: edge - resizeArea.arcRadius - resizeArea.armLength

                        PathLine {
                            x: grip.edge
                            y: grip.edge - resizeArea.arcRadius
                        }
                        PathArc {
                            x: grip.edge - resizeArea.arcRadius
                            y: grip.edge
                            radiusX: resizeArea.arcRadius
                            radiusY: resizeArea.arcRadius
                        }
                        PathLine {
                            x: grip.edge - resizeArea.arcRadius - resizeArea.armLength
                            y: grip.edge
                        }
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
