// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl
import QtQuick.Layouts
import ScreenPlay

// The Configure page: what is running right now, wallpapers on one tab and
// widgets on the other.
Item {
    id: root
    objectName: "contentSettingsView"

    property Item modalSource
    property int currentIndex: 0

    readonly property bool dark: Material.theme === Material.Dark

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // The same bar as the Installed page: tabs on the left, the actions of
        // the tab that is showing on the right.
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 50
            color: root.dark ? Material.background : "white"
            layer.enabled: true
            layer.effect: ElevationEffect {
                elevation: 2
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 20
                anchors.rightMargin: 20
                spacing: 12

                TabBar {
                    id: tabBar
                    objectName: "contentSettingsTabBar"
                    Layout.fillHeight: true
                    Layout.topMargin: 5
                    currentIndex: root.currentIndex
                    onCurrentIndexChanged: root.currentIndex = currentIndex
                    background: Item {}

                    PageTabButton {
                        objectName: "contentSettingsTabWallpaper"
                        label: qsTr("Wallpaper")
                        count: App.screenPlayManager.activeWallpaperCounter
                        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_video_settings.svg"
                    }
                    PageTabButton {
                        objectName: "contentSettingsTabWidgets"
                        label: qsTr("Widgets")
                        count: App.screenPlayManager.activeWidgetsCounter
                        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
                    }
                }

                Item {
                    Layout.fillWidth: true
                }

                // The actions of the tab that is showing.
                StackLayout {
                    Layout.fillWidth: false
                    Layout.fillHeight: false
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredHeight: 34
                    Layout.preferredWidth: children[root.currentIndex] ? children[root.currentIndex].implicitWidth : 0
                    currentIndex: root.currentIndex

                    RowLayout {
                        spacing: 8

                        Button {
                            objectName: "btnRemoveAllWallpaper"
                            Layout.preferredHeight: 34
                            topInset: 0
                            bottomInset: 0
                            verticalPadding: 4
                            visible: App.screenPlayManager.activeWallpaperCounter > 0
                            flat: true
                            text: App.screenPlayManager.activeWallpaperCounter === 1 ? qsTr("Remove wallpaper") : qsTr("Remove all %1").arg(App.screenPlayManager.activeWallpaperCounter)
                            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/close.svg"
                            icon.width: 14
                            icon.height: 14
                            font.family: App.settings.font
                            Material.foreground: Material.color(Material.Red, Material.Shade300)
                            onClicked: wallpaperPage.removeAll()
                        }
                    }
                    RowLayout {
                        spacing: 8
                        visible: App.screenPlayManager.activeWidgetsCounter > 0

                        Button {
                            objectName: "widgetsEditLayout"
                            Layout.preferredHeight: 34
                            topInset: 0
                            bottomInset: 0
                            verticalPadding: 4
                            checkable: true
                            checked: App.screenPlayManager.widgetsEditMode
                            text: checked ? qsTr("Done") : qsTr("Edit layout")
                            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_edit.svg"
                            icon.width: 14
                            icon.height: 14
                            highlighted: checked
                            font.family: App.settings.font
                            ToolTip.visible: hovered
                            ToolTip.delay: 400
                            ToolTip.text: qsTr("Move and resize widgets right on the desktop")
                            onToggled: App.screenPlayManager.widgetsEditMode = checked
                        }
                        Button {
                            objectName: "widgetsCloseAll"
                            Layout.preferredHeight: 34
                            topInset: 0
                            bottomInset: 0
                            verticalPadding: 4
                            flat: true
                            text: qsTr("Close all")
                            font.family: App.settings.font
                            Material.foreground: Material.color(Material.Red, Material.Shade300)
                            onClicked: widgetsPage.askCloseAll()
                        }
                    }
                }
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: root.currentIndex

            WallpaperSettingsPage {
                id: wallpaperPage
                modalSource: root.modalSource
            }
            WidgetsSettingsPage {
                id: widgetsPage
                modalSource: root.modalSource
            }
        }
    }

    component PageTabButton: TabButton {
        id: tab

        property string label
        property int count: 0

        height: parent.height
        width: implicitWidth
        icon.width: 16
        icon.height: 16
        font.family: App.settings.font
        font.capitalization: Font.MixedCase
        background: Item {}
        rightPadding: count > 0 ? countBadge.width + 16 : 12
        text: label

        Rectangle {
            id: countBadge
            visible: tab.count > 0
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: 8
            height: 18
            width: Math.max(18, countLabel.implicitWidth + 10)
            radius: height / 2
            color: tab.checked ? Material.accent : (root.dark ? "#2a2e38" : "#d9dce2")

            Text {
                id: countLabel
                anchors.centerIn: parent
                text: tab.count
                color: tab.checked ? "white" : Material.primaryTextColor
                font.family: App.settings.font
                font.pointSize: 8
                font.weight: Font.DemiBold
            }
        }
    }
}
