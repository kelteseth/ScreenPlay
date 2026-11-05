// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlayWorkshop

/*!
    \qmltype WorkshopFilterTabs
    \brief Tabs that filter a Workshop grid by content type. Clicking one emits
           the Steam tags to search with.
*/
TabBar {
    id: root

    required property string namePrefix
    readonly property list<string> requiredAnyTags: currentItem ? currentItem.requiredAnyTags : []
    readonly property list<string> excludedTags: currentItem ? currentItem.excludedTags : []

    signal filterSelected(requiredAnyTags: list<string>, excludedTags: list<string>)

    background: Item {}

    FilterTab {
        objectName: root.namePrefix + "TabAll"
        text: qsTr("All")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_installed.svg"
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterDivider {}

    // Excluding widgets instead of requiring wallpaper types keeps older
    // uploads, which have no type tag.
    FilterTab {
        objectName: root.namePrefix + "TabWallpapers"
        text: qsTr("Wallpapers")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_single_image.svg"
        excludedTags: ["qmlWidget", "htmlWidget"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterTab {
        objectName: root.namePrefix + "TabVideos"
        text: qsTr("Videos")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_movie.svg"
        requiredAnyTags: ["videoWallpaper", "gifWallpaper"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterTab {
        objectName: root.namePrefix + "TabQML"
        text: qsTr("QML")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/brand_qt.svg"
        requiredAnyTags: ["qmlWallpaper"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterTab {
        objectName: root.namePrefix + "TabHTML"
        text: qsTr("HTML")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/html5-brands.svg"
        requiredAnyTags: ["htmlWallpaper", "websiteWallpaper"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterTab {
        objectName: root.namePrefix + "TabGodot"
        text: qsTr("Godot")
        icon.source: "qrc:/qt/qml/ScreenPlay/assets/icons/brand_godot.svg"
        requiredAnyTags: ["godotWallpaper"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    FilterDivider {}

    FilterTab {
        objectName: root.namePrefix + "TabWidgets"
        text: qsTr("Widgets")
        icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
        requiredAnyTags: ["qmlWidget", "htmlWidget"]
        onClicked: root.filterSelected(requiredAnyTags, excludedTags)
    }

    component FilterTab: TabButton {
        property list<string> requiredAnyTags
        property list<string> excludedTags

        height: parent.height
        width: implicitWidth
        icon.width: 16
        icon.height: 16
        font.capitalization: Font.MixedCase
        background: Item {}
    }

    component FilterDivider: TabButton {
        property list<string> requiredAnyTags
        property list<string> excludedTags

        enabled: false
        width: 40
        height: parent.height
        contentItem: Item {}
        background: Item {
            Rectangle {
                width: 1
                height: parent.height * 0.5
                anchors.centerIn: parent
                color: Material.dividerColor
            }
        }
    }
}
