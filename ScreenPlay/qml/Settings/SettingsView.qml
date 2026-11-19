import QtQuick
import QtCore as QCore
import QtQuick.Dialogs
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Effects
import ScreenPlay
import ScreenPlayCore
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

Item {
    id: root
    objectName: "settingsView"

    property Item modalSource

    property bool navigating: false

    function scrollTo(target: Item) {
        navigation.activeTarget = target
        navigating = true
        scrollAnimation.scrollTo(target, Flickable.AlignTop)
        navigating = scrollAnimation.running
    }

    function updateActiveTarget() {
        // A click on an entry near the bottom cannot scroll it to the top, so
        // the clicked entry stays highlighted until the user scrolls by hand.
        if (navigating)
            return
        let active = null
        for (const section of navigation.model) {
            for (const entry of [section, ...(section.children ?? [])]) {
                if (entry.target.visible && entry.target.mapToItem(columnWrapper, 0, 0).y <= flickableWrapper.contentY + 40)
                    active = entry.target
            }
        }
        navigation.activeTarget = active ?? pageGeneral
    }

    SettingsNavigation {
        id: navigation

        width: 284
        model: [
            {
                "key": "general",
                "text": qsTr("General"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_settings.svg",
                "target": pageGeneral,
                "children": [
                    {
                        "key": "autostart",
                        "text": qsTr("Autostart"),
                        "target": settingAutostart
                    },
                    {
                        "key": "tray",
                        "text": qsTr("System tray"),
                        "target": settingAlwaysMinimize
                    },
                    {
                        "key": "telemetry",
                        "text": qsTr("Crash reports"),
                        "target": settingTelemetry
                    },
                    {
                        "key": "contentFolders",
                        "text": qsTr("Content folders"),
                        "target": settingContentFolders
                    },
                    {
                        "key": "language",
                        "text": qsTr("Language"),
                        "target": settingsLanguage
                    },
                    {
                        "key": "theme",
                        "text": qsTr("Theme"),
                        "target": settingsTheme
                    }
                ]
            },
            {
                "key": "wallpaperAndWidgets",
                "text": qsTr("Wallpaper and Widgets"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_build.svg",
                "target": pageWallpaper,
                "children": [
                    {
                        "key": "startMuted",
                        "text": qsTr("Start muted"),
                        "target": settingStartMuted
                    },
                    {
                        "key": "fillMode",
                        "text": qsTr("Fill mode"),
                        "target": cbVideoFillMode
                    },
                    {
                        "key": "graphicsApi",
                        "text": qsTr("Graphics API"),
                        "target": cbGraphicsApi
                    },
                    {
                        "key": "fpsLimit",
                        "text": qsTr("FPS limit"),
                        "target": cbWallpaperFpsLimit
                    },
                    {
                        "key": "widgetTheme",
                        "text": qsTr("Widget theme"),
                        "target": settingsWidgetTheme
                    },
                    {
                        "key": "cornerRadius",
                        "text": qsTr("Widget corner radius"),
                        "target": settingWidgetCornerRadius
                    }
                ]
            },
            {
                "key": "accounts",
                "text": qsTr("Accounts"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_supervisor_account.svg",
                "target": pageAccounts
            },
            {
                "key": "phone",
                "text": qsTr("Phone"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_call.svg",
                "target": pagePhone
            },
            {
                "key": "godot",
                "text": qsTr("Godot Engine"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_code.svg",
                "target": pageGodot,
                "children": [
                    {
                        "key": "godotFps",
                        "text": qsTr("Wallpaper FPS"),
                        "target": cbGodotFps
                    },
                    {
                        "key": "godotScaleMode",
                        "text": qsTr("3D scaling mode"),
                        "target": cbGodot3DScaleMode
                    },
                    {
                        "key": "godotRenderScale",
                        "text": qsTr("3D render scale"),
                        "target": settingGodot3DScale
                    },
                    {
                        "key": "godotDriver",
                        "text": qsTr("Rendering driver"),
                        "target": cbGodotRenderingDriver
                    }
                ]
            },
            {
                "key": "license",
                "text": qsTr("License & Support"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/lock-solid.svg",
                "target": pageLicense
            },
            {
                "key": "about",
                "text": qsTr("About"),
                "icon": "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_cake.svg",
                "target": pageAbout,
                "children": [
                    {
                        "key": "version",
                        "text": qsTr("Version"),
                        "target": settingVersion
                    },
                    {
                        "key": "thirdParty",
                        "text": qsTr("Third party software"),
                        "target": settingThirdParty
                    },
                    {
                        "key": "logs",
                        "text": qsTr("Logs"),
                        "target": settingLogs
                    },
                    {
                        "key": "dataProtection",
                        "text": qsTr("Data protection"),
                        "target": settingDataProtection
                    }
                ]
            }
        ]
        onEntryClicked: target => root.scrollTo(target)
        Component.onCompleted: activeTarget = pageGeneral

        anchors {
            top: parent.top
            topMargin: 20
            bottom: parent.bottom
            bottomMargin: 20
            left: parent.left
            leftMargin: 4
        }
    }

    Flickable {
        id: flickableWrapper
        objectName: "settingsFlickable"

        contentHeight: columnWrapper.childrenRect.height
        contentWidth: width
        flickableDirection: Flickable.VerticalFlick
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AlwaysOn
            snapMode: ScrollBar.SnapOnRelease
        }
        onContentYChanged: root.updateActiveTarget()
        onMovementStarted: scrollAnimation.stop()

        SettingsScrollAnimation {
            id: scrollAnimation

            flickable: flickableWrapper
            onRunningChanged: {
                if (!running)
                    root.navigating = false
            }
        }

        anchors {
            top: parent.top
            topMargin: 20
            bottom: parent.bottom
            bottomMargin: 20
            left: navigation.right
            leftMargin: 20
            right: parent.right
        }

        Column {
            id: columnWrapper

            width: Math.min(parent.width - 40, 900)
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 30

            SettingsPage {
                id: pageGeneral

                header: SettingsHeader {
                    id: headerGeneral

                    text: qsTr("General")
                }

                Column {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20

                    SettingsCheckbox {
                        id: settingAutostart

                        headline: qsTr("Autostart")
                        description: qsTr("ScreenPlay will start with Windows and will setup your Desktop every time for you.")
                        isChecked: App.settings.autostart
                        onCheckboxChanged: function (checked) {
                            App.settings.setAutostart(checked)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsCheckbox {
                        id: settingAlwaysMinimize

                        headline: qsTr("Always minimize to system tray")
                        description: qsTr("When enabled, ScreenPlay will automatically minimize to the system tray instead of showing the exit dialog when closing the main window.")
                        isChecked: App.settings.alwaysMinimize
                        onCheckboxChanged: function (checked) {
                            App.settings.setAlwaysMinimize(checked)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsCheckbox {
                        id: settingTelemetry

                        height: 70
                        headline: qsTr("Send anonymous crash reports and statistics")
                        description: qsTr("Help us make ScreenPlay faster and more stable. All collected data is purely anonymous and only used for development purposes! We use <a href=\"https://sentry.io\">sentry.io</a> to collect and analyze this data. A <b>big thanks to them</b> for providing us with free premium support for open source projects!")
                        isChecked: App.settings.anonymousTelemetry
                        onCheckboxChanged: function (checked) {
                            App.settings.setAnonymousTelemetry(checked)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    Column {
                        id: settingContentFolders
                        width: parent.width
                        spacing: 4

                        Text {
                            x: 20
                            width: parent.width - 40
                            text: qsTr("Content folders")
                            color: Material.foreground
                            font.family: App.settings.font
                            font.pointSize: 12
                            wrapMode: Text.WordWrap
                        }
                        Text {
                            x: 20
                            width: parent.width - 40
                            text: qsTr("Choose which folders the Installed tab shows. New wallpapers and widgets are saved to your own content folder.")
                            color: Material.theme === Material.Light ? Qt.lighter(Material.foreground) : Qt.darker(Material.foreground)
                            font.family: App.settings.font
                            font.pointSize: 10
                            wrapMode: Text.WordWrap
                        }
                        SettingsContentFolder {
                            objectName: "settingSteamContent"
                            visible: App.globalVariables.isSteamVersion()
                            headline: qsTr("Steam Workshop downloads")
                            path: {
                                const steamPath = App.util.toLocal(App.globalVariables.steamWorkshopPath)
                                return steamPath !== "" ? steamPath : qsTr("Not found. It is usually here: %1").arg(App.settings.typicalSteamWorkshopPath())
                            }
                            isChecked: App.settings.includeSteamContent
                            buttonText: qsTr("Set location")
                            onCheckboxChanged: function (checked) {
                                App.settings.setIncludeSteamContent(checked)
                                App.installedListModel.reset()
                            }
                            onButtonPressed: folderDialogSteamLocation.open()

                            FolderDialog {
                                id: folderDialogSteamLocation
                                currentFolder: App.globalVariables.steamWorkshopPath
                                onAccepted: App.settings.setSteamWorkshopPath(folderDialogSteamLocation.selectedFolder)
                            }
                        }
                        SettingsContentFolder {
                            objectName: "settingUserContent"
                            headline: qsTr("Your own content")
                            path: App.util.toLocal(App.globalVariables.localStoragePath)
                            isChecked: App.settings.includeUserContent
                            buttonText: qsTr("Set location")
                            onCheckboxChanged: function (checked) {
                                App.settings.setIncludeUserContent(checked)
                                App.installedListModel.reset()
                            }
                            onButtonPressed: folderDialogSaveLocation.open()

                            FolderDialog {
                                id: folderDialogSaveLocation
                                currentFolder: App.globalVariables.localStoragePath
                                onAccepted: App.settings.setLocalStoragePath(folderDialogSaveLocation.selectedFolder)
                            }
                        }
                        SettingsContentFolder {
                            objectName: "settingExampleContent"
                            headline: qsTr("Example content")
                            path: App.util.toLocal(App.globalVariables.examplesPath())
                            isChecked: App.settings.includeExampleContent
                            onCheckboxChanged: function (checked) {
                                App.settings.setIncludeExampleContent(checked)
                                App.installedListModel.reset()
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: settingsLanguage

                        headline: qsTr("Language")
                        description: qsTr("Set the ScreenPlay UI Language")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.language)
                            model: ListModel {
                                id: lmLangauge
                                ListElement {
                                    value: Settings.Language.En_US
                                    text: "English"
                                }
                                ListElement {
                                    value: Settings.Language.De_DE
                                    text: "German"
                                }
                                ListElement {
                                    value: Settings.Language.Pl_PL
                                    text: "Polish"
                                }
                                ListElement {
                                    value: Settings.Language.It_IT
                                    text: "Italian"
                                }
                                ListElement {
                                    value: Settings.Language.Zh_CN
                                    text: "Chinese - Simplified"
                                }
                                ListElement {
                                    value: Settings.Language.Ru_RU
                                    text: "Russian"
                                }
                                ListElement {
                                    value: Settings.Language.Fr_FR
                                    text: "French"
                                }
                                ListElement {
                                    value: Settings.Language.Es_ES
                                    text: "Spanish"
                                }
                                ListElement {
                                    value: Settings.Language.Ko_KR
                                    text: "Korean"
                                }
                                ListElement {
                                    value: Settings.Language.Vi_VN
                                    text: "Vietnamese"
                                }
                                ListElement {
                                    value: Settings.Language.Pt_BR
                                    text: "Portuguese (Brazil)"
                                }
                                ListElement {
                                    value: Settings.Language.Tr_TR
                                    text: "Turkish"
                                }
                                ListElement {
                                    value: Settings.Language.Nl_NL
                                    text: "Dutch"
                                }
                                ListElement {
                                    value: Settings.Language.Ja_JP
                                    text: "Japanese"
                                }
                                ListElement {
                                    value: Settings.Language.Zh_TW
                                    text: "Chinese - Traditional"
                                }
                                ListElement {
                                    value: Settings.Language.Uk_UA
                                    text: "Ukrainian"
                                }
                                ListElement {
                                    value: Settings.Language.Es_419
                                    text: "Spanish (Latin America)"
                                }
                                ListElement {
                                    value: Settings.Language.Cs_CZ
                                    text: "Czech"
                                }
                                ListElement {
                                    value: Settings.Language.Pt_PT
                                    text: "Portuguese (Portugal)"
                                }
                                ListElement {
                                    value: Settings.Language.Id_ID
                                    text: "Indonesian"
                                }
                                ListElement {
                                    value: Settings.Language.Sv_SE
                                    text: "Swedish"
                                }
                                ListElement {
                                    value: Settings.Language.Da_DK
                                    text: "Danish"
                                }
                                ListElement {
                                    value: Settings.Language.Nb_NO
                                    text: "Norwegian"
                                }
                                ListElement {
                                    value: Settings.Language.Fi_FI
                                    text: "Finnish"
                                }
                                ListElement {
                                    value: Settings.Language.Hu_HU
                                    text: "Hungarian"
                                }
                                ListElement {
                                    value: Settings.Language.Ro_RO
                                    text: "Romanian"
                                }
                                ListElement {
                                    value: Settings.Language.El_GR
                                    text: "Greek"
                                }
                                ListElement {
                                    value: Settings.Language.Bg_BG
                                    text: "Bulgarian"
                                }
                                ListElement {
                                    value: Settings.Language.Th_TH
                                    text: "Thai"
                                }
                            }
                            onActivated: {
                                let language = settingsLanguage.comboBox.currentValue
                                App.settings.setLanguage(language)
                                App.settings.retranslateUI()
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: settingsTheme

                        headline: qsTr("Theme")
                        description: qsTr("Switch dark/light theme")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.theme)
                            model: ListModel {
                                ListElement {
                                    value: Settings.Theme.System
                                    text: qsTr("System Default")
                                }
                                ListElement {
                                    value: Settings.Theme.Dark
                                    text: qsTr("Dark")
                                }
                                ListElement {
                                    value: Settings.Theme.Light
                                    text: qsTr("Light")
                                }
                            }
                            onActivated: {
                                App.settings.setTheme(settingsTheme.comboBox.currentValue)
                            }
                        }
                    }
                }
            }

            SettingsPage {
                id: pageWallpaper

                header: SettingsHeader {
                    id: headerPerformance

                    text: qsTr("Wallpaper and Widgets")
                    image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_build.svg"
                }

                Column {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20

                    SettingsCheckbox {
                        id: settingStartMuted

                        headline: qsTr("Start Wallpaper Muted")
                        description: qsTr("Defaults to a muted wallpaper. You can always change this at a later date in the Configure Content menu.")
                        isChecked: App.settings.startWallpaperMuted
                        onCheckboxChanged: function (checked) {
                            App.settings.setStartWallpaperMuted(checked)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    Loader {
                        width: parent.width
                        active: App.settings.desktopEnvironment === Settings.DesktopEnvironment.OSX
                        sourceComponent: Component {
                            Column {
                                width: parent ? parent.width : 0
                                spacing: 0

                                SettingsCheckbox {
                                    headline: qsTr("Keep Wallpaper On All Spaces")
                                    description: qsTr("Reapply the wallpaper window after Mission Control space changes so it stays visible on every desktop. You need to restart the wallpaper for this setting to take effect.")
                                    isChecked: App.settings.macReapplySpaces
                                    onCheckboxChanged: function (checked) {
                                        App.settings.setMacReapplySpaces(checked)
                                    }
                                }

                                SettingsHorizontalSeperator {}
                            }
                        }
                    }

                    SettingsComboBox {
                        id: cbVideoFillMode

                        headline: qsTr("Default Wallpaper Fill Mode")
                        description: qsTr("Set this property to define how the video is scaled to fit the target area.")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.videoFillMode)
                            model: ListModel {
                                ListElement {
                                    value: Video.FillMode.Stretch
                                    text: qsTr("Stretch")
                                }
                                ListElement {
                                    value: Video.FillMode.Fill
                                    text: qsTr("Fill")
                                }
                                ListElement {
                                    value: Video.FillMode.Contain
                                    text: qsTr("Contain")
                                }
                                ListElement {
                                    value: Video.FillMode.Cover
                                    text: qsTr("Cover")
                                }
                                ListElement {
                                    value: Video.FillMode.Scale_Down
                                    text: qsTr("Scale-Down")
                                }
                            }
                            onActivated: {
                                App.settings.setVideoFillMode(cbVideoFillMode.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: cbGraphicsApi

                        headline: qsTr("Graphics API")
                        description: qsTr("Graphics API for the app window and wallpapers (Note: Godot wallpapers are not affected by this setting). Auto uses Vulkan when available, which keeps frame pacing smooth while wallpapers are running. Requires an app restart to take effect.")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.graphicsApi)
                            model: ListModel {
                                ListElement {
                                    value: ScreenPlayEnums.GraphicsApi.Auto
                                    text: qsTr("Auto (Vulkan if available)")
                                }
                                ListElement {
                                    value: ScreenPlayEnums.GraphicsApi.Vulkan
                                    text: qsTr("Vulkan")
                                }
                                ListElement {
                                    value: ScreenPlayEnums.GraphicsApi.OpenGL
                                    text: qsTr("OpenGL")
                                }
                                ListElement {
                                    value: ScreenPlayEnums.GraphicsApi.DirectX11
                                    text: qsTr("DirectX11 (Windows Only)")
                                }
                                ListElement {
                                    value: ScreenPlayEnums.GraphicsApi.DirectX12
                                    text: qsTr("DirectX12 (Windows Only, HTML wallpapers render in software)")
                                }
                            }
                            onActivated: {
                                App.settings.setGraphicsApi(cbGraphicsApi.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: cbWallpaperFpsLimit

                        headline: qsTr("Video & QML Wallpaper FPS limit")
                        description: qsTr("Default frame rate limit for QML wallpapers (render rate) and video wallpapers (playback is slowed to the chosen rate so the decoder does less work; motion runs slower, which suits ambient videos), both reducing GPU power. This is the default for every wallpaper and can be overridden per wallpaper in the wallpaper configuration. Godot wallpapers use their own FPS setting below.")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.wallpaperFpsLimit)
                            model: ListModel {
                                ListElement {
                                    value: 0
                                    text: qsTr("Unlimited")
                                }
                                ListElement {
                                    value: 1
                                    text: "1 FPS"
                                }
                                ListElement {
                                    value: 6
                                    text: "6 FPS"
                                }
                                ListElement {
                                    value: 12
                                    text: "12 FPS"
                                }
                                ListElement {
                                    value: 24
                                    text: "24 FPS"
                                }
                                ListElement {
                                    value: 30
                                    text: "30 FPS"
                                }
                                ListElement {
                                    value: 60
                                    text: "60 FPS"
                                }
                                ListElement {
                                    value: 90
                                    text: "90 FPS"
                                }
                                ListElement {
                                    value: 120
                                    text: "120 FPS"
                                }
                                ListElement {
                                    value: 144
                                    text: "144 FPS"
                                }
                            }
                            onActivated: {
                                App.settings.setWallpaperFpsLimit(cbWallpaperFpsLimit.comboBox.currentValue)
                                // Apply immediately to every running wallpaper process.
                                App.screenPlayManager.setWallpaperFpsLimit(cbWallpaperFpsLimit.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: settingsWidgetTheme

                        objectName: "cbWidgetTheme"
                        headline: qsTr("Widget theme")
                        description: qsTr("Dark or light widgets, applied live. Follow system switches with your operating system's dark mode.")
                        comboBox {
                            Component.onCompleted: comboBox.currentIndex = comboBox.indexOfValue(App.settings.widgetTheme)
                            model: ListModel {
                                ListElement {
                                    value: Settings.Theme.Dark
                                    text: qsTr("Dark")
                                }
                                ListElement {
                                    value: Settings.Theme.Light
                                    text: qsTr("Light")
                                }
                                ListElement {
                                    value: Settings.Theme.System
                                    text: qsTr("Follow system")
                                }
                            }
                            onActivated: {
                                App.settings.setWidgetTheme(settingsWidgetTheme.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    RowLayout {
                        id: settingWidgetCornerRadius

                        width: parent.width
                        spacing: 20

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            spacing: 6

                            Text {
                                text: qsTr("Widget corner radius")
                                color: Material.foreground
                                font.family: App.settings.font
                                font.pointSize: 12
                            }

                            Text {
                                text: Qt.platform.os === "windows" ? qsTr("Rounds the corners of every widget, applied live. Windows only blurs the widget background at 0, 4 and 8 px; other values show it without blur.") : qsTr("Rounds the corners of every widget, applied live.")
                                color: Material.theme === Material.Light ? Qt.lighter(Material.foreground) : Qt.darker(Material.foreground)
                                font.family: App.settings.font
                                font.pointSize: 10
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        Slider {
                            id: sliderWidgetCornerRadius
                            objectName: "sliderWidgetCornerRadius"
                            from: 0
                            to: 32
                            stepSize: 1
                            snapMode: Slider.SnapAlways
                            value: App.settings.widgetCornerRadius
                            Layout.preferredWidth: 200
                            onMoved: App.settings.setWidgetCornerRadius(value)
                        }

                        Text {
                            text: qsTr("%1 px").arg(sliderWidgetCornerRadius.value)
                            color: Material.foreground
                            font.family: App.settings.font
                            font.pointSize: 11
                            horizontalAlignment: Text.AlignRight
                            Layout.preferredWidth: 44
                            Layout.rightMargin: 20
                        }
                    }
                }
            }

            SettingsAccounts {
                id: pageAccounts

                modalSource: root.modalSource
            }

            SettingsPhone {
                id: pagePhone
            }

            SettingsPage {
                id: pageGodot

                header: SettingsHeader {
                    id: headerGodot

                    text: qsTr("Godot Engine")
                    image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_code.svg"
                }

                Column {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20

                    SettingsComboBox {
                        id: cbGodotFps

                        headline: qsTr("Godot Wallpaper FPS")
                        description: qsTr("Set the target framerate for Godot-based wallpapers. Higher values provide smoother animation but use more system resources.")
                        proFeature: true
                        comboBox {
                            Component.onCompleted: {
                                if (App.globalVariables.isBasicVersion()) {
                                    // For basic version, default to 60 FPS
                                    comboBox.currentIndex = comboBox.indexOfValue(Godot.Fps.Fps60)
                                } else {
                                    comboBox.currentIndex = comboBox.indexOfValue(App.settings.godotFps)
                                }
                            }
                            model: ListModel {
                                ListElement {
                                    value: Godot.Fps.Fps1
                                    text: "1 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps6
                                    text: "6 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps12
                                    text: "12 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps24
                                    text: "24 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps30
                                    text: "30 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps60
                                    text: "60 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps120
                                    text: "120 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Fps144
                                    text: "144 FPS"
                                }
                                ListElement {
                                    value: Godot.Fps.Unlimited
                                    text: qsTr("Unlimited")
                                }
                                ListElement {
                                    value: Godot.Fps.Vsync
                                    text: qsTr("VSync")
                                }
                            }
                            onActivated: {
                                App.settings.setGodotFps(cbGodotFps.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: cbGodot3DScaleMode

                        headline: qsTr("3D Scaling Mode")
                        description: qsTr("Bilinear renders at different resolution to either undersample or supersample. FSR 1.0 (FidelityFX Super Resolution) produces high quality images at fast framerates using spatially-aware upscaling. FSR 2.2 provides even higher quality with temporal antialiasing but is more expensive. Note: FSR modes are only effective with Forward+ rendering.")
                        proFeature: true
                        comboBox {
                            Component.onCompleted: {
                                if (App.globalVariables.isBasicVersion()) {
                                    comboBox.currentIndex = comboBox.indexOfValue(Godot.ScaleMode3D.Bilinear)
                                } else {
                                    comboBox.currentIndex = comboBox.indexOfValue(App.settings.godot3DScaleMode)
                                }
                            }
                            model: ListModel {
                                ListElement {
                                    value: Godot.ScaleMode3D.Bilinear
                                    text: qsTr("Bilinear")
                                }
                                ListElement {
                                    value: Godot.ScaleMode3D.FSR1_0
                                    text: "FSR 1.0"
                                }
                                ListElement {
                                    value: Godot.ScaleMode3D.FSR2_2
                                    text: "FSR 2.2"
                                }
                            }
                            onActivated: {
                                App.settings.setGodot3DScaleMode(cbGodot3DScaleMode.comboBox.currentValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    RowLayout {
                        id: settingGodot3DScale

                        width: parent.width
                        spacing: 20

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.leftMargin: 20
                            spacing: 6

                            Text {
                                text: qsTr("3D Render Scale")
                                color: Material.foreground
                                font.family: App.settings.font
                                font.pointSize: 12
                            }

                            Text {
                                text: qsTr("Scales the 3D render buffer. Values lower than 1.0 speed up rendering at cost of quality (undersampling). Values greater than 1.0 improve quality at high performance cost (supersampling). Range: 0.25 - 2.0")
                                color: Material.theme === Material.Light ? Qt.lighter(Material.foreground) : Qt.darker(Material.foreground)
                                font.family: App.settings.font
                                font.pointSize: 10
                                wrapMode: Text.WordWrap
                                Layout.fillWidth: true
                            }
                        }

                        SpinBox {
                            id: sb3DScale
                            from: 25
                            to: 200
                            stepSize: 5
                            value: Math.round(App.settings.godot3DScale * 100)
                            enabled: !App.globalVariables.isBasicVersion()
                            editable: true
                            Layout.rightMargin: 20

                            property int decimals: 2
                            property real realValue: value / 100

                            validator: DoubleValidator {
                                bottom: Math.min(sb3DScale.from, sb3DScale.to)
                                top: Math.max(sb3DScale.from, sb3DScale.to)
                            }

                            textFromValue: function (value, locale) {
                                return Number(value / 100).toLocaleString(locale, 'f', sb3DScale.decimals)
                            }

                            valueFromText: function (text, locale) {
                                return Math.round(Number.fromLocaleString(locale, text) * 100)
                            }

                            onValueModified: {
                                App.settings.setGodot3DScale(realValue)
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsComboBox {
                        id: cbGodotRenderingDriver

                        headline: qsTr("Rendering Driver")
                        description: qsTr("Sets the rendering backend. Vulkan offers the best performance and features. D3D12 is Windows-only and may work better on some systems. OpenGL3 provides broader compatibility. You must restart the wallpaper for this to take effect.")
                        proFeature: true
                        comboBox {
                            Component.onCompleted: {
                                if (App.globalVariables.isBasicVersion()) {
                                    comboBox.currentIndex = comboBox.indexOfValue(Godot.RenderingDriver.Vulkan)
                                } else {
                                    comboBox.currentIndex = comboBox.indexOfValue(App.settings.godotRenderingDriver)
                                }
                            }
                            model: ListModel {
                                ListElement {
                                    value: Godot.RenderingDriver.Vulkan
                                    text: "Vulkan"
                                }
                                ListElement {
                                    value: Godot.RenderingDriver.D3D12
                                    text: "DirectX 12 (Windows Only)"
                                }
                                ListElement {
                                    value: Godot.RenderingDriver.OpenGL3
                                    text: "OpenGL 3"
                                }
                                ListElement {
                                    value: Godot.RenderingDriver.OpenGL3_Angle
                                    text: "OpenGL 3 ANGLE"
                                }
                            }
                            onActivated: {
                                App.settings.setGodotRenderingDriver(cbGodotRenderingDriver.comboBox.currentValue)
                            }
                        }
                    }
                }
            }

            SettingsPage {
                id: pageLicense

                header: SettingsHeader {
                    id: headerLicense

                    text: qsTr("License & Support")
                    image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/lock-solid.svg"
                }

                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20

                    ColumnLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        spacing: 20

                        Text {
                            text: qsTr("Current Version")
                            color: Material.foreground
                            font.family: App.settings.font
                            font.pointSize: 14
                            font.weight: Font.Medium
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            height: 60
                            color: Material.backgroundColor
                            border.color: Material.dividerColor
                            border.width: 1
                            radius: 4

                            Row {
                                anchors {
                                    left: parent.left
                                    leftMargin: 15
                                    verticalCenter: parent.verticalCenter
                                }
                                spacing: 15

                                Rectangle {
                                    width: 8
                                    height: 8
                                    radius: 4
                                    color: App.globalVariables.isBasicVersion() ? Material.color(Material.Orange) : App.globalVariables.isProVersion() ? Material.color(Material.Blue) : Material.color(Material.Purple)
                                    anchors.verticalCenter: parent.verticalCenter
                                }

                                Column {
                                    spacing: 2
                                    anchors.verticalCenter: parent.verticalCenter

                                    Text {
                                        text: {
                                            var versionText = ""
                                            switch (App.globalVariables.version) {
                                            case ScreenPlayEnums.Version.OpenSourceStandalone:
                                                versionText = "ScreenPlay Open Source (Standalone)"
                                                break
                                            case ScreenPlayEnums.Version.OpenSourceSteam:
                                                versionText = "ScreenPlay Open Source (Steam)"
                                                break
                                            case ScreenPlayEnums.Version.OpenSourceProStandalone:
                                                versionText = "ScreenPlay Pro (Standalone)"
                                                break
                                            case ScreenPlayEnums.Version.OpenSourceProSteam:
                                                versionText = "ScreenPlay Pro (Steam)"
                                                break
                                            case ScreenPlayEnums.Version.OpenSourceUltraStandalone:
                                                versionText = "ScreenPlay Ultra (Standalone)"
                                                break
                                            case ScreenPlayEnums.Version.OpenSourceUltraSteam:
                                                versionText = "ScreenPlay Ultra (Steam)"
                                                break
                                            default:
                                                versionText = "Unknown Version"
                                            }
                                            return versionText
                                        }
                                        color: Material.foreground
                                        font.family: App.settings.font
                                        font.pointSize: 12
                                        font.weight: Font.Medium
                                    }

                                    Text {
                                        text: App.globalVariables.isBasicVersion() ? qsTr("Basic Features") : App.globalVariables.isProVersion() ? qsTr("Pro Features Unlocked") : qsTr("Ultra Features Unlocked")
                                        color: Material.color(Material.Grey, Material.Shade600)
                                        font.family: App.settings.font
                                        font.pointSize: 10
                                    }
                                }
                            }
                        }
                    }

                    SettingsButton {
                        visible: !App.settings.isDeployVersion
                        Layout.fillWidth: true
                        headline: qsTr("Open License File Location")
                        description: qsTr("Opens the folder containing your ScreenPlay license file in Windows Explorer.")
                        buttonText: qsTr("Open Folder")
                        onButtonPressed: {
                            App.util.openFolderInExplorer(App.globalVariables.getLicenseFolderPath())
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.leftMargin: 20
                        Layout.rightMargin: 20
                        spacing: 15

                        // Main content area
                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.horizontalStretchFactor: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? 2 : 3
                            spacing: 15

                            Text {
                                text: App.globalVariables.isProFreeDuringBeta() ? qsTr("ScreenPlay Pro is free during the beta") : App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? qsTr("Thank you for supporting ScreenPlay!") : qsTr("ScreenPlay Premium Benefits")
                                color: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? Material.color(Material.LightGreen) : Material.foreground
                                font.family: App.settings.font
                                font.pointSize: 14
                                font.weight: Font.Medium
                                Layout.fillWidth: true
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.leftMargin: 20
                                spacing: 8

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        color: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? Material.color(Material.LightGreen) : Material.accentColor
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 8
                                    }

                                    Text {
                                        text: qsTr("🎮 Godot Engine 4 - Interactive 3D wallpapers")
                                        color: Material.foreground
                                        font.family: App.settings.font
                                        font.pointSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        color: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? Material.color(Material.LightGreen) : Material.accentColor
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 8
                                    }

                                    Text {
                                        text: qsTr("📅 Smart Timeline - Wallpapers that change with time")
                                        color: Material.foreground
                                        font.family: App.settings.font
                                        font.pointSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        color: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? Material.color(Material.LightGreen) : Material.accentColor
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 8
                                    }

                                    Text {
                                        text: qsTr("💖 Support independent open source development")
                                        color: Material.foreground
                                        font.family: App.settings.font
                                        font.pointSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 10

                                    Rectangle {
                                        width: 6
                                        height: 6
                                        radius: 3
                                        color: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion() ? Material.color(Material.LightGreen) : Material.accentColor
                                        Layout.alignment: Qt.AlignTop
                                        Layout.topMargin: 8
                                    }

                                    Text {
                                        text: qsTr("💝 One time payment - Sustains open source for everyone")
                                        color: Material.foreground
                                        font.family: App.settings.font
                                        font.pointSize: 11
                                        wrapMode: Text.WordWrap
                                        Layout.fillWidth: true
                                    }
                                }
                            }
                        }

                        // Spaceship area for Pro users
                        Item {
                            visible: App.globalVariables.isProVersion() || App.globalVariables.isUltraVersion()
                            Layout.fillWidth: visible
                            Layout.horizontalStretchFactor: visible ? 1 : 0
                            Layout.preferredHeight: 120
                            Layout.alignment: Qt.AlignBottom | Qt.AlignRight

                            Image {
                                id: proSpaceship
                                source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"
                                width: Math.min(parent.width * 0.8, 80)
                                height: width
                                fillMode: Image.PreserveAspectFit
                                anchors.bottom: parent.bottom
                                anchors.right: parent.right
                                anchors.rightMargin: 10

                                SequentialAnimation {
                                    running: proSpaceship.visible
                                    loops: Animation.Infinite

                                    NumberAnimation {
                                        target: proSpaceship.anchors
                                        property: "bottomMargin"
                                        from: 0
                                        to: 16
                                        duration: 1000
                                        easing.type: Easing.InOutQuad
                                    }

                                    NumberAnimation {
                                        target: proSpaceship.anchors
                                        property: "bottomMargin"
                                        from: 16
                                        to: 0
                                        duration: 1000
                                        easing.type: Easing.InOutQuad
                                    }
                                }
                            }
                        }
                    }

                    Button {
                        visible: !App.globalVariables.isProVersion() && !App.globalVariables.isUltraVersion()
                        text: qsTr("🥰 Get ScreenPlay Pro")
                        Material.background: Material.color(Material.Orange)
                        Material.foreground: "white"
                        font.family: App.settings.font
                        font.pointSize: 11
                        height: 50
                        Layout.alignment: Qt.AlignHCenter

                        onClicked: {
                            Qt.openUrlExternally("https://screen-play.app/")
                        }
                    }
                }
            }

            SettingsPage {
                id: pageAbout

                header: SettingsHeader {
                    id: headerAbout

                    text: qsTr("About")
                    image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_cake.svg"
                }

                Column {
                    anchors.fill: parent
                    anchors.margins: 20
                    spacing: 20

                    Column {
                        id: settingsAboutrapperWrapper

                        width: parent.width
                        spacing: 10

                        Item {
                            width: parent.width
                            height: txtHeadline.paintedHeight + txtDescriptionAbout.paintedHeight + wrapperLinks.childrenRect.height + 80

                            Text {
                                id: txtHeadline

                                color: Material.foreground
                                text: qsTr("Thank you for using ScreenPlay")
                                verticalAlignment: Text.AlignVCenter
                                horizontalAlignment: Text.AlignLeft
                                font.pointSize: 16
                                font.family: App.settings.font

                                anchors {
                                    top: parent.top
                                    topMargin: 6
                                    left: parent.left
                                    leftMargin: 20
                                }
                            }

                            Text {
                                id: txtDescriptionAbout

                                text: qsTr("Hi, I'm Elias Steurer also known as Kelteseth and I'm the developer of ScreenPlay. Thank you for using my software. You can follow me to receive updates about ScreenPlay here:")
                                color: Qt.darker(Material.foreground)
                                wrapMode: Text.WordWrap
                                verticalAlignment: Text.AlignTop
                                horizontalAlignment: Text.AlignLeft
                                font.pointSize: 11
                                font.family: App.settings.font
                                width: parent.width * 0.6

                                anchors {
                                    top: txtHeadline.bottom
                                    topMargin: 15
                                    left: parent.left
                                    leftMargin: 20
                                    right: imgLogoHead.left
                                    rightMargin: 60
                                }
                            }

                            RowLayout {
                                id: wrapperLinks

                                spacing: 20

                                anchors {
                                    left: parent.left
                                    margins: 20
                                    bottom: parent.bottom
                                }

                                GrowIconLink {
                                    iconSource: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_github.svg"
                                    url: "https://github.com/kelteseth"
                                    iconColor: Material.foreground
                                }

                                GrowIconLink {
                                    iconSource: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_gitlab.svg"
                                    url: "https://gitlab.com/kelteseth"
                                    iconColor: Colors.gitlab
                                }

                                GrowIconLink {
                                    iconSource: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_bluesky.svg"
                                    url: "https://bsky.app/profile/kelteseth.bsky.social"
                                    iconColor: Colors.bluesky
                                }

                                GrowIconLink {
                                    iconSource: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_twitch.svg"
                                    url: "https://www.twitch.tv/kelteseth/"
                                    iconColor: Colors.twitch(Material.theme === Material.Dark)
                                }

                                GrowIconLink {
                                    iconSource: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_reddit.svg"
                                    url: "https://www.reddit.com/r/ScreenPlayApp/"
                                    iconColor: Colors.reddit
                                }
                            }

                            Image {
                                id: imgLogoHead

                                source: "https://gitlab.com/uploads/-/system/user/avatar/64172/avatar.png"
                                width: 120
                                height: 120
                                visible: false
                                sourceSize: Qt.size(width, height)

                                anchors {
                                    top: txtHeadline.bottom
                                    topMargin: 0
                                    right: parent.right
                                    rightMargin: 20
                                }
                            }

                            Image {
                                id: mask

                                source: "qrc:/qt/qml/ScreenPlay/assets/images/mask_round.svg"
                                sourceSize: Qt.size(width, height)
                                smooth: true
                                width: 120
                                height: 120
                                visible: false
                            }

                            MultiEffect {
                                id: opacityMask
                                anchors.fill: imgLogoHead
                                source: imgLogoHead
                                maskEnabled: true
                                maskSource: mask
                            }
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsButton {
                        id: settingVersion

                        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_launch.svg"
                        headline: qsTr("Version")
                        description: App.settings.buildInfos
                        buttonText: qsTr("Open Changelog")
                        onButtonPressed: Qt.openUrlExternally("https://gitlab.com/kelteseth/ScreenPlay/-/releases")
                    }

                    SettingsHorizontalSeperator {}

                    SettingsButton {
                        id: settingThirdParty

                        headline: qsTr("Third Party Software")
                        description: qsTr("ScreenPlay would not be possible without the work of others. A big thank you to: ")
                        buttonText: qsTr("Licenses")
                        onButtonPressed: {
                            App.util.requestAllLicenses()
                            expanderCopyright.toggle()
                        }
                    }

                    SettingsExpander {
                        id: expanderCopyright

                        Connections {
                            function onAllLicenseLoaded(licensesText) {
                                expanderCopyright.text = licensesText
                            }

                            target: App.util
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsButton {
                        id: settingLogs

                        headline: qsTr("Logs")
                        description: qsTr("If ScreenPlay misbehaves this is a good way to look for answers. This shows all logs and warnings during runtime.")
                        buttonText: qsTr("Show Logs")
                        secondaryButtonText: qsTr("Clear all logs")
                        onSecondaryButtonPressed: {
                            if (!App.settings.clearLogs())
                                InstantPopup.openErrorPopup(root, qsTr("Some log files could not be deleted"))
                        }
                        onButtonPressed: {
                            const logsPath = QCore.StandardPaths.writableLocation(QCore.StandardPaths.TempLocation) + "/ScreenPlay/Logs";
                            App.util.openFolderInExplorer(logsPath)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsCheckbox {
                        id: settingVerboseLogging

                        objectName: "settingVerboseLogging"
                        headline: qsTr("Detailed logs")
                        description: qsTr("Writes much more into the logs. Turn this on when something does not work and you are asked for your logs. Wallpapers and widgets pick it up the next time they start.")
                        isChecked: App.settings.verboseLogging
                        onCheckboxChanged: function (checked) {
                            App.settings.setVerboseLogging(checked)
                        }
                    }

                    SettingsHorizontalSeperator {}

                    SettingsButton {
                        id: settingDataProtection

                        headline: qsTr("Data Protection")
                        description: qsTr("We use your data very carefully to improve ScreenPlay. We do not sell or share this (anonymous) information with others!")
                        buttonText: qsTr("Privacy")
                        onButtonPressed: {
                            App.util.requestDataProtection()
                            expanderDataProtection.toggle()
                        }
                    }

                    SettingsExpander {
                        id: expanderDataProtection

                        Connections {
                            function onAllDataProtectionLoaded(dataProtectionText) {
                                expanderDataProtection.text = dataProtectionText
                            }

                            target: App.util
                        }
                    }
                }
            }
        }
    }
}
