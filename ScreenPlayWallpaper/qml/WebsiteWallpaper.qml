// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtWebEngine
import ScreenPlayWallpaper

Item {
    id: root

    property string url
    // The settings from project.json, by name. Its values get replaced by what
    // the user saved or changes, and the page is told about each one.
    property var settings: Wallpaper.projectSettings()
    property bool pageLoaded: false

    // Messages from the manager carry every value as a string, so a text setting
    // of "5" could not be told from a slider without the type in project.json.
    function parsedValue(key, text) {
        const setting = root.settings[key]
        switch (setting ? setting.type : "") {
        case "slider":
            return Number(text)
        case "bool":
            return text === "true"
        case "list":
            return JSON.parse(text)
        }
        return text
    }

    function setSetting(key, text) {
        if (!root.settings[key])
            root.settings[key] = {}
        root.settings[key].value = parsedValue(key, text)
        if (root.pageLoaded)
            sendToPage(key)
    }

    function sendToPage(key) {
        const name = JSON.stringify(key)
        const value = JSON.stringify(root.settings[key].value)
        webView.runJavaScript(`window.screenplaySettings = window.screenplaySettings || {};
            window.screenplaySettings[${name}] = ${value};
            window.dispatchEvent(new CustomEvent("screenplaysetting", { detail: { name: ${name}, value: ${value} } }));`)
    }

    Component.onCompleted: {
        WebEngine.settings.localContentCanAccessFileUrls = true
        WebEngine.settings.localContentCanAccessRemoteUrls = true
        WebEngine.settings.allowRunningInsecureContent = true
        WebEngine.settings.accelerated2dCanvasEnabled = true
        WebEngine.settings.javascriptCanOpenWindows = false
        WebEngine.settings.showScrollBars = false
        WebEngine.settings.playbackRequiresUserGesture = false
        WebEngine.settings.focusOnNavigationEnabled = true
    }

    WebEngineView {
        id: webView

        objectName: "wallpaperWebView"
        anchors.fill: parent
        url: Qt.resolvedUrl(root.url)
        onLoadingChanged: function (loadingInfo) {
            root.pageLoaded = loadingInfo.status === WebEngineLoadingInfo.LoadSucceededStatus
            if (!root.pageLoaded)
                return
            for (const key in root.settings)
                root.sendToPage(key)
        }
        onLoadProgressChanged: {
            if (loadProgress === 100)
                Wallpaper.requestFadeIn()
        }
    }
}
