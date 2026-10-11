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

    modal: true
    dim: true
    padding: 32
    anchors.centerIn: Overlay.overlay
    closePolicy: Popup.CloseOnEscape

    background: Rectangle {
        radius: 4
        color: Material.theme === Material.Light ? Material.backgroundColor : Qt.darker(Material.backgroundColor)
    }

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

        widgetLoader.active = false
        mediaPlayer.stop()
        mediaPlayer.source = ""
        root.open()
    }

    function save() {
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
            text: qsTr("Edit content")
            font.pixelSize: 20
            font.family: App.settings.font
            color: Material.primaryTextColor
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 24

            ColumnLayout {
                Layout.alignment: Qt.AlignTop
                Layout.preferredWidth: 420
                Layout.fillWidth: !root.canRender
                spacing: 12

                SPCore.TextField {
                    id: titleField
                    objectName: "contentEditTitle"
                    Layout.fillWidth: true
                    placeholderText: qsTr("Title")
                }
                SPCore.TextField {
                    id: descriptionField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Description")
                }

                Label {
                    text: qsTr("Tags")
                    color: Material.secondaryTextColor
                    font.family: App.settings.font
                }
                SPCore.TagSelector {
                    id: tagSelector
                    Layout.fillWidth: true
                    Layout.preferredHeight: 70
                }

                Label {
                    text: qsTr("Preview image")
                    color: Material.secondaryTextColor
                    font.family: App.settings.font
                }
                SPCore.ImageSelector {
                    id: imageSelector
                    Layout.fillWidth: true
                    Layout.preferredHeight: 70
                }

                // Footer lives here only when there is no preview column to host it.
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    visible: !root.canRender
                }
                RowLayout {
                    visible: !root.canRender
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: root.statusText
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
                        objectName: "contentEditCancelCompact"
                        text: qsTr("Cancel")
                        onClicked: root.close()
                    }
                    Button {
                        objectName: "contentEditSaveCompact"
                        text: qsTr("Save")
                        highlighted: true
                        onClicked: root.save()
                    }
                }
            }

            ColumnLayout {
                Layout.fillHeight: true
                visible: root.canRender
                spacing: 8

                Item {
                    id: previewArea

                    readonly property real srcW: root.renderQml && widgetLoader.implicitWidth > 0 ? widgetLoader.implicitWidth : 960
                    readonly property real srcH: root.renderQml && widgetLoader.implicitHeight > 0 ? widgetLoader.implicitHeight : 540
                    readonly property real fitScale: Math.min(1, 480 / srcW, 460 / srcH)

                    Layout.alignment: Qt.AlignHCenter
                    Layout.preferredWidth: srcW * fitScale
                    implicitHeight: srcH * fitScale

                    Rectangle {
                        anchors.fill: parent
                        color: "#101418"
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
                            anchors.fill: parent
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

                // Push the actions to the bottom so they line up with the preview
                // image row in the left column.
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                }
                RowLayout {
                    Layout.fillWidth: true
                    Layout.topMargin: 8
                    spacing: 8

                    Label {
                        Layout.fillWidth: true
                        text: root.statusText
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
            }
        }
    }
}
