// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore

Flickable {
    id: root
    objectName: "settingsNavigation"

    // [{ key, text, icon, target: Item, children: [{ key, text, target: Item }] }]
    property var model: []
    property Item activeTarget

    signal entryClicked(Item target)

    contentHeight: column.implicitHeight
    clip: true
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {
        id: scrollBar

        // Parented to the Flickable, the attached ScrollBar is forced to its
        // right edge on every resize; any other parent leaves it to us.
        parent: root.parent
        policy: ScrollBar.AlwaysOn
        anchors {
            top: root.top
            bottom: root.bottom
            left: root.left
        }
    }

    SettingsScrollAnimation {
        id: scrollAnimation

        flickable: root
    }

    Column {
        id: column

        x: scrollBar.width + 12
        width: root.width - x
        spacing: 2

        Repeater {
            model: root.model

            delegate: Column {
                id: section

                required property var modelData

                width: column.width
                topPadding: 6
                spacing: 2

                NavEntry {
                    objectName: "settingsNav_" + section.modelData.key
                    text: section.modelData.text
                    iconSource: section.modelData.icon
                    target: section.modelData.target
                }

                Repeater {
                    model: section.modelData.children ?? []

                    delegate: NavEntry {
                        required property var modelData

                        objectName: "settingsNav_" + modelData.key
                        text: modelData.text
                        target: modelData.target
                        isChild: true
                    }
                }
            }
        }
    }

    component NavEntry: ItemDelegate {
        id: entry

        property Item target
        property url iconSource
        property bool isChild: false
        readonly property bool active: root.activeTarget !== null && root.activeTarget === target

        width: column.width
        height: isChild ? 30 : 40
        leftPadding: isChild ? 46 : 14
        rightPadding: 10
        font.family: App.settings.font
        font.pointSize: isChild ? 10 : 12
        onClicked: root.entryClicked(entry.target)
        onActiveChanged: {
            if (active)
                scrollAnimation.scrollTo(entry, Flickable.AlignVCenter)
        }

        background: Rectangle {
            radius: 4
            color: entry.active ? Qt.alpha(Material.color(Material.Orange), 0.16) : entry.hovered ? Qt.alpha(Material.foreground, 0.06) : "transparent"

            Rectangle {
                visible: entry.active
                width: 3
                height: parent.height - 12
                radius: 2
                color: Material.color(Material.Orange)
                anchors {
                    left: parent.left
                    verticalCenter: parent.verticalCenter
                }
            }
        }

        contentItem: RowLayout {
            spacing: 12

            ColorImage {
                visible: !entry.isChild
                source: entry.iconSource
                color: entry.active ? Material.color(Material.Orange) : Material.foreground
                fillMode: Image.PreserveAspectFit
                sourceSize: Qt.size(20, 20)
                Layout.preferredWidth: 20
                Layout.preferredHeight: 20
            }

            Text {
                text: entry.text
                font: entry.font
                elide: Text.ElideRight
                color: entry.active ? Material.color(Material.Orange) : entry.isChild ? (Material.theme === Material.Light ? Qt.lighter(Material.foreground) : Qt.darker(Material.foreground)) : Material.foreground
                verticalAlignment: Text.AlignVCenter
                Layout.fillWidth: true
            }
        }
    }
}
