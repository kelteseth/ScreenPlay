import QtQuick
import QtWebEngine
import ScreenPlayWidget

// Kept out of ScreenPlayWidgetMain.qml and loaded by URL, so the QtWebEngine
// import is only resolved for HTML widgets.
WebEngineView {
    id: webView

    backgroundColor: "transparent"
    url: Widget.projectSourceFileAbsolute
    onJavaScriptConsoleMessage: function (level, message, lineNumber, sourceID) {
        print(lineNumber, message)
    }
}
