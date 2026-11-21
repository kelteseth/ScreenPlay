import QtQml
import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlay
import ScreenPlayCore
import QtCore as QCore
import "Installed" as Installed
import "Navigation" as Navigation
import "Components" as Components

ApplicationWindow {
    id: applicationWindow
    color: Material.theme === Material.Dark ? Qt.darker(Material.backgroundColor) : Material.backgroundColor
    // Set visible if the -silent parameter was not set (see app.cpp end of constructor).
    visible: false
    width: 1400
    height: 810

    minimumHeight: 450
    minimumWidth: 1050

    Component.onCompleted: {
        applicationWindow.setTheme(App.settings.theme)
        if (!App.settings.silentStart) {
            App.showDockIcon(true)
            applicationWindow.show()
            applicationWindow.raise()
        }

        const isSteamVersion = App.globalVariables.isSteamVersion()
        let platform = ""
        if (isSteamVersion) {
            platform = qsTr("Steam")
        } else {
            platform = qsTr("Standalone")
        }
        let featureLevel = ""
        if (App.globalVariables.isProVersion()) {
            featureLevel = qsTr("Pro")
        } else if (App.globalVariables.isUltraVersion()) {
            featureLevel = qsTr("Ultra")
        } else {
            featureLevel = qsTr("Standard")
        }
        applicationWindow.title = "Open Source ScreenPlay v" + App.version() + " " + featureLevel + " " + platform

        stackView.push("qrc:/qt/qml/ScreenPlay/qml/Installed/InstalledView.qml", {
            "modalSource": content
        })
    }

    Connections {
        target: App.settings
        function onThemeChanged(theme) {
            applicationWindow.setTheme(theme)
        }
    }

    function setTheme(theme) {
        switch (theme) {
        case Settings.Theme.System:
            applicationWindow.Material.theme = Material.System
            break
        case Settings.Theme.Dark:
            applicationWindow.Material.theme = Material.Dark
            break
        case Settings.Theme.Light:
            applicationWindow.Material.theme = Material.Light
            break
        }
    }

    Connections {
        function onRequestRaise() {
            App.showDockIcon(true)
            applicationWindow.show()
            applicationWindow.raise()
            applicationWindow.requestActivate()
        }
        target: App.screenPlayManager
    }

    Connections {
        target: App
        function onIsExitingChanged() {
            // Popups render above the closing overlay.
            exitDialog.close()
            App.uiAppStateSignals.hideInstalledDrawer()
        }
        function onRequestExit() {
            crashOnExitWorkaround.forceActiveFocus()
            Qt.exit(0)
        }
    }
    FocusScope {
        id: crashOnExitWorkaround
    }

    // Partial workaround for
    // https://bugreports.qt.io/browse/QTBUG-86047
    Material.accent: Material.color(Material.Orange)
    onVisibilityChanged: {
        if (applicationWindow.visibility !== 2)
            return
    }

    onClosing: close => {
        close.accepted = false
        if (App.screenPlayManager.activeWallpaperCounter === 0 && App.screenPlayManager.activeWidgetsCounter === 0) {
            App.exit()
        }
        if (App.settings.alwaysMinimize) {
            applicationWindow.hide()
            App.showDockIcon(false)
            return
        }
        content.openExitDialog()
    }

    // Frame pacing diagnostics (Ctrl+Shift+F). Collection only runs while
    // the overlay is visible.
    Components.ClosingOverlay {
        parent: applicationWindow.contentItem
        anchors.fill: parent
        z: 9000
    }

    FrameStatsOverlay {
        id: frameStatsOverlay
        stats: App.frameStats
        parent: applicationWindow.contentItem
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 60
        z: 9999
    }
    Shortcut {
        sequence: "Ctrl+Shift+F"
        context: Qt.ApplicationShortcut
        onActivated: {
            frameStatsOverlay.shown = !frameStatsOverlay.shown
            // Mirror the overlay in every connected wallpaper process.
            App.screenPlayManager.setWallpaperFrameStats(frameStatsOverlay.shown)
        }
    }

    Item {
        id: content
        objectName: "mainContent"
        // The window itself is outside the item tree chuck can address, so
        // tests read window state through these mirrors.
        property bool windowVisible: applicationWindow.visible
        property string windowTitle: applicationWindow.title
        anchors.fill: parent

        function openExitDialog(): void {
            exitDialog.open()
        }
        function switchPage(name: string): void {
            // Disable self reloading, because creates issues with the steam plugin loading/unloading
            if (nav.currentNavigationName === name)
                return
            stackView.replace(`qrc:/qt/qml/ScreenPlay/qml/${name}/${name}View.qml`, {
                "modalSource": content
            })
            nav.setNavigation(name)
        }

        Navigation.ExitPopup {
            id: exitDialog
            applicationWindow: applicationWindow
            modalSource: content
            onAboutToShow: App.uiAppStateSignals.hideInstalledDrawer()
        }

        Installed.InstalledContentMigrationPopup {
            modalSource: content
        }

        TrayIcon {
            applicationWindow: applicationWindow
        }

        Components.ErrorManagerPopup {
            id: errorManagerPopup
            modalSource: content
        }

        Connections {
            function onRequestNavigation(nav) {
                content.switchPage(nav)
            }

            target: App.uiAppStateSignals
        }

        StackView {
            id: stackView
            objectName: "stackView"
            property int duration: 300

            anchors {
                top: nav.bottom
                right: parent.right
                bottom: parent.bottom
                left: parent.left
            }

            replaceEnter: Transition {
                OpacityAnimator {
                    from: 0
                    to: 1
                    duration: stackView.duration
                    easing.type: Easing.InOutQuart
                }

                ScaleAnimator {
                    from: 0.8
                    to: 1
                    duration: stackView.duration
                    easing.type: Easing.InOutQuart
                }
            }

            replaceExit: Transition {
                OpacityAnimator {
                    from: 1
                    to: 0
                    duration: stackView.duration
                    easing.type: Easing.InOutQuart
                }

                ScaleAnimator {
                    from: 1
                    to: 0.8
                    duration: stackView.duration
                    easing.type: Easing.InOutQuart
                }
            }
        }
        Navigation.Navigation {
            id: nav
            objectName: "navigation"
            modalSource: content
            anchors {
                top: parent.top
                right: parent.right
                left: parent.left
            }

            onChangePage: function (name) {
                content.switchPage(name)
            }
        }
    }
}
