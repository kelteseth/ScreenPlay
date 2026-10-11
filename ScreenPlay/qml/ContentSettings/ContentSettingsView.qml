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

Popup {
    id: root
    focus: true
    property string selectedSectionIdentifier
    property int selectedTimelineIndex
    property int selectedMonitorIndex
    property int selectedInstallType
    property Item modalSource
    property int maxWidth: 1200
    property bool timelineSwitching: false
    property bool isInitialLoad: false
    // Title of the currently selected wallpaper, shown as the header above the
    // controls card (mirrors the "Wallpaper Configuration" headline on the left).
    property string selectedWallpaperTitle: ""
    property bool selectedWallpaperTimelineActive: false
    width: Math.min(Math.max(modalSource.width - 20, applicationWindow.minimumWidth), maxWidth)
    height: Math.min(Math.max(modalSource.height - 20, applicationWindow.minimumHeight), 800)

    onAboutToHide: {
        // Fixes the ugly transition with
        // our ModalBackgroundBlur on exit
        modal = false
    }

    onAboutToShow: {
        modal = true
        root.isInitialLoad = true
        timeline.reset()
        monitorSelection.resize()
        // Don't select monitor here - wait for timeline selection to complete
    }

    anchors.centerIn: root.modalSource

    modal: true

    Overlay.modal: SPCore.ModalBackgroundBlur {
        id: blurBg
        sourceItem: root.modalSource
    }
    background: Rectangle {
        anchors.fill: parent
        radius: 4
        layer.enabled: true
        color: Material.theme === Material.Light ? "white" : Material.background

        layer.effect: ElevationEffect {
            elevation: 6
        }
    }
    Connections {
        function onRequestToggleWallpaperConfiguration(): void {
            root.open()
        }

        target: App.uiAppStateSignals
    }
    ColumnLayout {

        anchors {
            fill: parent
            margins: 10
        }

        Rectangle {
            id: timelineWrapper
            color: Material.theme === Material.Light ? Material.backgroundColor : "#242424"
            border.color: "#44FFD700"
            border.width: 1
            radius: 3
            Layout.fillWidth: true
            Layout.preferredHeight: 240

            ColumnLayout {
                spacing: 10

                anchors {
                    fill: parent
                    margins: 20
                }

                Text {
                    text: qsTr("Timeline")
                    font.pointSize: 21
                    color: Material.primaryTextColor
                    font.family: App.settings.font
                    font.weight: Font.Light
                    Layout.fillWidth: true
                    Layout.preferredHeight: 30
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

        Item {
            id: monitorsSettingsWrapper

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

                Text {
                    id: txtHeadline

                    text: qsTr("Wallpaper Configuration")
                    font.pointSize: 21
                    color: Material.primaryTextColor
                    font.family: App.settings.font
                    font.weight: Font.Light
                    width: 400

                    anchors {
                        top: parent.top
                        topMargin: 10
                        left: parent.left
                        leftMargin: 20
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
                        top: txtHeadline.bottom
                        topMargin: 20
                        left: parent.left
                        leftMargin: 20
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

                RowLayout {
                    spacing: 5

                    anchors {
                        top: monitorSelection.bottom
                        right: parent.right
                        left: parent.left
                        margins: 20
                    }

                    Button {
                        id: btnRemoveAllWallpaper

                        text: {
                            const count = App.screenPlayManager.activeWallpaperCounter
                            if (count === 0) {
                                qsTr("No active Wallpaper")
                            } else {
                                return qsTr("Remove all") + " " + App.screenPlayManager.activeWallpaperCounter + " " + qsTr("running Wallpaper")
                            }
                        }
                        Material.background: Material.accent
                        highlighted: true
                        font.family: App.settings.font
                        enabled: App.screenPlayManager.activeWallpaperCounter > 0
                        onClicked: {
                            App.screenPlayManager.removeAllRunningWallpapers(true).then(result => {
                                if (!result.success) {
                                    InstantPopup.openErrorPopup(timeline, result.message)
                                }
                            })
                        }
                    }

                    Button {
                        id: btnRemoveAllWidgets

                        text: {
                            const count = App.screenPlayManager.activeWidgetsCounter
                            if (count === 0) {
                                qsTr("No active Widgets")
                            } else {
                                return qsTr("Remove all") + " " + App.screenPlayManager.activeWidgetsCounter + " " + qsTr("running Widgets")
                            }
                        }

                        Material.background: Material.accent
                        Material.foreground: Material.primaryTextColor
                        highlighted: true
                        font.family: App.settings.font
                        enabled: App.screenPlayManager.activeWidgetsCounter > 0
                        onClicked: {
                            if (!App.screenPlayManager.removeAllRunningWidgets(true))
                                console.error(LoggingCategories.contentSettings, "Unable to close all widgets!")
                        }
                    }
                    Item {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                    }
                }
            }

            Text {
                id: txtWallpaperTitle

                text: root.selectedWallpaperTitle
                visible: text.length > 0
                font.pointSize: 21
                font.weight: Font.Light
                font.family: App.settings.font
                color: root.selectedWallpaperTimelineActive ? Material.primaryTextColor : Material.secondaryTextColor
                elide: Text.ElideRight

                anchors {
                    top: parent.top
                    topMargin: 20
                    left: itmLeftWrapper.right
                    leftMargin: 20
                    right: parent.right
                    rightMargin: 40
                }
            }

            Rectangle {
                id: wallpaperControlsWrapper
                color: Material.theme === Material.Light ? Material.backgroundColor : Qt.darker(Material.backgroundColor)
                radius: 3
                clip: true

                anchors {
                    top: parent.top
                    topMargin: 75
                    right: parent.right
                    rightMargin: 40
                    bottom: parent.bottom
                    bottomMargin: 30
                    left: itmLeftWrapper.right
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

            SPCore.MaterialSnackBar {
                id: snackBar

                Connections {
                    function onProfilesSaved() {
                        if (root.opened)
                            snackBar.show(qsTr("Profile saved successfully!"))
                    }

                    target: App.screenPlayManager
                }
            }
        }
    }
    ToolButton {
        width: 32
        height: width
        icon.width: 16
        icon.height: 16
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/close.svg"
        icon.color: Material.iconColor
        onClicked: root.close()

        anchors {
            top: parent.top
            right: parent.right
        }
    }
}
