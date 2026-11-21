// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlayCore as SPCore
import QtQuick.Controls.impl
import QtQuick.Effects
import ScreenPlay

// All monitors scaled down to fit, each showing its wallpaper, with every
// running widget drawn where it sits on the desktop.
Item {
    id: root
    objectName: "widgetMinimap"

    property var widgets: []
    property string selectedAppID

    signal selected(string appID)

    // The monitors are drawn in MonitorListModel's coordinates: native pixels
    // on Windows, without the gaps Qt's own coordinates get when monitors use
    // different scaling. Widget positions are Qt's logical coordinates, so
    // each one is moved onto the monitor it is on.
    property var monitorEntries: []
    readonly property rect desktop: {
        if (monitorEntries.length === 0)
            return Qt.rect(0, 0, 0, 0)
        let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity
        for (const entry of monitorEntries) {
            left = Math.min(left, entry.geometry.x)
            top = Math.min(top, entry.geometry.y)
            right = Math.max(right, entry.geometry.x + entry.geometry.width)
            bottom = Math.max(bottom, entry.geometry.y + entry.geometry.height)
        }
        return Qt.rect(left, top, right - left, bottom - top)
    }
    readonly property real margin: 24
    readonly property real scaleFactor: {
        if (desktop.width <= 0 || desktop.height <= 0)
            return 1
        return Math.min((width - 2 * margin) / desktop.width, (height - 2 * margin) / desktop.height)
    }

    function byPosition(a, b) {
        return a.x !== b.x ? a.x - b.x : a.y - b.y
    }

    // Qt keeps the native top left of every screen and only scales its size,
    // so sorted by position the n-th Qt screen is the n-th monitor.
    readonly property var screenPairs: {
        const screens = Qt.application.screens.map(s => ({
                    "x": s.virtualX,
                    "y": s.virtualY,
                    "screen": s
                })).sort(root.byPosition)
        const monitors = root.monitorEntries.map(entry => ({
                    "x": entry.geometry.x,
                    "y": entry.geometry.y,
                    "entry": entry
                })).sort(root.byPosition)
        const pairs = []
        for (let i = 0; i < Math.min(screens.length, monitors.length); ++i)
            pairs.push({
                "screen": screens[i].screen,
                "monitor": monitors[i].entry
            })
        return pairs
    }

    // A widget rect in Qt's coordinates, moved onto the monitor it starts on.
    function toMonitorSpace(x, y, width, height) {
        const pair = root.screenPairs.find(p => x >= p.screen.virtualX && x < p.screen.virtualX + p.screen.width && y >= p.screen.virtualY && y < p.screen.virtualY + p.screen.height) ?? root.screenPairs[0]
        if (!pair)
            return Qt.rect(x, y, width, height)
        const factor = pair.monitor.geometry.width / pair.screen.width
        return Qt.rect(pair.monitor.geometry.x + (x - pair.screen.virtualX) * factor, pair.monitor.geometry.y + (y - pair.screen.virtualY) * factor, width * factor, height * factor)
    }

    Instantiator {
        id: monitorInstantiator
        model: App.monitorListModel
        delegate: QtObject {
            required property rect geometry
            required property int monitorIndex
        }
        onObjectAdded: root.collectMonitors()
        onObjectRemoved: root.collectMonitors()
    }

    // The monitor model's previews follow the timeline section selected on
    // Configure ▸ Wallpaper, which can be another one than the section that
    // runs right now and puts the wallpaper behind the widgets.
    function activeWallpaperPreview(monitorIndex: int): string {
        for (const wallpaper of App.screenPlayManager.runningWallpapers) {
            if (wallpaper.sectionState === "Active" && wallpaper.monitors.includes(monitorIndex) && wallpaper.previewImage !== "")
                return wallpaper.absolutePath + "/" + wallpaper.previewImage
        }
        return ""
    }

    function collectMonitors(): void {
        const entries = []
        for (let i = 0; i < monitorInstantiator.count; ++i) {
            if (monitorInstantiator.objectAt(i))
                entries.push(monitorInstantiator.objectAt(i))
        }
        root.monitorEntries = entries
    }

    // Clicking next to a widget clears the selection. It sits below the
    // markers, whose handlers take the press before it gets here.
    MouseArea {
        anchors.fill: parent
        onClicked: root.selected("")
    }

    Item {
        id: canvas
        anchors.centerIn: parent
        width: root.desktop.width * root.scaleFactor
        height: root.desktop.height * root.scaleFactor

        Repeater {
            model: root.monitorEntries

            delegate: Rectangle {
                id: monitor
                required property var modelData
                required property int index

                objectName: "minimapMonitor" + index
                x: (modelData.geometry.x - root.desktop.x) * root.scaleFactor
                y: (modelData.geometry.y - root.desktop.y) * root.scaleFactor
                width: modelData.geometry.width * root.scaleFactor
                height: modelData.geometry.height * root.scaleFactor
                radius: 6
                color: SPCore.Colors.minimapDesk(Material.theme === Material.Dark)
                border.color: SPCore.Colors.minimapDeskBorder(Material.theme === Material.Dark)
                border.width: 1

                Image {
                    objectName: "minimapMonitorWallpaper" + monitor.index
                    readonly property string previewPath: root.activeWallpaperPreview(monitor.modelData.monitorIndex)
                    anchors.fill: parent
                    anchors.margins: 1
                    source: previewPath === "" ? "" : Qt.resolvedUrl("file:///" + previewPath)
                    // A size tied to the item would reload the image, hiding it,
                    // on every pixel the minimap gets resized.
                    sourceSize.width: 1280
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    visible: status === Image.Ready
                    // Pushed back so the widgets on top stand out.
                    opacity: 0.45
                    layer.enabled: true
                    layer.effect: MultiEffect {
                        maskEnabled: true
                        maskSource: monitorMask
                    }
                }
                Rectangle {
                    id: monitorMask
                    anchors.fill: parent
                    radius: monitor.radius
                    visible: false
                    layer.enabled: true
                }

                Rectangle {
                    anchors {
                        left: parent.left
                        bottom: parent.bottom
                        margins: 8
                    }
                    width: monitorLabel.implicitWidth + 12
                    height: monitorLabel.implicitHeight + 6
                    radius: height / 2
                    color: Qt.alpha("black", 0.6)

                    Text {
                        id: monitorLabel
                        anchors.centerIn: parent
                        text: `${monitor.index + 1}   ${monitor.modelData.geometry.width} × ${monitor.modelData.geometry.height}`
                        font.family: App.settings.font
                        font.pixelSize: 11
                        color: "white"
                    }
                }
            }
        }

        Repeater {
            model: root.widgets

            delegate: Item {
                id: marker
                required property var modelData
                required property int index

                readonly property bool isSelected: modelData.appID === root.selectedAppID
                readonly property url previewSource: modelData.previewImage ? Qt.resolvedUrl("file:///" + modelData.absolutePath + "/" + modelData.previewImage) : ""
                // Before the widget reports its size it is drawn at a typical
                // one, and a tiny widget keeps a size that can still be clicked.
                readonly property real widgetWidth: modelData.width > 0 ? modelData.width : 300
                readonly property real widgetHeight: modelData.height > 0 ? modelData.height : 200

                readonly property rect area: root.toMonitorSpace(modelData.positionX, modelData.positionY, widgetWidth, widgetHeight)

                objectName: "widgetMarker" + index
                x: (area.x - root.desktop.x) * root.scaleFactor
                y: (area.y - root.desktop.y) * root.scaleFactor
                width: Math.max(28, area.width * root.scaleFactor)
                height: Math.max(20, area.height * root.scaleFactor)
                z: isSelected ? 2 : 1
                scale: isSelected ? 1.06 : (markerHover.hovered ? 1.03 : 1)

                Behavior on scale {
                    NumberAnimation {
                        duration: 140
                        easing.type: Easing.OutCubic
                    }
                }

                Rectangle {
                    id: markerBody
                    anchors.fill: parent
                    radius: Math.max(3, App.settings.widgetCornerRadius * root.scaleFactor)
                    color: SPCore.Colors.widgetPlate(Material.theme === Material.Dark)
                    layer.enabled: true
                    layer.effect: MultiEffect {
                        shadowEnabled: true
                        shadowOpacity: marker.isSelected ? 0.7 : 0.45
                        shadowBlur: 0.6
                        shadowVerticalOffset: 2
                    }

                    Image {
                        anchors.fill: parent
                        anchors.margins: 2
                        source: marker.previewSource
                        sourceSize.width: 512
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        visible: status === Image.Ready
                    }
                    ColorImage {
                        anchors.centerIn: parent
                        width: Math.min(18, parent.width - 8)
                        height: width
                        visible: marker.previewSource == ""
                        source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
                        sourceSize: Qt.size(18, 18)
                        color: Material.secondaryTextColor
                    }
                }

                Rectangle {
                    anchors.fill: parent
                    anchors.margins: -3
                    radius: markerBody.radius + 3
                    color: "transparent"
                    border.width: 2
                    border.color: Material.accent
                    opacity: marker.isSelected ? 1 : (markerHover.hovered ? 0.5 : 0)

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 140
                        }
                    }
                }

                // The name above the selected widget; others show it on hover.
                Rectangle {
                    visible: marker.isSelected
                    anchors {
                        bottom: parent.top
                        bottomMargin: 8
                        horizontalCenter: parent.horizontalCenter
                    }
                    width: nameLabel.implicitWidth + 16
                    height: nameLabel.implicitHeight + 8
                    radius: height / 2
                    color: Material.accent

                    Text {
                        id: nameLabel
                        anchors.centerIn: parent
                        text: marker.modelData.title
                        font.family: App.settings.font
                        font.pixelSize: 12
                        font.weight: Font.Medium
                        color: "white"
                    }
                }

                ToolTip.visible: markerHover.hovered && !isSelected
                ToolTip.delay: 300
                ToolTip.text: modelData.title

                HoverHandler {
                    id: markerHover
                    cursorShape: Qt.PointingHandCursor
                }
                TapHandler {
                    gesturePolicy: TapHandler.WithinBounds
                    onTapped: root.selected(marker.modelData.appID)
                }
            }
        }
    }
}
