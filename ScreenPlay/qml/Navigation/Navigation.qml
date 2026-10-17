import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl
import QtQuick.Controls.impl
import QtQuick.Effects
import ScreenPlayCore as SPCore
import ScreenPlay
import "../Components"

Rectangle {
    id: root

    property string currentNavigationName: "Installed"
    property var navArray: [navCreate, navWorkshop, navInstalled, navContentSettings, navCommunity, navSettings]
    property bool navActive: true
    property Item modalSource
    property int iconWidth: 16
    property int iconHeight: iconWidth
    property bool isSmallScreen: width < 1366

    signal changePage(string name)

    function setActive(active) {
        navActive = active
        if (active)
            root.state = "enabled"
        else
            root.state = "disabled"
    }
    function setNavigation(name) {
        for (var i = 0; i < navArray.length; i++) {
            if (navArray[i].objectName === name) {
                navArray[i].state = "active"
                root.currentNavigationName = name
                tabBar.currentIndex = navArray[i].index
            } else {
                navArray[i].state = "inactive"
            }
        }
    }

    function onPageChanged(name) {
        if (!navActive)
            return
        root.changePage(name)
        setNavigation(name)
    }

    implicitWidth: 1366
    implicitHeight: 60
    color: Material.theme === Material.Light ? "white" : Material.background
    layer.enabled: true
    layer.effect: ElevationEffect {
        elevation: 2
    }

    Connections {
        function onRequestNavigationActive(isActive) {
            root.setActive(isActive)
        }

        function onRequestNavigation(nav) {
            root.onPageChanged(nav)
        }

        target: App.uiAppStateSignals
    }

    component CustomTabButton: TabButton {
        icon.height: 16
        icon.width: 16
        font.pointSize: 12
        height: parent.height
        width: implicitWidth
        property int index: 0
        background: Item {}
        font.capitalization: Font.MixedCase
    }
    RowLayout {
        spacing: 10
        anchors {
            fill: parent
            leftMargin: 10
            rightMargin: 10
        }

        TabBar {
            id: tabBar
            currentIndex: 2
            Layout.fillHeight: true
            Layout.topMargin: 8

            spacing: 0

            CustomTabButton {
                id: navCreate
                index: 0
                icon.height: 22
                icon.width: 22
                text: qsTr("Create")
                objectName: "Create"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
                onClicked: {
                    root.onPageChanged("Create")
                }
            }

            CustomTabButton {
                id: navWorkshop
                index: 1
                enabled: App.globalVariables.isSteamVersion()
                text: qsTr("Workshop")
                objectName: "Workshop"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_steam.svg"
                onClicked: {
                    root.onPageChanged("Workshop")
                }
            }

            CustomTabButton {
                id: navInstalled
                index: 2
                text: qsTr("Installed") + " " + App.installedListModel.count
                objectName: "Installed"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_installed.svg"
                icon.color: shineColor
                onClicked: {
                    root.onPageChanged("Installed")
                }

                property bool initialLoadDone: false
                property color shineColor: Material.foreground
                property real shineGlow: 0.0

                contentItem: Item {
                    implicitWidth: innerLabel.implicitWidth
                    implicitHeight: innerLabel.implicitHeight

                    // Blurred glow copy rendered behind the sharp label
                    IconLabel {
                        id: glowLabel
                        anchors.fill: parent
                        spacing: navInstalled.spacing
                        mirrored: navInstalled.mirrored
                        display: navInstalled.display
                        icon: navInstalled.icon
                        text: navInstalled.text
                        font: navInstalled.font
                        color: Material.color(Material.Orange)
                        visible: navInstalled.shineGlow > 0
                        layer.enabled: navInstalled.shineGlow > 0
                        layer.effect: MultiEffect {
                            blurEnabled: true
                            blur: navInstalled.shineGlow * 0.9
                            blurMax: 32
                            brightness: navInstalled.shineGlow * 0.5
                        }
                    }

                    // Sharp label on top
                    IconLabel {
                        id: innerLabel
                        anchors.fill: parent
                        spacing: navInstalled.spacing
                        mirrored: navInstalled.mirrored
                        display: navInstalled.display
                        icon: navInstalled.icon
                        text: navInstalled.text
                        font: navInstalled.font
                        color: navInstalled.shineColor
                    }
                }

                SequentialAnimation {
                    id: shineAnimation
                    ParallelAnimation {
                        ColorAnimation {
                            target: navInstalled
                            property: "shineColor"
                            to: Material.color(Material.Orange)
                            duration: 400
                            easing.type: Easing.OutCubic
                        }
                        NumberAnimation {
                            target: navInstalled
                            property: "shineGlow"
                            to: 1.0
                            duration: 400
                            easing.type: Easing.OutCubic
                        }
                    }
                    PauseAnimation {
                        duration: 500
                    }
                    ParallelAnimation {
                        ColorAnimation {
                            target: navInstalled
                            property: "shineColor"
                            to: navInstalled.Material.foreground
                            duration: 700
                            easing.type: Easing.InCubic
                        }
                        NumberAnimation {
                            target: navInstalled
                            property: "shineGlow"
                            to: 0.0
                            duration: 700
                            easing.type: Easing.InCubic
                        }
                    }
                }

                Connections {
                    target: App.installedListModel
                    function onInstalledLoadingFinished() {
                        navInstalled.initialLoadDone = true
                    }
                    function onCountChanged(count: int) {
                        if (!navInstalled.initialLoadDone)
                            return
                        shineAnimation.restart()
                    }
                }
            }

            CustomTabButton {
                id: navContentSettings
                index: 3
                text: qsTr("Configure")
                objectName: "ContentSettings"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_video_settings.svg"
                ToolTip.visible: hovered
                ToolTip.delay: 400
                ToolTip.text: qsTr("Set up the wallpapers and widgets that are running")
                onClicked: {
                    root.onPageChanged("ContentSettings")
                }
            }

            CustomTabButton {
                id: navCommunity
                index: 4
                text: qsTr("Community")
                objectName: "Community"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_community.svg"
                onClicked: {
                    root.onPageChanged("Community")
                }
            }

            CustomTabButton {
                id: navSettings
                index: 5
                text: qsTr("Settings")
                objectName: "Settings"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_settings.svg"
                onClicked: {
                    root.onPageChanged("Settings")
                }
            }
        }
        Item {
            id: spacer
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        AbstractButton {
            id: btnPremiumPopup
            objectName: "btnPremiumPopup"

            readonly property bool isSupporter: !App.globalVariables.isBasicVersion()

            Layout.preferredHeight: 40
            Layout.alignment: Qt.AlignVCenter
            leftPadding: 6
            rightPadding: 16
            hoverEnabled: true
            scale: pressed ? 0.97 : 1
            text: {
                if (isSupporter) {
                    if (root.isSmallScreen)
                        return App.globalVariables.isUltraVersion() ? qsTr("Ultra") : qsTr("Pro")
                    return App.globalVariables.isUltraVersion() ? qsTr("ScreenPlay Ultra") : qsTr("ScreenPlay Pro")
                }
                return root.isSmallScreen ? qsTr("Go Pro") : qsTr("Get ScreenPlay Pro")
            }
            ToolTip.visible: hovered
            ToolTip.delay: 400
            ToolTip.text: isSupporter ? qsTr("Thank you for supporting ScreenPlay!") : qsTr("Interactive 3D wallpapers, Timelines and more")
            onClicked: screenPlayProView.open()

            Behavior on scale {
                NumberAnimation {
                    duration: 120
                    easing.type: Easing.OutCubic
                }
            }

            ScreenPlayProPopup {
                id: screenPlayProView
                modalSource: root.modalSource
            }

            background: Item {
                implicitHeight: 40

                // Animating only on hover: a permanently running gradient would keep
                // the whole manager window redrawing every frame.
                SPCore.RainbowGradient {
                    anchors.fill: parent
                    radius: height / 2
                    running: btnPremiumPopup.hovered
                    opacity: btnPremiumPopup.hovered ? 1 : 0.7

                    Behavior on opacity {
                        NumberAnimation {
                            duration: 200
                        }
                    }
                }

                Rectangle {
                    anchors {
                        fill: parent
                        margins: 1.5
                    }
                    radius: height / 2
                    color: root.color

                    Rectangle {
                        anchors.fill: parent
                        radius: parent.radius
                        color: Material.foreground
                        opacity: btnPremiumPopup.hovered ? 0.06 : 0

                        Behavior on opacity {
                            NumberAnimation {
                                duration: 200
                            }
                        }
                    }
                }
            }

            contentItem: RowLayout {
                spacing: 8

                Image {
                    Layout.preferredWidth: 28
                    Layout.preferredHeight: 28
                    source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"
                    sourceSize: Qt.size(56, 56)
                    fillMode: Image.PreserveAspectFit
                    rotation: btnPremiumPopup.hovered ? -12 : 0

                    Behavior on rotation {
                        NumberAnimation {
                            duration: 250
                            easing.type: Easing.OutBack
                        }
                    }
                }

                Label {
                    text: btnPremiumPopup.text
                    font.pointSize: 11
                    font.weight: Font.DemiBold
                    color: Material.foreground
                }

                Label {
                    visible: btnPremiumPopup.isSupporter
                    text: "💖"
                    font.pointSize: 10
                }
            }
        }

        Control {
            Layout.maximumHeight: 45
            background: Rectangle {
                id: quickActionRowBackground
                color: Material.theme === Material.Light ? Material.backgroundColor : "#242424"
                border.color: Material.theme === Material.Light ? Material.iconDisabledColor : Qt.darker(Material.background)
                border.width: 1
                radius: 3
            }

            contentItem: RowLayout {
                id: quickActionRow
                height: 45
                spacing: 0

                property bool contentActive: App.screenPlayManager.activeWallpaperCounter > 0 || App.screenPlayManager.activeWidgetsCounter > 0

                ToolButton {
                    id: miMuteAll
                    objectName: "miMuteAll"
                    height: 45
                    Layout.alignment: Qt.AlignVCenter
                    icon.source: App.screenPlayManager.isMuted ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_volume_mute.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_volume.svg"
                    icon.width: root.iconWidth
                    icon.height: root.iconHeight
                    enabled: quickActionRow.contentActive

                    onClicked: App.screenPlayManager.isMuted = !App.screenPlayManager.isMuted

                    hoverEnabled: true
                    ToolTip.text: qsTr("Mute/Unmute all Wallpaper")
                    ToolTip.visible: hovered
                }
                ToolButton {
                    id: miStopAll
                    objectName: "miStopAll"
                    height: 45
                    enabled: quickActionRow.contentActive
                    Layout.alignment: Qt.AlignVCenter
                    icon.source: App.screenPlayManager.isPaused ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_play.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_pause.svg"
                    icon.width: root.iconWidth
                    icon.height: root.iconHeight
                    onClicked: App.screenPlayManager.isPaused = !App.screenPlayManager.isPaused

                    hoverEnabled: true
                    ToolTip.text: qsTr("Pause/Play all Wallpaper")
                    ToolTip.visible: hovered
                }
                ToolButton {
                    id: miWidgetsEditMode
                    objectName: "miWidgetsEditMode"
                    height: 45
                    Layout.alignment: Qt.AlignVCenter
                    checkable: true
                    checked: App.screenPlayManager.widgetsEditMode
                    clip: true
                    display: AbstractButton.TextBesideIcon
                    text: App.screenPlayManager.widgetsEditMode ? qsTr("Finish") : ""
                    icon.source: App.screenPlayManager.widgetsEditMode ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_done.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_move.svg"
                    icon.width: root.iconWidth
                    icon.height: root.iconHeight
                    enabled: App.screenPlayManager.activeWidgetsCounter > 0

                    onClicked: App.screenPlayManager.widgetsEditMode = !App.screenPlayManager.widgetsEditMode

                    hoverEnabled: true
                    ToolTip.text: qsTr("Move Widgets")
                    ToolTip.visible: hovered && !App.screenPlayManager.widgetsEditMode

                    // Slide the label in/out by animating the width the layout reads.
                    Behavior on implicitWidth {
                        NumberAnimation {
                            duration: 200
                            easing.type: Easing.OutCubic
                        }
                    }

                    // Plain stored value, NOT a binding to activeWidgetsCounter: a binding
                    // would always equal the current count, so "count increased" never fires.
                    property int lastWidgetsCount: 0
                    Component.onCompleted: lastWidgetsCount = App.screenPlayManager.activeWidgetsCounter

                    Connections {
                        target: App.screenPlayManager
                        function onActiveWidgetsCounterChanged() {
                            const current = App.screenPlayManager.activeWidgetsCounter
                            // Adding a Widget drops the user straight into edit mode so they can
                            // place it; the labeled button then shows how to finish.
                            if (current > miWidgetsEditMode.lastWidgetsCount)
                                App.screenPlayManager.widgetsEditMode = true
                            // The button is disabled without widgets, so it could
                            // no longer be used to leave edit mode.
                            if (current === 0)
                                App.screenPlayManager.widgetsEditMode = false
                            miWidgetsEditMode.lastWidgetsCount = current
                        }
                    }
                }
                ToolButton {
                    id: miCloseAll
                    objectName: "miCloseAll"
                    height: 45
                    enabled: quickActionRow.contentActive
                    Layout.alignment: Qt.AlignVCenter
                    icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_close.svg"
                    icon.width: root.iconWidth
                    icon.height: root.iconHeight
                    onClicked: {
                        // true -> saves profiles.json, for widgets and wallpapers alike
                        App.screenPlayManager.removeAllRunningWidgets(true)
                        App.screenPlayManager.removeAllRunningWallpapers(true).then(result => {
                            if (!result.success) {
                                InstantPopup.openErrorPopup(root, result.message)
                                btnReset.resetting = false
                                return
                            }
                        })
                    }

                    hoverEnabled: true
                    ToolTip.text: qsTr("Stop All Running Content")
                    ToolTip.visible: hovered
                }
            }
        }
    }

    states: [
        State {
            name: "enabled"
        },
        State {
            name: "disabled"

            PropertyChanges {
                target: tabBar
                opacity: 0.3
            }
        }
    ]
    transitions: [
        Transition {
            from: "*"
            to: "*"

            PropertyAnimation {
                target: tabBar
                duration: 300
            }
        }
    ]
}
