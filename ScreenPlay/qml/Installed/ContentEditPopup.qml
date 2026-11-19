import QtCore as QCore
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtMultimedia
import ScreenPlay
import ScreenPlayCore as SPCore

Popup {
    id: root

    property url storageUrl
    property int contentType: 0
    property string mainFile: "main.qml"
    property url currentPreview
    property Item modalSource

    // Transient status line (capture / save feedback). Set via showStatus() so it
    // fades out on its own instead of lingering until the popup is reopened.
    property string statusText: ""
    function showStatus(message) {
        root.statusText = message
        statusTimer.restart()
    }

    Timer {
        id: statusTimer
        interval: 4000
        onTriggered: root.statusText = ""
    }

    readonly property bool renderQml: contentType === SPCore.ContentTypes.InstalledType.QMLWidget || contentType === SPCore.ContentTypes.InstalledType.QMLWallpaper
    readonly property bool renderVideo: contentType === SPCore.ContentTypes.InstalledType.VideoWallpaper
    readonly property bool canRender: renderQml || renderVideo
    // Video and GIF wallpapers get no settings list on the Configure page.
    readonly property bool configureShowsSettings: contentType !== SPCore.ContentTypes.InstalledType.VideoWallpaper && contentType !== SPCore.ContentTypes.InstalledType.GifWallpaper

    modal: true
    dim: true
    padding: 32
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    component CardHeadline: Label {
        color: Material.foreground
        font.family: App.settings.font
        font.pointSize: 12
    }

    component CardDivider: Rectangle {
        Layout.fillWidth: true
        implicitHeight: 1
        color: Material.dividerColor
    }

    // The same pair as the Settings page: the window color with cards on top.
    background: Rectangle {
        radius: 5
        color: Material.theme === Material.Dark ? Qt.darker(Material.backgroundColor) : Material.backgroundColor
        // Nearly the same color as the blurred page behind it.
        border.width: 1
        border.color: Material.dividerColor
    }

    Overlay.modal: SPCore.ModalBackgroundBlur {
        colorOverlayOpacity: .4
        blur: .6
        sourceItem: root.modalSource
        hideSource: root.hideModalSource
    }

    // Shows the page again during the exit animation, or it would stay hidden
    // behind the fading blur.
    property bool hideModalSource: true
    onAboutToHide: root.hideModalSource = false
    onAboutToShow: root.hideModalSource = true

    onClosed: {
        widgetLoader.active = false
        mediaPlayer.stop()
        mediaPlayer.source = ""
    }

    // Activate the heavy render only after the open animation has finished, so the
    // popup slides in smoothly instead of stuttering while the content loads.
    onOpened: {
        if (root.renderQml) {
            widgetLoader.active = true
        } else if (root.renderVideo) {
            mediaPlayer.source = root.storageUrl + "/" + root.mainFile
            mediaPlayer.play()
        }
    }

    function openFor(url, type) {
        root.storageUrl = url
        root.contentType = type
        const data = App.util.readProjectJson(url)
        titleField.text = data.title !== undefined ? data.title : ""
        descriptionField.text = data.description !== undefined ? data.description : ""
        tagSelector.setTags(data.tags !== undefined ? data.tags : [])
        const previewFile = data.preview !== undefined && data.preview.length > 0 ? data.preview : "preview.png"
        root.currentPreview = root.storageUrl + "/" + previewFile
        imageSelector.imageSource = root.currentPreview
        root.mainFile = (data.file !== undefined && data.file.length > 0) ? data.file : "main.qml"
        statusTimer.stop()
        root.statusText = ""
        settingsEditor.load(data.properties)
        tabBar.currentIndex = 0

        widgetLoader.active = false
        mediaPlayer.stop()
        mediaPlayer.source = ""
        root.open()
    }

    function save() {
        if (settingsEditor.dirty && !settingsEditor.valid) {
            tabBar.currentIndex = 1
            settingsEditor.selectFirstError()
            root.showStatus(qsTr("Fix the marked settings first"))
            return
        }
        var fields = {
            "title": titleField.text,
            "description": descriptionField.text,
            "tags": tagSelector.getTags()
        }
        const picked = imageSelector.imageSource !== "" && imageSelector.imageSource.toString() !== root.currentPreview.toString()
        if (picked) {
            if (!App.util.setPreviewImage(imageSelector.imageSource, root.storageUrl)) {
                root.showStatus(qsTr("Could not save preview.png"))
                return
            }
            fields.preview = "preview.png"
        }
        // Left out when untouched, so saving a new title can't rewrite settings
        // that were written by hand.
        if (settingsEditor.dirty)
            fields.properties = settingsEditor.toProperties()
        if (App.util.writeProjectJson(root.storageUrl, fields)) {
            root.close()
        } else {
            root.showStatus(qsTr("Could not save project.json"))
        }
    }

    function capture() {
        const target = root.renderVideo ? videoOutput : widgetLoader.item
        if (!target)
            return
        // Capture into a temp file; save() copies it into the content folder, so
        // Cancel leaves the existing preview.png untouched.
        const outUrl = QCore.StandardPaths.writableLocation(QCore.StandardPaths.TempLocation) + "/screenplay_preview_capture.png";
        const started = target.grabToImage(function (result) {
            if (result.saveToFile(App.util.toLocal(outUrl))) {
                captureButton.flashSuccess()
                // Same path on every capture, so force a reload of the thumbnail.
                imageSelector.imageSource = outUrl
                imageSelector.reload()
            } else {
                root.showStatus(qsTr("Could not save the captured preview"))
            }
        }, Qt.size(target.width * 2, target.height * 2))
        if (!started)
            root.showStatus(qsTr("Nothing to capture yet"))
    }

    contentItem: ColumnLayout {
        spacing: 16

        Label {
            text: qsTr("Edit project settings")
            font.pixelSize: 20
            font.family: App.settings.font
            color: Material.primaryTextColor
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            TabBar {
                id: tabBar

                background: null

                TabButton {
                    objectName: "contentEditTabDetails"
                    width: implicitWidth
                    text: qsTr("Details")
                    font.family: App.settings.font
                }
                TabButton {
                    objectName: "contentEditTabSettings"
                    width: implicitWidth
                    text: qsTr("Settings")
                    font.family: App.settings.font
                }
            }

            Label {
                Layout.fillWidth: true
                Layout.leftMargin: 16
                Layout.rightMargin: 8
                text: root.statusText
                horizontalAlignment: Text.AlignRight
                opacity: text !== "" ? 1 : 0
                elide: Text.ElideRight
                color: Material.secondaryTextColor
                font.family: App.settings.font
                Behavior on opacity {
                    NumberAnimation {
                        duration: 250
                    }
                }
            }
            Button {
                objectName: "contentEditDocs"
                flat: true
                text: qsTr("Docs")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_open_in_new.svg"
                icon.width: 16
                icon.height: 16
                font.family: App.settings.font
                onClicked: Qt.openUrlExternally("https://kelteseth.gitlab.io/ScreenPlayDocs/projectfile/" + (tabBar.currentIndex === 1 ? "#settings" : ""))
            }
            Button {
                objectName: "contentEditCancel"
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            Button {
                objectName: "contentEditSave"
                text: qsTr("Save")
                highlighted: true
                onClicked: root.save()
            }
        }

        StackLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            // A fixed height: by default this is the tallest page, and the lists on
            // the Settings page are as tall as all their entries.
            Layout.preferredHeight: 520
            currentIndex: tabBar.currentIndex

            RowLayout {
                spacing: 20

                Pane {
                    Layout.preferredWidth: 380
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    padding: 20
                    background: SettingsCardBackground {}

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 12

                        SPCore.TextField {
                            id: titleField
                            objectName: "contentEditTitle"
                            Layout.fillWidth: true
                            placeholderText: qsTr("Title")
                        }
                        ScrollView {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.preferredHeight: 64

                            TextArea {
                                id: descriptionField

                                objectName: "contentEditDescription"
                                placeholderText: qsTr("Description")
                                wrapMode: TextArea.Wrap
                                selectByMouse: true
                                font.family: App.settings.font
                            }
                        }

                        CardDivider {}

                        CardHeadline {
                            text: qsTr("Tags")
                        }
                        SPCore.TagSelector {
                            id: tagSelector

                            Layout.fillWidth: true
                            Layout.preferredHeight: 64
                        }
                    }
                }

                Pane {
                    Layout.preferredWidth: 540
                    Layout.alignment: Qt.AlignTop
                    // Without a live preview this card is only the image picker.
                    Layout.fillHeight: root.canRender
                    padding: 20
                    background: SettingsCardBackground {}

                    ColumnLayout {
                        anchors.fill: parent
                        spacing: 12

                        Item {
                            id: previewArea

                            readonly property real srcW: root.renderQml && widgetLoader.implicitWidth > 0 ? widgetLoader.implicitWidth : 960
                            readonly property real srcH: root.renderQml && widgetLoader.implicitHeight > 0 ? widgetLoader.implicitHeight : 540
                            readonly property real fitScale: Math.min(1, width / srcW, height / srcH)

                            visible: root.canRender
                            Layout.fillWidth: true
                            Layout.fillHeight: true

                            Rectangle {
                                anchors.fill: parent
                                color: SPCore.Colors.previewBackground
                                radius: 8
                                clip: true

                                Loader {
                                    id: widgetLoader
                                    visible: root.renderQml
                                    width: previewArea.srcW
                                    height: previewArea.srcH
                                    anchors.centerIn: parent
                                    transformOrigin: Item.Center
                                    scale: previewArea.fitScale
                                    active: false
                                    asynchronous: true
                                    source: root.renderQml && root.storageUrl.toString() !== "" ? (root.storageUrl + "/" + root.mainFile) : ""
                                    onStatusChanged: {
                                        if (status === Loader.Error)
                                            root.showStatus(qsTr("Failed to load the item's QML."))
                                    }
                                }

                                VideoOutput {
                                    id: videoOutput
                                    visible: root.renderVideo
                                    // The size of the captured preview, so not the whole area.
                                    anchors.centerIn: parent
                                    width: previewArea.srcW * previewArea.fitScale
                                    height: previewArea.srcH * previewArea.fitScale
                                    fillMode: VideoOutput.PreserveAspectCrop
                                }
                                MediaPlayer {
                                    id: mediaPlayer
                                    videoOutput: videoOutput
                                    loops: MediaPlayer.Infinite
                                }
                            }
                        }

                        // Scrub the video to pick the exact frame to capture. Pressing it
                        // pauses playback so the chosen frame stays on screen.
                        Slider {
                            id: frameSlider
                            visible: root.renderVideo
                            Layout.fillWidth: true
                            from: 0
                            to: mediaPlayer.duration > 0 ? mediaPlayer.duration : 1
                            enabled: mediaPlayer.seekable
                            onPressedChanged: {
                                if (pressed)
                                    mediaPlayer.pause()
                            }
                            onMoved: mediaPlayer.position = value

                            Binding {
                                target: frameSlider
                                property: "value"
                                value: mediaPlayer.position
                                when: !frameSlider.pressed
                                restoreMode: Binding.RestoreBinding
                            }
                        }

                        Button {
                            id: captureButton
                            visible: root.canRender
                            Layout.alignment: Qt.AlignHCenter
                            enabled: root.renderVideo ? mediaPlayer.hasVideo : (widgetLoader.status === Loader.Ready)
                            onClicked: root.capture()

                            // 0 = normal, 1 = success (orange + check). Driven by the states
                            // below so the flash is a pure state transition, no timer.
                            property real flash: 0
                            readonly property bool showSuccess: flash > 0.5
                            function flashSuccess() {
                                state = "idle"
                                state = "flash"
                            }

                            text: showSuccess ? qsTr("Saved") : qsTr("Capture preview")
                            icon.source: showSuccess ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_done.svg" : ""
                            icon.color: "white"
                            font.family: App.settings.font
                            Material.foreground: showSuccess ? "white" : Material.primaryTextColor

                            background: Rectangle {
                                readonly property color normalColor: Material.color(Material.Grey, Material.theme === Material.Light ? Material.Shade300 : Material.Shade700)
                                readonly property color baseColor: captureButton.down ? Qt.darker(normalColor, 1.2) : normalColor
                                readonly property color orangeColor: Material.color(Material.Orange)
                                implicitHeight: 40
                                radius: 4
                                color: Qt.tint(baseColor, Qt.rgba(orangeColor.r, orangeColor.g, orangeColor.b, captureButton.flash))
                                opacity: captureButton.enabled ? 1 : 0.4
                            }

                            state: "idle"
                            states: [
                                State {
                                    name: "idle"
                                    PropertyChanges {
                                        target: captureButton
                                        flash: 0
                                    }
                                },
                                State {
                                    name: "flash"
                                    PropertyChanges {
                                        target: captureButton
                                        flash: 1
                                    }
                                }
                            ]
                            transitions: [
                                Transition {
                                    to: "flash"
                                    SequentialAnimation {
                                        NumberAnimation {
                                            target: captureButton
                                            property: "flash"
                                            to: 1
                                            duration: 200
                                            easing.type: Easing.OutCubic
                                        }
                                        PauseAnimation {
                                            duration: 900
                                        }
                                        ScriptAction {
                                            script: captureButton.state = "idle"
                                        }
                                    }
                                },
                                Transition {
                                    to: "idle"
                                    NumberAnimation {
                                        target: captureButton
                                        property: "flash"
                                        to: 0
                                        duration: 350
                                        easing.type: Easing.InCubic
                                    }
                                }
                            ]
                        }

                        CardDivider {
                            visible: root.canRender
                        }

                        CardHeadline {
                            text: qsTr("Preview image")
                        }
                        SPCore.ImageSelector {
                            id: imageSelector

                            objectName: "contentEditImageSelector"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 64
                        }
                    }
                }
            }

            ProjectSettingsEditor {
                id: settingsEditor

                objectName: "contentEditSettings"
                storageUrl: root.storageUrl
                notice: root.configureShowsSettings ? "" : qsTr("The Configure page doesn't show settings for this type of content yet.")
            }
        }
    }
}
