// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore
import "../Components"
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

// The settings every Godot wallpaper has. Used as the header of the
// project.json settings list, so both scroll together.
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
        cbFps.currentIndex = cbFps.indexOfValue(wallpaperData.godotFps)
        cbScaleMode.currentIndex = cbScaleMode.indexOfValue(wallpaperData.godot3DScaleMode)
        sl3DScale.value = wallpaperData.godot3DScale
    }

    function setValue(key: string, value: var): void {
        console.log(LoggingCategories.godotControls, key, "changed - Timeline active:", root.timelineActive, "Monitor:", root.monitorIndex, "Timeline index:", root.timelineIndex, "Section:", root.sectionIdentifier, "New value:", value)
        App.screenPlayManager.setValueAtMonitorTimelineIndex(root.monitorIndex, root.timelineIndex, root.sectionIdentifier, key, value, "").then(result => {
            if (!result.success)
                InstantPopup.openErrorPopup(root, result.message)
        })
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
            id: godotHeadline
            text: qsTr("Godot")

            FreeDuringBetaButton {
                objectName: "godotSettingsBetaButton"
                featureName: qsTr("The Godot wallpaper")
                anchors {
                    left: parent.left
                    leftMargin: godotHeadline.contentWidth + 12
                    verticalCenter: parent.verticalCenter
                }
            }
        }

        SettingRow {
            text: qsTr("Volume")

            SettingSlider {
                id: slVolume
                objectName: "godotVolumeSlider"
                stepSize: 0.05
                onEdited: value => root.setValue("volume", value)
            }
            SettingValue {
                text: slVolume.value.toFixed(2)
            }
        }

        SettingRow {
            text: qsTr("FPS")

            SettingComboBox {
                id: cbFps
                objectName: "godotFpsComboBox"
                onActivated: root.setValue("godotFps", cbFps.currentValue)

                model: ListModel {
                    ListElement {
                        value: Godot.Fps.Unlimited
                        text: qsTr("Unlimited")
                    }
                    ListElement {
                        value: Godot.Fps.Fps1
                        text: qsTr("1 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps6
                        text: qsTr("6 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps12
                        text: qsTr("12 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps24
                        text: qsTr("24 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps30
                        text: qsTr("30 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps60
                        text: qsTr("60 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps120
                        text: qsTr("120 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Fps144
                        text: qsTr("144 FPS")
                    }
                    ListElement {
                        value: Godot.Fps.Vsync
                        text: qsTr("VSync")
                    }
                }
            }
        }

        SettingRow {
            text: qsTr("3D scaling")

            SettingComboBox {
                id: cbScaleMode
                objectName: "godotScaleModeComboBox"
                onActivated: root.setValue("godot3DScaleMode", cbScaleMode.currentValue)

                model: ListModel {
                    ListElement {
                        value: Godot.ScaleMode3D.Bilinear
                        text: qsTr("Bilinear")
                    }
                    ListElement {
                        value: Godot.ScaleMode3D.FSR1_0
                        text: qsTr("FSR 1.0")
                    }
                    ListElement {
                        value: Godot.ScaleMode3D.FSR2_2
                        text: qsTr("FSR 2.2")
                    }
                }
            }
        }

        SettingRow {
            text: qsTr("3D render scale")

            SettingSlider {
                id: sl3DScale
                objectName: "godot3DScaleSlider"
                from: 0.25
                to: 2.0
                stepSize: 0.05
                value: 1.0
                onEdited: value => root.setValue("godot3DScale", value)
            }
            SettingValue {
                text: sl3DScale.value.toFixed(2)
            }
        }
    }
}
