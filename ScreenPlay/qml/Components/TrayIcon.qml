import QtQuick
import QtQuick.Window
import Qt.labs.platform
import ScreenPlay

SystemTrayIcon {
    id: root

    property Window applicationWindow
    visible: true
    // macOS: monochrome silhouette + mask=true so the OS recolors the icon to
    // match the menu bar (white on dark mode, black on light, accent on hover).
    // Other platforms keep the colorful .ico — Windows/Linux trays render full color.
    icon.source: Qt.platform.os === "osx" ? "qrc:/qt/qml/ScreenPlay/assets/icons/app_macos.png" : "qrc:/qt/qml/ScreenPlay/assets/icons/app.ico"
    icon.mask: Qt.platform.os === "osx"
    tooltip: qsTr("ScreenPlay - Double click to change you settings.")
    onActivated: function (reason) {
        switch (reason) {
        case SystemTrayIcon.Unknown:
            break
        case SystemTrayIcon.Context:
            break
        case SystemTrayIcon.DoubleClick:
            applicationWindow.show()
            applicationWindow.raise()
            break
        case SystemTrayIcon.Trigger:
            break
        case SystemTrayIcon.MiddleClick:
            break
        }
    }

    function open() {
        App.showDockIcon(true)
        applicationWindow.show()
        applicationWindow.raise()
    }

    menu: Menu {
        MenuItem {
            id: miOpenScreenPlay
            text: qsTr("Open ScreenPlay")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_open_in_new_black.svg"
            icon.mask: true
            onTriggered: {
                root.open()
            }
        }
        MenuItem {
            id: miChangeWallpaperSettings
            text: qsTr("Change Wallpaper settings")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_video_settings.svg"
            icon.mask: true
            onTriggered: {
                root.open()
                App.uiAppStateSignals.setNavigation("Installed")
                App.uiAppStateSignals.setToggleWallpaperConfiguration()
            }
        }
        MenuItem {
            separator: true
        }

        MenuItem {
            text: qsTr("Browse Workshop")
            enabled: App.globalVariables.isSteamVersion()
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_steam.svg"
            icon.mask: true
            onTriggered: {
                root.open()
                App.uiAppStateSignals.setNavigation("Workshop")
            }
        }

        MenuItem {
            id: miCreate
            text: qsTr("Create new Wallpaper or Widgets")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
            icon.mask: true
            onTriggered: {
                root.open()
                App.uiAppStateSignals.setNavigation("Create")
            }
        }
        MenuItem {
            id: miSettings
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_settings.svg"
            icon.mask: true
            text: qsTr("Settings")
            onTriggered: {
                root.open()
                App.uiAppStateSignals.setNavigation("Settings")
            }
        }

        MenuItem {
            separator: true
        }
        MenuItem {
            text: qsTr("Forums and Help")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_supervisor_account.svg"
            icon.mask: true
            onTriggered: {
                Qt.openUrlExternally("https://forum.screen-play.app/")
            }
        }
        MenuItem {
            text: qsTr("Frequently Asked Questions (FAQ)")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_help_center.svg"
            icon.mask: true
            onTriggered: {
                Qt.openUrlExternally("https://kelteseth.gitlab.io/ScreenPlayDocs/frequently-asked-questions/")
            }
        }
        MenuItem {
            separator: true
        }
        MenuItem {
            id: miMuteAll

            text: App.screenPlayManager.isMuted ? qsTr("Unmute all") : qsTr("Mute all")
            icon.source: App.screenPlayManager.isMuted ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_volume_up.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_volume_mute.svg"
            icon.mask: true
            onTriggered: {
                App.screenPlayManager.isMuted = !App.screenPlayManager.isMuted
            }
        }

        MenuItem {
            id: miStopAll

            text: App.screenPlayManager.isPaused ? qsTr("Play all") : qsTr("Pause all")
            icon.source: App.screenPlayManager.isPaused ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_play.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_pause.svg"
            icon.mask: true
            onTriggered: {
                App.screenPlayManager.isPaused = !App.screenPlayManager.isPaused
            }
        }

        MenuItem {
            id: miWidgetsEditMode

            text: App.screenPlayManager.widgetsEditMode ? qsTr("Finish moving widgets") : qsTr("Move widgets")
            icon.source: App.screenPlayManager.widgetsEditMode ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_done.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_move.svg"
            onTriggered: {
                App.screenPlayManager.widgetsEditMode = !App.screenPlayManager.widgetsEditMode
            }
        }

        MenuItem {
            text: qsTr("Quit ScreenPlay")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_cancel_presentation.svg"
            icon.mask: true
            onTriggered: App.exit()
        }
    }
}
