// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Controls.impl
import QtQuick.Controls.Material.impl
import QtQuick.Layouts
import ScreenPlay

// Preview, size and settings of the widget selected on the minimap.
Rectangle {
    id: root
    objectName: "widgetDetailsPanel"

    // An entry of ScreenPlayManager.runningWidgets, or null.
    property var widget: null
    readonly property string appID: widget ? widget.appID : ""
    readonly property bool hasSettings: widget ? widget.hasSettings : false

    radius: 5
    color: Material.theme === Material.Light ? "white" : Material.background
    layer.enabled: true
    layer.effect: ElevationEffect {
        elevation: 4
    }

    // runningWidgets is rebuilt on every move, so the settings only reload
    // when a different widget gets selected.
    onAppIDChanged: {
        settingsList.model = null
        if (root.appID !== "" && root.hasSettings && App.screenPlayManager.projectSettingsForWidget(root.appID))
            settingsList.model = App.screenPlayManager.projectSettingsListModel
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16
        visible: root.widget !== null

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: width * 9 / 16
            radius: 4
            color: Material.theme === Material.Light ? "#eceef2" : "#12151c"
            clip: true

            Image {
                id: preview
                anchors.fill: parent
                source: root.widget && root.widget.previewImage ? Qt.resolvedUrl("file:///" + root.widget.absolutePath + "/" + root.widget.previewImage) : ""
                sourceSize: Qt.size(width * 2, height * 2)
                fillMode: Image.PreserveAspectCrop
                asynchronous: true
            }
            ColorImage {
                anchors.centerIn: parent
                width: 32
                height: 32
                visible: preview.status !== Image.Ready
                source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
                sourceSize: Qt.size(32, 32)
                color: Material.secondaryTextColor
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 4

            Text {
                objectName: "widgetDetailsTitle"
                Layout.fillWidth: true
                text: root.widget ? root.widget.title : ""
                elide: Text.ElideRight
                font.family: App.settings.font
                font.pointSize: 16
                color: Material.primaryTextColor
            }
            Text {
                Layout.fillWidth: true
                text: {
                    if (!root.widget)
                        return ""
                    const position = qsTr("at %1, %2").arg(root.widget.positionX).arg(root.widget.positionY)
                    if (root.widget.width <= 0)
                        return position
                    return qsTr("%1 × %2 px").arg(root.widget.width).arg(root.widget.height) + "  ·  " + position
                }
                font.family: App.settings.font
                font.pointSize: 10
                color: Material.secondaryTextColor
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 1
            color: Material.theme === Material.Light ? "#1f000000" : "#1fffffff"
        }

        SectionLabel {
            text: qsTr("Settings")
        }

        ListView {
            id: settingsList
            objectName: "widgetSettingsList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: root.hasSettings
            clip: true
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}

            delegate: MonitorsProjectSettingItem {
                width: ListView.view.width
                widgetAppID: root.appID
                widgetProperties: root.widget && root.widget.properties ? root.widget.properties : ({})
            }
        }

        Text {
            objectName: "widgetNoSettings"
            Layout.fillWidth: true
            Layout.fillHeight: true
            visible: !root.hasSettings
            verticalAlignment: Text.AlignTop
            wrapMode: Text.WordWrap
            text: qsTr("This widget has nothing to set up. Move or resize it right on the desktop with Edit layout.")
            font.family: App.settings.font
            font.pointSize: 10
            color: Material.hintTextColor
        }

        Button {
            objectName: "widgetDetailsClose"
            Layout.alignment: Qt.AlignRight
            flat: true
            text: qsTr("Close widget")
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_close.svg"
            icon.width: 14
            icon.height: 14
            font.family: App.settings.font
            Material.foreground: Material.color(Material.Red, Material.Shade300)
            onClicked: App.screenPlayManager.closeWidget(root.appID)
        }
    }

    ColumnLayout {
        anchors.centerIn: parent
        width: parent.width - 60
        spacing: 12
        visible: root.widget === null

        ColorImage {
            Layout.alignment: Qt.AlignHCenter
            Layout.preferredWidth: 40
            Layout.preferredHeight: 40
            source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
            sourceSize: Qt.size(40, 40)
            color: Material.secondaryTextColor
        }
        Text {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            text: qsTr("Select a widget on the map to see its settings.")
            font.family: App.settings.font
            font.pointSize: 11
            color: Material.secondaryTextColor
        }
    }
}
