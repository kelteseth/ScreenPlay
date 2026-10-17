import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl
import ScreenPlay
import ScreenPlayCore as SPCore

Item {
    id: root

    state: "out"
    height: 52

    property InstalledDrawer installedDrawer

    Rectangle {
        id: nav

        color: Material.theme === Material.Light ? "white" : Material.background
        height: 50
        layer.enabled: true

        anchors {
            top: parent.top
            right: parent.right
            left: parent.left
        }

        layer.effect: ElevationEffect {
            elevation: 2
        }
    }

    SPCore.MouseHoverBlocker {}

    Item {
        height: nav.height

        anchors {
            top: parent.top
            left: parent.left
            right: parent.right
        }

        TabBar {
            id: tabBar
            height: parent.height

            background: Item {}

            // The filter outlives this page, e.g. Configure ▸ Browse widgets
            // sets it before switching here.
            Component.onCompleted: {
                switch (App.installedListFilter.searchType) {
                case SPCore.ContentTypes.SearchType.Wallpaper:
                    tabBar.currentIndex = 1
                    break
                case SPCore.ContentTypes.SearchType.QML:
                    tabBar.currentIndex = 2
                    break
                case SPCore.ContentTypes.SearchType.HTML:
                    tabBar.currentIndex = 3
                    break
                case SPCore.ContentTypes.SearchType.Godot:
                    tabBar.currentIndex = 4
                    break
                case SPCore.ContentTypes.SearchType.Widget:
                    tabBar.currentIndex = 6
                    break
                default:
                    tabBar.currentIndex = 0
                }
            }
            anchors {
                top: parent.top
                topMargin: 5
                left: parent.left
                leftMargin: 20
                bottom: parent.bottom
            }

            // Left group = wallpaper types.
            CustomTabButton {
                objectName: "installedTabAll"
                text: qsTr("All")
                ToolTip.text: qsTr("Show every installed item")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_installed.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.All)
                }
            }

            CustomTabButton {
                objectName: "installedTabVideos"
                text: qsTr("Videos")
                ToolTip.text: qsTr("Video and GIF wallpapers")
                docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/wallpaper/"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_movie.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.Wallpaper)
                }
            }

            CustomTabButton {
                objectName: "installedTabQML"
                text: qsTr("QML")
                ToolTip.text: qsTr("QML (Qt Quick) wallpapers — code-based, animated scenes")
                docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/wallpaper/"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_qt.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.QML)
                }
            }

            CustomTabButton {
                objectName: "installedTabHTML"
                text: qsTr("HTML")
                ToolTip.text: qsTr("HTML and website wallpapers — web pages as your background")
                docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/wallpaper/"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/html5-brands.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.HTML)
                }
            }

            CustomTabButton {
                objectName: "installedTabGodot"
                text: qsTr("Godot")
                ToolTip.text: qsTr("Godot 3D engine wallpapers")
                docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/wallpaper/"
                icon.source: "qrc:/qt/qml/ScreenPlay/assets/icons/brand_godot.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.Godot)
                }
            }

            // Visual divider: wallpaper types on the left, widget types on the
            // right. A disabled, non-selectable tab acts as the gap.
            TabButton {
                enabled: false
                width: 40
                height: parent.height
                background: Item {
                    Rectangle {
                        width: 1
                        height: parent.height * 0.5
                        anchors.centerIn: parent
                        color: Material.dividerColor
                    }
                }
                contentItem: Item {}
            }

            // Right group = widget types.
            CustomTabButton {
                objectName: "installedTabWidgets"
                text: qsTr("Widgets")
                ToolTip.text: qsTr("Widgets — small standalone elements placed anywhere on the desktop")
                docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/widgets/"
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
                onClicked: {
                    root.installedDrawer.close()
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.Widget)
                }
            }
        }

        RowLayout {
            anchors {
                right: btnSortOrder.left
                rightMargin: 10
                top: parent.top
                bottom: parent.bottom
            }

            TextField {
                id: txtSearch
                placeholderTextColor: Material.secondaryTextColor
                placeholderText: qsTr("Search for Wallpaper & Widgets")
                Layout.preferredHeight: 30
                Layout.preferredWidth: 350
                Layout.alignment: Qt.AlignVCenter
                color: Material.secondaryTextColor
                onTextChanged: {
                    if (txtSearch.text.length === 0)
                        App.installedListFilter.resetFilter()
                    else
                        App.installedListFilter.sortByName(txtSearch.text)
                }
            }
            ToolButton {
                id: icnSearch

                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_search.svg"
                implicitHeight: 30
                implicitWidth: height
                icon.width: height
                icon.height: height
            }
        }

        ToolButton {
            id: btnSortOrder

            property int sortOrder: Qt.DescendingOrder

            icon.source: (btnSortOrder.sortOrder === Qt.AscendingOrder) ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_sort-down-solid.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_sort-up-solid.svg"
            icon.width: 12
            icon.height: 12
            hoverEnabled: true
            ToolTip.delay: 100
            ToolTip.timeout: 5000
            ToolTip.visible: hovered
            ToolTip.text: (btnSortOrder.sortOrder === Qt.AscendingOrder) ? "Install Date Ascending" : "Install Date Descending"
            onClicked: {
                btnSortOrder.sortOrder = (btnSortOrder.sortOrder === Qt.DescendingOrder) ? Qt.AscendingOrder : Qt.DescendingOrder
                App.installedListFilter.setSortOrder(btnSortOrder.sortOrder)
            }

            anchors {
                right: parent.right
                rightMargin: 10
                top: parent.top
                verticalCenter: parent.verticalCenter
            }
        }
    }

    component CustomTabButton: TabButton {
        id: tabButton
        icon.height: 16
        icon.width: 16
        height: parent.height
        width: implicitWidth
        background: Item {}
        font.capitalization: Font.MixedCase
        hoverEnabled: true
        // All tabs share one tooltip instance, so binding ToolTip.visible
        // straight to `hovered` ignores ToolTip.delay: sweeping between adjacent
        // tabs keeps the shared tooltip visible and it just repositions. Gate it
        // behind our own timer so it only appears after resting on a tab.
        property bool showToolTip: false
        onHoveredChanged: {
            if (hovered) {
                toolTipDelay.restart()
            } else {
                toolTipDelay.stop()
                showToolTip = false
            }
        }
        Timer {
            id: toolTipDelay
            interval: 1500
            onTriggered: tabButton.showToolTip = true
        }
        ToolTip.visible: showToolTip && ToolTip.text.length > 0
        // Double-click opens the relevant docs page in the browser.
        property url docsUrl: "https://kelteseth.gitlab.io/ScreenPlayDocs/"
        TapHandler {
            onDoubleTapped: Qt.openUrlExternally(tabButton.docsUrl)
        }
    }

    states: [
        State {
            name: "out"

            PropertyChanges {
                target: root
                anchors.topMargin: -115
            }
        },
        State {
            name: "in"

            PropertyChanges {
                target: root
                anchors.topMargin: 0
            }
        }
    ]
    transitions: [
        Transition {
            from: "out"
            to: "in"

            NumberAnimation {
                target: root
                property: "anchors.topMargin"
                duration: 400
                easing.type: Easing.InOutQuart
            }
        }
    ]
}
