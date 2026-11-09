import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Controls.Material.impl
import ScreenPlayWorkshop
import ScreenPlayCore

Page {
    id: root

    property string previewImagePath
    property real progress: 0
    property string name: "Headline"
    property int steamStatus: Steam.EResult.K_EResultNone
    property int uploadState: 0 // EItemUpdateStatus enum
    property string errorText

    readonly property bool succeeded: root.steamStatus === Steam.EResult.K_EResultOK
    readonly property bool failed: root.steamStatus !== Steam.EResult.K_EResultNone && !root.succeeded

    // Calculate effective progress: use byte progress if available, otherwise estimate from state
    readonly property real effectiveProgress: {
        if (root.progress > 0) {
            return root.progress
        }
        // Estimate progress based on upload state when bytes not available
        switch (root.uploadState) {
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusInvalid:
            return 0
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusPreparingConfig:
            return 10
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusPreparingContent:
            return 20
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusUploadingContent:
            return 40
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusUploadingPreviewFile:
            return 70
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusCommittingChanges:
            return 90
        default:
            return 0
        }
    }

    // Map uploadState to human-readable status text
    function uploadStateText(state: int): string {
        switch (state) {
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusInvalid:
            return qsTr("Waiting...")
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusPreparingConfig:
            return qsTr("Preparing Config...")
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusPreparingContent:
            return qsTr("Preparing Content...")
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusUploadingContent:
            return qsTr("Uploading Content...")
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusUploadingPreviewFile:
            return qsTr("Uploading Preview...")
        case Steam.EItemUpdateStatus.K_EItemUpdateStatusCommittingChanges:
            return qsTr("Committing Changes...")
        default:
            return qsTr("Processing...")
        }
    }

    width: 800
    height: 120
    padding: 10
    onPreviewImagePathChanged: img.source = Qt.resolvedUrl("file:///" + previewImagePath)

    background: Rectangle {
        radius: 4
        anchors.fill: parent
        layer.enabled: true
        color: Material.theme === Material.Light ? "white" : Material.background

        layer.effect: ElevationEffect {
            elevation: 4
        }
    }

    contentItem: Item {
        anchors.fill: parent

        Image {
            id: img

            fillMode: Image.PreserveAspectCrop
            width: parent.height * (16 / 9)

            anchors {
                top: parent.top
                left: parent.left
                bottom: parent.bottom
            }
        }

        ColumnLayout {
            spacing: 4

            anchors {
                top: parent.top
                right: parent.right
                left: img.right
                bottom: parent.bottom
                margins: 10
            }

            Text {
                id: name

                text: root.name
                verticalAlignment: Text.AlignVCenter
                wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                color: Material.primaryTextColor
                font.pointSize: 14
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Text {
                text: root.failed ? qsTr("Status: Failed") : root.succeeded ? qsTr("Status: Uploaded") : qsTr("Status: %1").arg(root.uploadStateText(root.uploadState))
                verticalAlignment: Text.AlignVCenter
                color: Material.primaryTextColor
                font.pointSize: 11
                opacity: 0.7
            }

            Label {
                objectName: "uploadErrorText"
                visible: root.failed
                text: root.errorText
                color: Material.color(Material.Red, Material.Shade300)
                font.pointSize: 11
                wrapMode: Text.Wrap
                maximumLineCount: 3
                elide: Text.ElideRight
                Layout.fillWidth: true
            }

            Item {
                Layout.fillHeight: true
            }

            RowLayout {
                visible: !root.failed
                spacing: 8
                Layout.fillWidth: true

                Text {
                    text: Math.ceil(root.effectiveProgress) + "%"
                    verticalAlignment: Text.AlignVCenter
                    color: Material.primaryTextColor
                    font.pointSize: 11
                }

                ProgressBar {
                    id: progressBar

                    Layout.fillWidth: true
                    value: root.effectiveProgress
                    to: 100
                }
            }
        }
    }
}
