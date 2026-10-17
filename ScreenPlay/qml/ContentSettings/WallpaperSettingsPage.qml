// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Controls.Material.impl
import ScreenPlay
import ScreenPlayCore as SPCore
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup
import "../Components"

// The Wallpaper tab of the Configure page: the timeline, and per monitor the
// wallpaper of the selected timeline section with its settings.
Item {
    id: root
    objectName: "wallpaperSettingsPage"
    property string selectedSectionIdentifier
    property int selectedTimelineIndex
    property int selectedMonitorIndex
    property int selectedInstallType
    property Item modalSource
    property bool timelineSwitching: false
    property bool isInitialLoad: false
    // Title of the currently selected wallpaper, shown as the header above the
    // controls card (mirrors the "Wallpaper Configuration" headline on the left).
    property string selectedWallpaperTitle: ""
    property bool selectedWallpaperTimelineActive: false
    function removeAll(): void {
        App.screenPlayManager.removeAllRunningWallpapers(true).then(result => {
            if (!result.success)
                InstantPopup.openErrorPopup(timeline, result.message)
        })
    }

    Component.onCompleted: {
        root.isInitialLoad = true
        timeline.reset()
        monitorSelection.resize()
        // Don't select monitor here - wait for timeline selection to complete
    }

    ColumnLayout {
        spacing: 20

        anchors {
            fill: parent
            margins: 20
        }

        Rectangle {
            id: timelineWrapper
            color: Material.theme === Material.Light ? "white" : Material.background
            radius: 5
            layer.enabled: true
            layer.effect: ElevationEffect {
                elevation: 4
            }
            Layout.fillWidth: true
            Layout.preferredHeight: 230

            ColumnLayout {
                spacing: 10

                anchors {
                    fill: parent
                    margins: 20
                }

                SectionLabel {
                    text: qsTr("Timeline")
                }

                Timeline {
                    id: timeline
                    objectNamePrefix: "settingsTimeline"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !App.globalVariables.isBasicVersion()
                    modalSource: root.modalSource
                    onReady: {
                        console.log(LoggingCategories.contentSettings, "Timeline ready, isInitialLoad:", root.isInitialLoad)
                        // On initial load, we need to explicitly select monitor 0
                        // because selectedTimelineIndexChanged might not fire if index is already 0
                        if (root.isInitialLoad) {
                            const selectedTimeline = timeline.getSelectedTimeline()
                            if (selectedTimeline) {
                                root.selectedTimelineIndex = selectedTimeline.index
                                root.selectedSectionIdentifier = selectedTimeline.identifier
                                console.log(LoggingCategories.contentSettings, "Initial load: selecting monitor 0 with timeline", selectedTimeline.index, selectedTimeline.identifier)
                                root.isInitialLoad = false
                                monitorSelection.selectMonitorAt(0)
                            }
                        }
                    }
                    onSelectedTimelineIndexChanged: {
                        const selectedTimeline = timeline.getSelectedTimeline()
                        console.log(LoggingCategories.contentSettings, "onSelectedTimelineIndexChanged, isInitialLoad:", root.isInitialLoad)
                        if (!selectedTimeline) {
                            console.error(LoggingCategories.contentSettings, "Invalid selectedTimeline")
                            return
                        }
                        root.selectedTimelineIndex = selectedTimeline.index
                        root.selectedSectionIdentifier = selectedTimeline.identifier

                        if (root.isInitialLoad) {
                            // This path shouldn't normally be hit, but just in case
                            console.log(LoggingCategories.contentSettings, "Initial load via selectedTimelineIndexChanged: selecting monitor 0")
                            root.isInitialLoad = false
                            monitorSelection.selectMonitorAt(0)
                        } else {
                            // User clicked timeline: mark for monitor reload handler
                            root.timelineSwitching = true
                            console.log(LoggingCategories.contentSettings, "Set timelineSwitching to true")
                        }
                    }
                }
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: App.globalVariables.isBasicVersion()

                    MultiEffect {
                        anchors.fill: parent
                        source: timeline
                        blurEnabled: true
                        blur: 0.8
                        blurMax: 32
                        brightness: -0.1
                    }

                    Column {
                        anchors {
                            horizontalCenter: parent.horizontalCenter
                            bottom: parent.bottom
                            bottomMargin: 5
                        }
                        spacing: 10

                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            color: Material.secondaryTextColor
                            font.pointSize: 16
                            text: qsTr("Get Pro version to unlock timeline wallpaper")
                            horizontalAlignment: Text.AlignHCenter
                        }

                        Button {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: qsTr("Learn More")
                            onClicked: {
                                screenPlayProView.open()
                            }
                        }
                    }

                    ScreenPlayProPopup {
                        id: screenPlayProView
                        modalSource: root.modalSource
                    }
                }
            }
        }

        Rectangle {
            id: monitorsSettingsWrapper

            color: Material.theme === Material.Light ? "white" : Material.background
            radius: 5
            layer.enabled: true
            layer.effect: ElevationEffect {
                elevation: 4
            }
            clip: true
            Layout.fillWidth: true
            Layout.fillHeight: true

            Item {
                id: itmLeftWrapper

                width: parent.width * 0.5

                anchors {
                    top: parent.top
                    left: parent.left
                    bottom: parent.bottom
                    margins: 10
                }

                SectionLabel {
                    id: monitorsLabel
                    text: qsTr("Monitors")
                    anchors {
                        top: parent.top
                        topMargin: 10
                        left: parent.left
                        leftMargin: 10
                    }
                }

                MonitorSelection {
                    id: monitorSelection

                    bgRadius: 3
                    height: 200
                    width: parent.width * 0.9
                    multipleMonitorsSelectable: false
                    monitorWithoutContentSelectable: false
                    timelineSwitching: root.timelineSwitching
                    onSelected: function (index) {
                        App.monitorListModel.setSelectedIndex(index)
                    }

                    onDeselected: function () {
                        defaultVideoControls.visible = false
                        defaultGodotControls.visible = false
                        customPropertiesGridView.visible = false
                        root.selectedWallpaperTitle = ""
                        root.selectedInstallType = SPCore.ContentTypes.InstalledType.Unknown
                    }

                    onRequestProjectSettings: function (index, installedType, appID) {
                        console.log(LoggingCategories.contentSettings, "Selected index:", index, "type:", installedType, "appID: ", appID)
                        if (root.selectedInstallType !== installedType) {
                            defaultVideoControls.visible = false
                            customPropertiesGridView.visible = false
                        }
                        root.selectedInstallType = installedType

                        console.log(LoggingCategories.contentSettings, installedType, SPCore.ContentTypes.InstalledType.VideoWallpaper)
                        root.selectedMonitorIndex = index
                        wallpaperControlsWrapper.updateControls()
                    }
                    onRequestRemoveWallpaper: index => {
                        const selectedTimeline = timeline.getSelectedTimeline()
                        if (selectedTimeline === undefined) {
                            console.error(LoggingCategories.contentSettings, "No active timeline to remove wallpaper ", index)
                            return
                        }
                        monitorSelection.enabled = false
                        App.screenPlayManager.removeWallpaperAt(selectedTimeline.index, selectedTimeline.identifier, index).then(result => {
                            monitorSelection.enabled = true
                            if (result.success) {
                                // Reset to update the wallpaper preview image
                                timeline.setActiveWallpaperPreviewImage()
                            } else {
                                InstantPopup.openErrorPopup(Window.window.contentItem, result.message)
                            }
                        })
                    }

                    anchors {
                        top: monitorsLabel.bottom
                        topMargin: 12
                        left: parent.left
                        leftMargin: 10
                    }
                }

                Connections {
                    target: App.monitorListModel
                    function onMonitorReloadCompleted(): void {
                        console.log(LoggingCategories.contentSettings, "ContentSettingsView: onMonitorReloadCompleted, timelineSwitching:", root.timelineSwitching)
                        if (root.timelineSwitching) {
                            console.log(LoggingCategories.contentSettings, "Timeline switching detected, forcing monitor 0 selection")
                            // Force select monitor 0 after timeline data is loaded
                            monitorSelection.selectMonitorAt(0)
                            root.timelineSwitching = false
                        }
                    }
                }
            }

            SectionLabel {
                id: wallpaperSettingsLabel
                text: root.selectedWallpaperTitle === "" ? qsTr("Wallpaper settings") : qsTr("Settings · %1").arg(root.selectedWallpaperTitle)
                elide: Text.ElideRight
                anchors {
                    top: parent.top
                    topMargin: 20
                    left: itmLeftWrapper.right
                    leftMargin: 10
                    right: parent.right
                    rightMargin: 20
                }
            }

            Rectangle {
                id: wallpaperControlsWrapper
                color: Material.theme === Material.Light ? Material.backgroundColor : Qt.darker(Material.backgroundColor)
                radius: 3
                clip: true

                anchors {
                    top: wallpaperSettingsLabel.bottom
                    topMargin: 12
                    right: parent.right
                    rightMargin: 20
                    bottom: parent.bottom
                    bottomMargin: 20
                    left: itmLeftWrapper.right
                    leftMargin: 10
                }

                function updateControls(): void {
                    console.log(LoggingCategories.contentSettings, "updateControls")
                    if (root.selectedInstallType === SPCore.ContentTypes.InstalledType.VideoWallpaper) {
                        const selectedTimeline = timeline.getSelectedTimeline()
                        if (selectedTimeline === undefined) {
                            console.warn(LoggingCategories.contentSettings, "Invalid selected timeline")
                            defaultVideoControls.visible = false
                            defaultGodotControls.visible = false
                            return
                        }
                        customPropertiesGridView.visible = false
                        defaultGodotControls.visible = false
                        defaultVideoControls.visible = true
                        defaultVideoControls.state = "visible"
                        const wallpaperData = App.screenPlayManager.getWallpaperData(root.selectedMonitorIndex, selectedTimeline.index, selectedTimeline.identifier)
                        defaultVideoControls.wallpaperData = wallpaperData
                        defaultVideoControls.monitorIndex = root.selectedMonitorIndex
                        defaultVideoControls.timelineActive = selectedTimeline.lineIndicator.isActive
                        defaultVideoControls.timelineIndex = selectedTimeline.index
                        defaultVideoControls.sectionIdentifier = selectedTimeline.identifier
                        root.selectedWallpaperTitle = wallpaperData ? wallpaperData.title : ""
                        root.selectedWallpaperTimelineActive = selectedTimeline.lineIndicator.isActive
                        return
                    }
                    if (root.selectedInstallType === SPCore.ContentTypes.InstalledType.GodotWallpaper) {
                        const selectedTimeline = timeline.getSelectedTimeline()
                        if (selectedTimeline === undefined) {
                            console.warn(LoggingCategories.contentSettings, "Invalid selected timeline")
                            defaultVideoControls.visible = false
                            defaultGodotControls.visible = false
                            return
                        }
                        customPropertiesGridView.visible = false
                        defaultVideoControls.visible = false
                        defaultGodotControls.visible = true
                        defaultGodotControls.state = "visible"
                        const wallpaperData = App.screenPlayManager.getWallpaperData(root.selectedMonitorIndex, selectedTimeline.index, selectedTimeline.identifier)
                        defaultGodotControls.wallpaperData = wallpaperData
                        defaultGodotControls.monitorIndex = root.selectedMonitorIndex
                        defaultGodotControls.timelineActive = selectedTimeline.lineIndicator.isActive
                        defaultGodotControls.timelineIndex = selectedTimeline.index
                        defaultGodotControls.sectionIdentifier = selectedTimeline.identifier
                        root.selectedWallpaperTitle = wallpaperData ? wallpaperData.title : ""
                        root.selectedWallpaperTimelineActive = selectedTimeline.lineIndicator.isActive
                        return
                    }
                    if (root.selectedInstallType === SPCore.ContentTypes.InstalledType.QMLWallpaper || root.selectedInstallType === SPCore.ContentTypes.InstalledType.WebsiteWallpaper) {
                        let success = App.screenPlayManager.projectSettingsAtMonitorIndex(root.selectedMonitorIndex, root.selectedTimelineIndex, root.selectedSectionIdentifier)
                        if (!success) {
                            console.error(LoggingCategories.contentSettings, "Unable to get requested settings from index: ", root.selectedTimelineIndex)
                            customPropertiesGridView.visible = false
                            defaultVideoControls.visible = false
                            defaultGodotControls.visible = false
                            return
                        }
                        const selectedTimeline = timeline.getSelectedTimeline()
                        if (selectedTimeline === undefined) {
                            console.log(LoggingCategories.contentSettings, "Invalid selected timeline")
                            return
                        }
                        customPropertiesGridView.timelineActive = selectedTimeline.lineIndicator.isActive
                        customPropertiesGridView.timelineIndex = selectedTimeline.index
                        customPropertiesGridView.sectionIdentifier = selectedTimeline.identifier
                        customPropertiesGridView.selectedMonitorIndex = root.selectedMonitorIndex
                        customPropertiesGridView.projectSettingsListmodelRef = App.screenPlayManager.projectSettingsListModel
                        console.log(LoggingCategories.contentSettings, customPropertiesGridView.timelineActive, customPropertiesGridView.timelineIndex, customPropertiesGridView.sectionIdentifier, customPropertiesGridView.selectedMonitorIndex, customPropertiesGridView.projectSettingsListmodelRef)
                        qmlFpsControl.monitorIndex = root.selectedMonitorIndex
                        qmlFpsControl.timelineIndex = selectedTimeline.index
                        qmlFpsControl.sectionIdentifier = selectedTimeline.identifier
                        const qmlWallpaperData = App.screenPlayManager.getWallpaperData(root.selectedMonitorIndex, selectedTimeline.index, selectedTimeline.identifier)
                        qmlFpsControl.wallpaperData = qmlWallpaperData
                        root.selectedWallpaperTitle = qmlWallpaperData ? qmlWallpaperData.title : ""
                        root.selectedWallpaperTimelineActive = selectedTimeline.lineIndicator.isActive
                        customPropertiesGridView.visible = true
                        defaultVideoControls.visible = false
                        defaultGodotControls.visible = false
                        return
                    }
                }

                Text {
                    objectName: "wallpaperSettingsHint"
                    anchors.centerIn: parent
                    width: parent.width - 80
                    visible: !defaultVideoControls.visible && !defaultGodotControls.visible && !customPropertiesGridView.visible
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: App.screenPlayManager.activeWallpaperCounter > 0 ? qsTr("Select a monitor to change the settings of its wallpaper.") : qsTr("No wallpaper is running. Start one from Installed, then set it up here.")
                    font.family: App.settings.font
                    font.pointSize: 11
                    color: Material.secondaryTextColor
                }

                DefaultVideoControls {
                    id: defaultVideoControls
                    anchors.fill: parent
                    anchors.margins: 10
                    visible: false
                }

                DefaultGodotControls {
                    id: defaultGodotControls
                    anchors.fill: parent
                    anchors.margins: 10
                    visible: false
                }

                // FPS limit control for QML/Website wallpapers, which otherwise
                // only show their custom project properties in the grid below.
                WallpaperFpsControl {
                    id: qmlFpsControl
                    visible: customPropertiesGridView.visible
                    anchors {
                        top: parent.top
                        left: parent.left
                        right: parent.right
                        margins: 20
                    }
                }

                SPCore.MaterialGridView {
                    id: customPropertiesGridView
                    property var projectSettingsListmodelRef
                    property int selectedMonitorIndex
                    property bool timelineActive
                    property int timelineIndex
                    property string sectionIdentifier

                    boundsBehavior: Flickable.DragOverBounds

                    cellWidth: 340
                    cellHeight: 50
                    cacheBuffer: 10000
                    clip: true
                    anchors {
                        top: qmlFpsControl.bottom
                        topMargin: 10
                        left: parent.left
                        right: parent.right
                        bottom: parent.bottom
                        margins: 10
                    }
                    visible: false
                    model: customPropertiesGridView.projectSettingsListmodelRef

                    delegate: MonitorsProjectSettingItem {
                        id: delegate
                        width: parent.width - 40
                        height: 30
                        selectedMonitorIndex: root.selectedMonitorIndex
                        projectSettingsListmodelRef: customPropertiesGridView.projectSettingsListmodelRef
                        timelineActive: customPropertiesGridView.timelineActive
                        timelineIndex: customPropertiesGridView.timelineIndex
                        sectionIdentifier: customPropertiesGridView.sectionIdentifier
                    }

                    ScrollBar.vertical: ScrollBar {
                        snapMode: ScrollBar.SnapOnRelease
                        policy: ScrollBar.AlwaysOn
                    }
                }
            }
        }
    }
}
