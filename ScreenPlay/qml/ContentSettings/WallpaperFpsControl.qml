// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import ScreenPlay
import ScreenPlayCore
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

// Per-wallpaper render fps cap for non-Godot wallpapers. The stored value -1
// means "inherit": the global setting, capped by the fpsLimit in the content's
// project.json. An untouched wallpaper shows that inherited value as its
// selection; picking any entry stores an explicit override in the profile and
// applies it live.
SettingRow {
    id: root

    property int monitorIndex
    property int timelineIndex
    property string sectionIdentifier
    property var wallpaperData

    text: qsTr("FPS limit")

    function reload(): void {
        if (!wallpaperData)
            return
        // The serialized wallpaper leaves fpsLimit out while it inherits (-1).
        const fps = App.util.effectiveFpsLimit(wallpaperData.fpsLimit ?? -1, App.settings.wallpaperFpsLimit, App.util.projectFpsLimit(wallpaperData.absolutePath))
        cbFpsLimit.currentIndex = cbFpsLimit.indexOfValue(fps)
    }

    // A recreated header gets wallpaperData through its initial binding, which emits no change signal.
    Component.onCompleted: root.reload()
    onWallpaperDataChanged: root.reload()

    SettingComboBox {
        id: cbFpsLimit
        objectName: "wallpaperFpsLimitComboBox"

        model: ListModel {
            ListElement {
                value: 0
                text: qsTr("Unlimited")
            }
            ListElement {
                value: 1
                text: qsTr("1 FPS")
            }
            ListElement {
                value: 6
                text: qsTr("6 FPS")
            }
            ListElement {
                value: 12
                text: qsTr("12 FPS")
            }
            ListElement {
                value: 24
                text: qsTr("24 FPS")
            }
            ListElement {
                value: 30
                text: qsTr("30 FPS")
            }
            ListElement {
                value: 60
                text: qsTr("60 FPS")
            }
            ListElement {
                value: 90
                text: qsTr("90 FPS")
            }
            ListElement {
                value: 120
                text: qsTr("120 FPS")
            }
            ListElement {
                value: 144
                text: qsTr("144 FPS")
            }
        }
        onActivated: {
            App.screenPlayManager.setValueAtMonitorTimelineIndex(root.monitorIndex, root.timelineIndex, root.sectionIdentifier, "fpsLimit", cbFpsLimit.currentValue, "").then(result => {
                if (!result.success) {
                    InstantPopup.openErrorPopup(root, result.message)
                }
            })
        }
    }
}
