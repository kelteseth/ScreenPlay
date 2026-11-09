// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

// The settings of a video wallpaper. Used as the header of the settings list,
// like the Godot controls, so every wallpaper type looks the same.
Item {
    id: root

    property bool timelineActive
    property int monitorIndex
    property int timelineIndex
    property string sectionIdentifier
    property var wallpaperData

    implicitHeight: column.implicitHeight + 10

    // A recreated header gets wallpaperData through its initial binding, which emits no change signal.
    Component.onCompleted: load()
    onWallpaperDataChanged: load()

    function load(): void {
        if (!wallpaperData)
            return
        slVolume.value = wallpaperData.volume
        cbFillMode.currentIndex = cbFillMode.indexOfValue(wallpaperData.fillMode)
    }

    function showResult(result): void {
        if (!result.success)
            InstantPopup.openErrorPopup(root, result.message)
    }

    ColumnLayout {
        id: column
        spacing: 0

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        SettingHeadline {
            text: qsTr("Video")
        }

        SettingRow {
            text: qsTr("Volume")

            SettingSlider {
                id: slVolume
                objectName: "videoVolumeSlider"
                stepSize: 0.05
                onEdited: value => {
                    console.log(LoggingCategories.videoControls, "Volume changed - Timeline active:", root.timelineActive, "Monitor:", root.monitorIndex, "Timeline index:", root.timelineIndex, "Section:", root.sectionIdentifier, "New volume:", value)
                    App.screenPlayManager.setValueAtMonitorTimelineIndex(root.monitorIndex, root.timelineIndex, root.sectionIdentifier, "volume", value, "").then(root.showResult)
                }
            }
            SettingValue {
                text: slVolume.value.toFixed(2)
            }
        }

        SettingRow {
            text: qsTr("Fill mode")

            SettingComboBox {
                id: cbFillMode
                objectName: "videoFillModeComboBox"
                onActivated: App.screenPlayManager.setWallpaperFillModeAtMonitorIndex(root.monitorIndex, root.timelineIndex, root.sectionIdentifier, cbFillMode.currentValue).then(root.showResult)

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
                        text: qsTr("Scale Down")
                    }
                }
            }
        }

        WallpaperFpsControl {
            monitorIndex: root.monitorIndex
            timelineIndex: root.timelineIndex
            sectionIdentifier: root.sectionIdentifier
            wallpaperData: root.wallpaperData
        }
    }
}
