// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Controls.Material.impl
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore as SPCore

// The Widgets tab of the Configure page: every running widget on a map of the
// monitors, and the settings of the one picked there.
Item {
    id: root
    objectName: "widgetsSettingsPage"

    property Item modalSource
    property string selectedAppID
    readonly property var widgets: App.screenPlayManager.runningWidgets
    readonly property var selectedWidget: widgets.find(widget => widget.appID === selectedAppID) ?? null

    function askCloseAll(): void {
        closeAllDialog.open()
    }

    function select(appID: string): void {
        root.selectedAppID = appID
    }

    // Start with something to look at, and move on when the selected widget
    // gets closed.
    onWidgetsChanged: {
        if (root.selectedWidget === null)
            root.selectedAppID = root.widgets.length > 0 ? root.widgets[0].appID : ""
    }
    Component.onCompleted: root.widgetsChanged()

    component Card: Rectangle {
        radius: 5
        color: Material.theme === Material.Light ? "white" : Material.background
        layer.enabled: true
        layer.effect: ElevationEffect {
            elevation: 4
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20
        visible: root.widgets.length > 0

        Card {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                SectionLabel {
                    text: qsTr("Your desktop")
                }

                WidgetMinimap {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    widgets: root.widgets
                    selectedAppID: root.selectedAppID
                    onSelected: appID => root.select(appID)
                }
            }
        }

        WidgetDetailsPanel {
            Layout.preferredWidth: 380
            Layout.fillHeight: true
            widget: root.selectedWidget
        }
    }

    Dialog {
        id: closeAllDialog
        objectName: "widgetsCloseAllDialog"
        anchors.centerIn: Overlay.overlay
        width: 420
        modal: true
        Overlay.modal: SPCore.ModalBackgroundBlur {
            sourceItem: root.modalSource
        }
        title: root.widgets.length === 1 ? qsTr("Close the running widget?") : qsTr("Close all %1 widgets?").arg(root.widgets.length)
        font.family: App.settings.font

        Label {
            width: parent.width
            wrapMode: Text.WordWrap
            text: root.widgets.length === 1 ? qsTr("It is removed from your desktop and will not come back when ScreenPlay starts. Its settings are lost.") : qsTr("They are removed from your desktop and will not come back when ScreenPlay starts. Their settings are lost.")
            color: Material.secondaryTextColor
        }

        footer: DialogButtonBox {
            Button {
                objectName: "widgetsCloseAllCancel"
                text: qsTr("Cancel")
                flat: true
                DialogButtonBox.buttonRole: DialogButtonBox.RejectRole
            }
            Button {
                objectName: "widgetsCloseAllConfirm"
                text: qsTr("Close all")
                flat: true
                Material.foreground: Material.color(Material.Red, Material.Shade300)
                DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole
            }
        }
        onAccepted: App.screenPlayManager.removeAllRunningWidgets(true)
    }

    Card {
        objectName: "widgetsEmptyState"
        anchors.centerIn: parent
        width: 460
        height: emptyColumn.implicitHeight + 60
        visible: root.widgets.length === 0

        ColumnLayout {
            id: emptyColumn
            anchors.centerIn: parent
            width: parent.width - 60
            spacing: 14

            ColorImage {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: 48
                Layout.preferredHeight: 48
                source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
                sourceSize: Qt.size(48, 48)
                color: Material.secondaryTextColor
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                text: qsTr("No widgets running")
                font.family: App.settings.font
                font.pointSize: 16
                color: Material.primaryTextColor
            }
            Text {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: qsTr("Widgets sit on your desktop above the wallpaper: clocks, weather, system stats and more. Start one from Installed and set it up here.")
                font.family: App.settings.font
                font.pointSize: 10
                color: Material.secondaryTextColor
            }
            Button {
                objectName: "widgetsBrowse"
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 6
                highlighted: true
                text: qsTr("Browse widgets")
                font.family: App.settings.font
                onClicked: {
                    App.installedListFilter.sortBySearchType(SPCore.ContentTypes.SearchType.Widget)
                    App.uiAppStateSignals.setNavigation("Installed")
                }
            }
        }
    }
}
