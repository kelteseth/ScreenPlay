// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQml
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlayWallpaper
import ScreenPlayCore

Rectangle {
    id: root

    objectName: "wallpaperRoot"

    // Black, not the Rectangle default white: the white otherwise shows as a 1px
    // edge where the content does not perfectly cover the screen, and bleeds
    // through the crossfade cover before the wallpaper content is fully opaque -
    // which read as the wallpaper "glowing up" brighter on start.
    color: "black"

    property bool canFadeByWallpaperFillMode: true
    // Desktop-background crossfade length, used for both the startup fade-in and
    // the close fade-out.
    readonly property int fadeDuration: 1000
    readonly property bool fading: fadeInTransition.running || exitTransition.running
    readonly property bool showsWebPage: Wallpaper.type === ContentTypes.InstalledType.HTMLWallpaper || Wallpaper.type === ContentTypes.InstalledType.WebsiteWallpaper
    property var pendingPageSettings: ({})
    anchors.fill: parent
    Material.accent: Material.color(Material.Orange)

    function start() {
        fadeInImageSetup()
        switch (Wallpaper.type) {
        case ContentTypes.InstalledType.VideoWallpaper:
            if (Wallpaper.videoCodec === Video.VideoCodec.Unknown) {
                Wallpaper.terminate()
            }

            // macOS only supports h264 via the native Qt MM
            if (Qt.platform.os === "osx") {
                print(ContentTypes.InstalledType.VideoWallpaper)
                if ((Wallpaper.videoCodec === Video.VideoCodec.VP8 || Wallpaper.videoCodec === Video.VideoCodec.VP9)) {
                    loader.source = "qrc:/qt/qml/ScreenPlayWallpaper/qml/MultimediaWebView.qml"
                } else {
                    loader.source = "qrc:/qt/qml/ScreenPlayWallpaper/qml/MultimediaView.qml"
                }
            }
            if (Qt.platform.os === "windows" || Qt.platform.os === "linux") {
                loader.source = "qrc:/qt/qml/ScreenPlayWallpaper/qml/MultimediaView.qml"
            }
            break
        case ContentTypes.InstalledType.HTMLWallpaper:
            loader.setSource("qrc:/qt/qml/ScreenPlayWallpaper/qml/WebsiteWallpaper.qml", {
                "url": Qt.resolvedUrl(Wallpaper.projectSourceFileAbsolute)
            })
            break
        case ContentTypes.InstalledType.QMLWallpaper:
            loader.source = Qt.resolvedUrl(Wallpaper.projectSourceFileAbsolute)
            break
        case ContentTypes.InstalledType.WebsiteWallpaper:
            loader.setSource("qrc:/qt/qml/ScreenPlayWallpaper/qml/WebsiteWallpaper.qml", {
                "url": Wallpaper.projectSourceFileAbsolute
            })
            break
        case ContentTypes.InstalledType.GifWallpaper:
            loader.setSource("qrc:/qt/qml/ScreenPlayWallpaper/qml/GifWallpaper.qml", {
                "source": Qt.resolvedUrl(Wallpaper.projectSourceFileAbsolute)
            })
            break
        }
    }

    // Reads the real OS desktop background (Windows/macOS/KDE via the C++
    // DesktopProperties) and shows it under the live wallpaper so root.fadeIn()
    // can crossfade from the actual desktop instead of a black frame.
    function fadeInImageSetup() {
        const dp = Wallpaper.desktopProperties
        // Nothing readable about the desktop (unsupported DE, or read failed):
        // keep the old hard-cut behaviour.
        if (!dp.hasBackground) {
            root.canFadeByWallpaperFillMode = false
            return
        }

        // The desktop's solid / letterbox fill color, painted behind the image
        // so Fit and Center modes (and pure solid-color desktops) crossfade too.
        imgCoverColor.color = dp.color

        // A single image spanning multiple monitors is not reproduced per
        // monitor here; only crossfade when this wallpaper owns exactly one
        // screen. Still show the color rectangle so the fade is not black.
        if (dp.spanning && Wallpaper.activeScreensList.length !== 1) {
            root.canFadeByWallpaperFillMode = false
            imgCover.source = ""
            Wallpaper.setVisible(true)
            return
        }

        if (dp.imageUrl == "") {
            // Pure solid-color desktop: the color rectangle is the whole cover.
            imgCover.source = ""
            Wallpaper.setVisible(true)
            return
        }

        imgCover.source = dp.imageUrl
        switch (dp.fillMode) {
        case DesktopProperties.FillMode.Fill:
            imgCover.fillMode = Image.PreserveAspectCrop
            applyWindowsFillOffset(dp)
            break
        case DesktopProperties.FillMode.Fit:
            imgCover.fillMode = Image.PreserveAspectFit
            break
        case DesktopProperties.FillMode.Stretch:
            imgCover.fillMode = Image.Stretch
            break
        case DesktopProperties.FillMode.Center:
            imgCover.fillMode = Image.Pad
            break
        case DesktopProperties.FillMode.Tile:
            imgCover.fillMode = Image.Tile
            break
        case DesktopProperties.FillMode.Span:
            // Single-screen span: crop to fill like Fill mode.
            imgCover.fillMode = Image.PreserveAspectCrop
            break
        }

        // NOTE: If we do not set it visible here
        // AND in the fadeIn function we get a white frame
        Wallpaper.setVisible(true)
    }

    // Windows renders "Fill" with a quirky top offset when the wallpaper image
    // is taller than the monitor: instead of centering vertically it pushes the
    // image down by 1/3 of the overflow. Reproduce it so the crossfade lines up
    // pixel-for-pixel. Only Windows does this; other platforms center normally.
    function applyWindowsFillOffset(dp) {
        if (Qt.platform.os !== "windows")
            return
        if (Wallpaper.activeScreensList.length !== 1)
            return
        if (Wallpaper.width === 0 || dp.imageSize.width === 0)
            return

        // The default Windows 11 wallpaper img19.jpg is 3841x2400; on a
        // 3440x1440 monitor it scales to ~3440x2150, so the 710px overflow
        // yields a ~237px top margin (710 * 1/3).
        const scaleFactor = Wallpaper.width / dp.imageSize.width
        const scaledDownHeight = dp.imageSize.height * scaleFactor
        const offset = scaledDownHeight - Wallpaper.height
        const topMargin = Math.floor(offset * 0.3333333)
        imgCover.anchors.topMargin = -topMargin
    }

    function fadeIn() {
        Wallpaper.setVisible(true)
        if (canFadeByWallpaperFillMode && Wallpaper.canFade)
            cover.state = "hideDefaultBackgroundImage"
        else
            cover.opacity = 0
    }

    Connections {
        target: Wallpaper
        function onQmlStart() {
            root.start()
        }
        function onFadeIn() {
            root.fadeIn()
        }
        function onQmlExit() {
            if (canFadeByWallpaperFillMode && Wallpaper.canFade)
                cover.state = "exit"
            else
                Wallpaper.terminate()
        }

        function onQmlSceneValueReceived(key, value) {
            if (root.showsWebPage) {
                // Saved values are sent as soon as the manager connects, which
                // can be before the page item exists.
                if (loader.status === Loader.Ready)
                    loader.item.setSetting(key, value)
                else
                    root.pendingPageSettings[key] = value
                return
            }
            // Properly serialize the value for QML
            let serializedValue = value
            if (typeof value === "string") {
                // Escape quotes and wrap strings in quotes
                serializedValue = '"' + value.replace(/"/g, '\\"') + '"'
            }
            var obj2 = 'import QtQuick; Item {Component.onCompleted: loader.item.' + key + ' = ' + serializedValue + '; }'
            var newObject = Qt.createQmlObject(obj2.toString(), root, "err")
            newObject.destroy(10000)
        }

        // Replace wallpaper with QML Scene
        function onReloadQML(oldType) {
            loader.sourceComponent = undefined
            loader.source = ""
            Wallpaper.clearComponentCache()
            loader.source = Qt.resolvedUrl(Wallpaper.projectSourceFileAbsolute)
        }

        // Replace wallpaper with GIF
        function onReloadGIF(oldType) {
            init()
        }

        // This function only gets called here (the same function
        // is inside the MultimediaWebView.qml) when the previous Wallpaper type
        // was not a video
        function onReloadVideo(oldType) {
            // We need to check if the old type
            // was also Video not get called twice
            if (oldType === ContentTypes.InstalledType.VideoWallpaper)
                return
            loader.source = "qrc:/qt/qml/ScreenPlayWallpaper/qml/MultimediaView.qml"
        }
    }
    Loader {
        id: loader

        objectName: "wallpaperLoader"
        anchors.fill: parent
        // QML Engine deadlocks in 5.15.2 when a loader cannot load
        // an item. QGuiApplication::quit(); waits for the destruction forever.
        //asynchronous: true
        onStatusChanged: {
            if (loader.status === Loader.Ready) {
                if (Wallpaper.type === ContentTypes.InstalledType.QMLWallpaper) {
                    root.fadeIn()
                }
                if (root.showsWebPage) {
                    for (const key in root.pendingPageSettings)
                        loader.item.setSetting(key, root.pendingPageSettings[key])
                    root.pendingPageSettings = {}
                }
            }
            if (loader.status === Loader.Error) {
                print("ScreenPlayWallpaper encountered an error and will be terminated.")
                // Must be callLater so we do not kill on startup
                // See  emit window.qmlStart();
                Qt.callLater(function () {
                    loader.source = ""
                    Qt.callLater(function () {
                        Wallpaper.terminate()
                    })
                })
            }
        }
    }

    // The desktop-background cover that the live wallpaper crossfades out from.
    // Holds the solid/letterbox color and the real desktop image; its opacity
    // is animated as one unit.
    Item {
        id: cover
        state: "showDefaultBackgroundImage"
        anchors.fill: parent

        Rectangle {
            id: imgCoverColor
            anchors.fill: parent
            color: "black"
        }

        Image {
            id: imgCover
            sourceSize.width: Wallpaper.width
            sourceSize.height: Wallpaper.height
            fillMode: Image.PreserveAspectCrop

            // No bottom anchor: the implicit height comes from sourceSize
            // (the monitor size), so applyWindowsFillOffset can shift the
            // image with a negative topMargin like the Windows shell does.
            anchors {
                top: parent.top
                left: parent.left
                right: parent.right
            }
        }

        states: [
            State {
                name: "showDefaultBackgroundImage"

                PropertyChanges {
                    target: cover
                    opacity: 1
                }
            },
            State {
                name: "hideDefaultBackgroundImage"

                PropertyChanges {
                    target: cover
                    opacity: 0
                }
            },
            State {
                name: "exit"

                PropertyChanges {
                    target: cover
                    opacity: 1
                }
            }
        ]
        transitions: [
            Transition {
                id: fadeInTransition

                from: "showDefaultBackgroundImage"
                to: "hideDefaultBackgroundImage"
                reversible: true

                SequentialAnimation {
                    PauseAnimation {
                        duration: 100
                    }

                    PropertyAnimation {
                        target: cover
                        duration: root.fadeDuration
                        property: "opacity"
                    }
                }
            },
            Transition {
                id: exitTransition

                // Runs from any state so terminate() is always reached, even if
                // the wallpaper is closed before the startup fade finished.
                to: "exit"

                SequentialAnimation {
                    PropertyAnimation {
                        target: cover
                        duration: root.fadeDuration
                        property: "opacity"
                    }

                    ScriptAction {
                        script: Wallpaper.terminate()
                    }
                }
            }
        ]
    }

    Binding {
        target: Wallpaper
        property: "fading"
        value: root.fading
    }

    // Frame pacing overlay, toggled together with the main app's overlay
    // (Ctrl+Shift+F there sends "frameStatsOverlay" over the SDK socket).
    FrameStats {
        id: wallpaperFrameStats
    }
    FrameStatsOverlay {
        stats: wallpaperFrameStats
        shown: Wallpaper.frameStatsVisible
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 40
        z: 9999
    }

    FrameAnimation {
        id: frameAnimation
        property real fps: smoothFrameTime > 0 ? (1.0 / smoothFrameTime) : 0
        readonly property string ft: (1000 * smoothFrameTime).toFixed(1)
        readonly property real maxFPS: 24.0
        readonly property real maxPeriod: 1.0 / maxFPS
        readonly property int skipFrames: fps / maxFPS
        running: Wallpaper.debugMode
    }

    Pane {
        id: debug

        visible: Wallpaper.debugMode
        enabled: Wallpaper.debugMode
        width: parent.width * 0.6
        height: parent.height * 0.5
        anchors.centerIn: parent

        Column {
            anchors.fill: parent
            anchors.margins: 20
            spacing: 10

            Text {
                visible: Wallpaper.debugMode
                enabled: Wallpaper.debugMode
                font.pointSize: 14
                text: "fps: " + frameAnimation.fps.toFixed(0) + " - Frame time:" + frameAnimation.ft + " ms"
            }

            Text {
                text: "appID " + Wallpaper.appID
                font.pointSize: 14
            }

            Text {
                text: "projectPath " + Wallpaper.projectPath
                font.pointSize: 14
            }

            Text {
                text: "getApplicationPath " + Wallpaper.getApplicationPath()
                font.pointSize: 14
            }

            Text {
                text: "projectSourceFileAbsolute " + Qt.resolvedUrl(Wallpaper.projectSourceFileAbsolute)
                font.pointSize: 14
            }

            Text {
                text: "fillMode " + Wallpaper.currentState.fillMode
                font.pointSize: 14
            }

            Text {
                text: "canFadeByWallpaperFillMode " + canFadeByWallpaperFillMode
                font.pointSize: 14
            }

            Text {
                text: "Wallpaper.canFade " + Wallpaper.canFade
                font.pointSize: 14
            }

            Text {
                text: "desktop background " + Wallpaper.desktopProperties.imagePath + " (fillMode " + Wallpaper.desktopProperties.fillMode + ")"
                font.pointSize: 14
            }

            Text {
                text: "imgCover.status " + imgCover.status
                font.pointSize: 14
            }
        }

        background: Rectangle {
            opacity: 0.5
        }
    }
}
