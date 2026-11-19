// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Controls.Material
import QtQuick.Controls.Material.impl
import QtQuick.Effects
import ScreenPlay
import ScreenPlayCore as SPCore

FocusScope {
    id: root

    property bool showSaveButton: false

    readonly property var typeNames: ({
            "videoWallpaper": qsTr("Video"),
            "qmlWallpaper": qsTr("QML"),
            "HTMLWallpaper": qsTr("HTML"),
            "GodotWallpaper": qsTr("Godot"),
            "qmlWidget": qsTr("Widget")
        })

    // Signals to maintain compatibility with wizard system
    signal wizardStarted
    signal wizardExited
    signal wizardFinished(bool success, string message)
    signal saveClicked
    signal saveFinished
    signal cancelClicked

    function addToCollection(example) {
        App.wizards.copyExampleContent(example.folderName).then(result => {
            if (result.success) {
                snackBar.show(qsTr("Added '%1' to your Installed tab. Right click it there to edit it.").arg(example.title))
                App.installedListModel.reset()
            } else {
                snackBar.show(result.message || qsTr("Failed to add to collection"))
            }
        })
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 10

        SPCore.Headline {
            text: qsTr("Start from an Example")
            Layout.fillWidth: true
        }

        Text {
            text: qsTr("Copy an example into your library and make it your own. Copies can be edited and changed freely, unlike the read-only examples in the Installed tab.")
            font.pointSize: 11
            font.family: App.settings.font
            color: Material.secondaryTextColor
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }

        SPCore.MaterialGridView {
            id: gridView
            objectName: "exampleContentGridView"

            readonly property int columns: Math.max(1, Math.floor(width / 300))

            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 10
            focus: true
            clip: true
            boundsBehavior: Flickable.DragOverBounds
            cellWidth: width / columns
            cellHeight: cellWidth * 9 / 16 + 140
            model: App.wizards.getExampleContent()

            ScrollBar.vertical: ScrollBar {
                snapMode: ScrollBar.SnapOnRelease
                policy: ScrollBar.AsNeeded
            }

            delegate: Item {
                id: delegateItem

                required property var modelData

                width: gridView.cellWidth
                height: gridView.cellHeight

                Rectangle {
                    id: card

                    anchors.fill: parent
                    anchors.margins: 8
                    anchors.rightMargin: 16
                    radius: 8
                    color: Material.theme === Material.Light ? "white" : Qt.lighter(Material.background, 1.25)
                    layer.enabled: true
                    layer.effect: ElevationEffect {
                        elevation: hover.hovered ? 8 : 2
                    }

                    HoverHandler {
                        id: hover
                    }

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 0

                        Image {
                            id: preview

                            Layout.fillWidth: true
                            Layout.preferredHeight: width * 9 / 16
                            source: delegateItem.modelData.preview
                            sourceSize: Qt.size(480, 270)
                            fillMode: Image.PreserveAspectCrop
                            asynchronous: true
                            layer.enabled: true
                            layer.effect: MultiEffect {
                                maskEnabled: true
                                maskSource: previewMask
                            }
                            onStatusChanged: {
                                if (status === Image.Error)
                                    source = "qrc:/qt/qml/ScreenPlay/assets/images/missingPreview.png"
                            }

                            Rectangle {
                                id: previewMask
                                anchors.fill: parent
                                topLeftRadius: card.radius
                                topRightRadius: card.radius
                                visible: false
                                layer.enabled: true
                            }

                            Rectangle {
                                anchors.top: parent.top
                                anchors.left: parent.left
                                anchors.margins: 10
                                width: typeText.implicitWidth + 16
                                height: 22
                                radius: 11
                                color: Qt.alpha("black", 0.6)

                                Text {
                                    id: typeText
                                    anchors.centerIn: parent
                                    text: root.typeNames[delegateItem.modelData.type] ?? delegateItem.modelData.type
                                    font.pointSize: 8
                                    font.family: App.settings.font
                                    font.bold: true
                                    color: "white"
                                }
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.margins: 12
                            spacing: 4

                            Text {
                                text: delegateItem.modelData.title
                                font.pointSize: 13
                                font.family: App.settings.font
                                font.bold: true
                                color: Material.primaryTextColor
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Text {
                                text: delegateItem.modelData.description || qsTr("No description available")
                                font.pointSize: 9
                                font.family: App.settings.font
                                color: Material.secondaryTextColor
                                wrapMode: Text.Wrap
                                maximumLineCount: 2
                                elide: Text.ElideRight
                                Layout.fillWidth: true
                            }

                            Item {
                                Layout.fillHeight: true
                            }

                            Button {
                                objectName: "addExample_" + delegateItem.modelData.folderName
                                Layout.alignment: Qt.AlignHCenter
                                text: qsTr("Add")
                                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg"
                                highlighted: true
                                onClicked: root.addToCollection(delegateItem.modelData)
                            }
                        }
                    }
                }
            }
        }
    }

    SPCore.MaterialSnackBar {
        id: snackBar
    }
}
