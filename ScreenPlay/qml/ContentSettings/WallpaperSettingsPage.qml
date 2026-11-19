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

    SplitView {
        objectName: "wallpaperSettingsSplit"
        orientation: Qt.Horizontal

        anchors {
            fill: parent
            margins: 20
        }

        handle: Item {
            objectName: "wallpaperSettingsSplitHandle"
            implicitWidth: 20

            Rectangle {
                anchors.centerIn: parent
                width: 4
                height: 48
                radius: 2
                color: parent.SplitHandle.pressed || parent.SplitHandle.hovered ? Material.accent : Material.dividerColor
            }
        }

        ColumnLayout {
            spacing: 20
            SplitView.fillWidth: true
            SplitView.minimumWidth: 400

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
                        id: timelineLabel
                        text: qsTr("Timeline")

                        FreeDuringBetaButton {
                            objectName: "settingsTimelineBetaButton"
                            featureName: qsTr("The timeline")
                            anchors {
                                left: parent.left
                                leftMargin: timelineLabel.contentWidth + 10
                                verticalCenter: parent.verticalCenter
                            }
                        }
                    }

                    Timeline {
                        id: timeline
                        objectNamePrefix: "settingsTimeline"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        visible: !App.globalVariables.isBasicVersion()
                        modalSource: root.modalSource
                        onReady: {
                            // On initial load, we need to explicitly select monitor 0
                            // because selectedTimelineIndexChanged might not fire if index is already 0
                            if (root.isInitialLoad) {
                                const selectedTimeline = timeline.getSelectedTimeline()
                                if (selectedTimeline) {
                                    root.selectedTimelineIndex = selectedTimeline.index
                                    root.selectedSectionIdentifier = selectedTimeline.identifier
                                    root.isInitialLoad = false
                                    monitorSelection.selectMonitorAt(0)
                                }
                            }
                        }
                        onSelectedTimelineIndexChanged: {
                            const selectedTimeline = timeline.getSelectedTimeline()
                            if (!selectedTimeline) {
                                console.error(LoggingCategories.contentSettings, "Invalid selectedTimeline")
                                return
                            }
                            root.selectedTimelineIndex = selectedTimeline.index
                            root.selectedSectionIdentifier = selectedTimeline.identifier

                            // The monitor list still shows the previously selected
                            // timeline here; it is reloaded right after this handler.
                            // Selecting the monitor now would take the wallpaper type
                            // from the old timeline, so wait for the reload.
                            root.isInitialLoad = false
                            root.timelineSwitching = true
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

                    anchors {
                        fill: parent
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
                        objectName: "settingsMonitorSelection"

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
                            customPropertiesGridView.visible = false
                            root.selectedWallpaperTitle = ""
                            root.selectedInstallType = SPCore.ContentTypes.InstalledType.Unknown
                        }

                        onRequestProjectSettings: function (index, installedType, appID) {
                            if (root.selectedInstallType !== installedType)
                                customPropertiesGridView.visible = false
                            root.selectedInstallType = installedType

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
                            if (root.timelineSwitching) {
                                // Force select monitor 0 after timeline data is loaded
                                monitorSelection.selectMonitorAt(0)
                                root.timelineSwitching = false
                            }
                        }
                    }
                }
            }
        }

        // The layer effect item is created as a sibling of its source, so without
        // this wrapper SplitView would adopt it as a third pane.
        Item {
            SplitView.preferredWidth: 440
            SplitView.minimumWidth: 340

            Rectangle {
                id: settingsWrapper
                objectName: "wallpaperSettingsCard"

                anchors.fill: parent
                color: Material.theme === Material.Light ? "white" : Material.background
                radius: 5
                layer.enabled: true
                layer.effect: ElevationEffect {
                    elevation: 4
                }
                clip: true

                SectionLabel {
                    id: wallpaperSettingsLabel
                    text: root.selectedWallpaperTitle === "" ? qsTr("Wallpaper settings") : qsTr("Settings · %1").arg(root.selectedWallpaperTitle)
                    elide: Text.ElideRight
                    anchors {
                        top: parent.top
                        topMargin: 20
                        left: parent.left
                        leftMargin: 20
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
                        left: parent.left
                        leftMargin: 20
                    }

                    function updateControls(): void {
                        let controls = ""
                        switch (root.selectedInstallType) {
                        case SPCore.ContentTypes.InstalledType.VideoWallpaper:
                            controls = "video"
                            break
                        case SPCore.ContentTypes.InstalledType.GodotWallpaper:
                            controls = "godot"
                            break
                        case SPCore.ContentTypes.InstalledType.QMLWallpaper:
                        case SPCore.ContentTypes.InstalledType.HTMLWallpaper:
                        case SPCore.ContentTypes.InstalledType.WebsiteWallpaper:
                            controls = "fps"
                            break
                        }
                        const selectedTimeline = timeline.getSelectedTimeline()
                        if (controls === "" || selectedTimeline === undefined) {
                            customPropertiesGridView.visible = false
                            return
                        }
                        const wallpaperData = App.screenPlayManager.getWallpaperData(root.selectedMonitorIndex, selectedTimeline.index, selectedTimeline.identifier)
                        // A video's settings model only mirrors its volume, which the header already shows.
                        const hasProjectSettings = controls !== "video" && App.screenPlayManager.projectSettingsAtMonitorIndex(root.selectedMonitorIndex, selectedTimeline.index, selectedTimeline.identifier)
                        customPropertiesGridView.timelineActive = selectedTimeline.lineIndicator.isActive
                        customPropertiesGridView.timelineIndex = selectedTimeline.index
                        customPropertiesGridView.sectionIdentifier = selectedTimeline.identifier
                        customPropertiesGridView.selectedMonitorIndex = root.selectedMonitorIndex
                        customPropertiesGridView.projectSettingsListmodelRef = hasProjectSettings ? App.screenPlayManager.projectSettingsListModel : null
                        customPropertiesGridView.wallpaperData = wallpaperData
                        customPropertiesGridView.controls = controls
                        customPropertiesGridView.visible = true
                        // A header set on an existing view is not scrolled into view by itself.
                        Qt.callLater(customPropertiesGridView.positionViewAtBeginning)
                        root.selectedWallpaperTitle = wallpaperData ? wallpaperData.title : ""
                        root.selectedWallpaperTimelineActive = selectedTimeline.lineIndicator.isActive
                    }

                    Text {
                        objectName: "wallpaperSettingsHint"
                        anchors.centerIn: parent
                        width: parent.width - 80
                        visible: !customPropertiesGridView.visible
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        text: App.screenPlayManager.activeWallpaperCounter > 0 ? qsTr("Select a monitor to change the settings of its wallpaper.") : qsTr("No wallpaper is running. Start one from Installed, then set it up here.")
                        font.family: App.settings.font
                        font.pointSize: 11
                        color: Material.secondaryTextColor
                    }

                    // The wallpaper type's own controls are the list header, so
                    // they scroll together with its project.json settings.
                    SPCore.MaterialGridView {
                        id: customPropertiesGridView
                        objectName: "wallpaperSettingsList"
                        property var projectSettingsListmodelRef
                        property int selectedMonitorIndex
                        property bool timelineActive
                        property int timelineIndex
                        property string sectionIdentifier
                        // "video", "godot" or "fps" (QML, HTML and website wallpapers)
                        property string controls
                        property var wallpaperData

                        boundsBehavior: Flickable.DragOverBounds

                        cellWidth: width
                        cellHeight: 50
                        cacheBuffer: 10000
                        clip: true
                        anchors {
                            fill: parent
                            margins: 10
                        }
                        visible: false
                        model: customPropertiesGridView.projectSettingsListmodelRef
                        header: {
                            switch (customPropertiesGridView.controls) {
                            case "video":
                                return videoControlsHeader
                            case "godot":
                                return godotControlsHeader
                            case "fps":
                                return fpsControlsHeader
                            }
                            return null
                        }

                        Component {
                            id: videoControlsHeader

                            DefaultVideoControls {
                                width: customPropertiesGridView.width - 40
                                height: implicitHeight
                                wallpaperData: customPropertiesGridView.wallpaperData
                                monitorIndex: customPropertiesGridView.selectedMonitorIndex
                                timelineActive: customPropertiesGridView.timelineActive
                                timelineIndex: customPropertiesGridView.timelineIndex
                                sectionIdentifier: customPropertiesGridView.sectionIdentifier
                            }
                        }

                        Component {
                            id: godotControlsHeader

                            DefaultGodotControls {
                                width: customPropertiesGridView.width - 40
                                height: implicitHeight
                                wallpaperData: customPropertiesGridView.wallpaperData
                                monitorIndex: customPropertiesGridView.selectedMonitorIndex
                                timelineActive: customPropertiesGridView.timelineActive
                                timelineIndex: customPropertiesGridView.timelineIndex
                                sectionIdentifier: customPropertiesGridView.sectionIdentifier
                            }
                        }

                        Component {
                            id: fpsControlsHeader

                            Item {
                                width: customPropertiesGridView.width - 40
                                height: implicitHeight
                                implicitHeight: fpsControlsColumn.implicitHeight + 10

                                ColumnLayout {
                                    id: fpsControlsColumn
                                    spacing: 0

                                    anchors {
                                        top: parent.top
                                        left: parent.left
                                        right: parent.right
                                    }

                                    SettingHeadline {
                                        objectName: "wallpaperTypeHeadline"
                                        text: {
                                            switch (root.selectedInstallType) {
                                            case SPCore.ContentTypes.InstalledType.HTMLWallpaper:
                                                return qsTr("HTML")
                                            case SPCore.ContentTypes.InstalledType.WebsiteWallpaper:
                                                return qsTr("Website")
                                            }
                                            return qsTr("QML")
                                        }
                                    }

                                    WallpaperFpsControl {
                                        wallpaperData: customPropertiesGridView.wallpaperData
                                        monitorIndex: customPropertiesGridView.selectedMonitorIndex
                                        timelineIndex: customPropertiesGridView.timelineIndex
                                        sectionIdentifier: customPropertiesGridView.sectionIdentifier
                                    }
                                }
                            }
                        }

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
}
