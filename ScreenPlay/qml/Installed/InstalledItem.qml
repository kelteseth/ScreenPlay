import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Effects
import ScreenPlay
import ScreenPlayCore as SPCore

Item {
    id: root
    // Required properties - using readonly for better performance where appropriate
    required property string title
    required property string folderName
    required property string absoluteStoragePath
    required property int type
    required property var publishedFileID  // var for 64-bit support
    required property bool isSteamDownload
    required property bool isNew
    required property bool containsAudio
    required property bool isFavorite
    required property int exampleContent
    required property string previewGIF
    required property string previewWebP
    required property string preview
    required property double previewModified
    required property int index
    required property int itemsPerRow
    readonly property int rowIndex: Math.floor(root.index / root.itemsPerRow)
    readonly property int columnIndex: root.index % itemsPerRow
    property bool isScrolling: false

    // Using readonly properties avoids creating bindings when values are static
    readonly property bool hasLicense: {
        if (App.globalVariables.isBasicVersion() && root.type === SPCore.ContentTypes.InstalledType.GodotWallpaper) {
            return false
        }
        return true
    }

    // Pre-compute image sources to avoid repeated string concatenation. The
    // fragment loads a recaptured preview past the image cache, which is keyed
    // by URL and would otherwise keep serving the old image for the same path.
    readonly property string primaryImageSource: root.preview === "" ? "qrc:/qt/qml/ScreenPlay/assets/images/missingPreview.png" : (Qt.resolvedUrl(root.absoluteStoragePath + "/" + root.preview) + "#" + root.previewModified)

    // Prefer WebP over GIF for animated previews
    readonly property string animatedImageSource: {
        if (root.previewWebP !== "") {
            return Qt.resolvedUrl(root.absoluteStoragePath + "/" + root.previewWebP)
        } else if (root.previewGIF !== "") {
            return Qt.resolvedUrl(root.absoluteStoragePath + "/" + root.previewGIF)
        } else {
            return ""
        }
    }

    // Compute type icon once to avoid repeated checks
    readonly property string typeIconSource: {
        if (App.util.isWidget(type)) {
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_widgets.svg"
        }
        if (type === SPCore.ContentTypes.InstalledType.GodotWallpaper) {
            return "qrc:/qt/qml/ScreenPlay/assets/icons/brand_godot.svg"
        }
        if (App.util.isScene(type)) {
            return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_code.svg"
        }
        return "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_movie.svg"
    }

    readonly property string typeName: {
        switch (root.type) {
        case SPCore.ContentTypes.InstalledType.VideoWallpaper:
            return qsTr("Video wallpaper")
        case SPCore.ContentTypes.InstalledType.QMLWallpaper:
            return qsTr("QML wallpaper")
        case SPCore.ContentTypes.InstalledType.HTMLWallpaper:
            return qsTr("HTML wallpaper")
        case SPCore.ContentTypes.InstalledType.GodotWallpaper:
            return qsTr("Godot wallpaper")
        case SPCore.ContentTypes.InstalledType.GifWallpaper:
            return qsTr("GIF wallpaper")
        case SPCore.ContentTypes.InstalledType.WebsiteWallpaper:
            return qsTr("Website wallpaper")
        case SPCore.ContentTypes.InstalledType.QMLWidget:
            return qsTr("QML widget")
        case SPCore.ContentTypes.InstalledType.HTMLWidget:
            return qsTr("HTML widget")
        default:
            return qsTr("Unknown type")
        }
    }

    // Performance flags
    readonly property bool enableAnimations: !root.isScrolling

    signal clicked(var folderName, var type)
    signal openContextMenu(var point)
    signal openOpenLicensePopup

    property bool isInitialLoad: true

    // Set while the grid reorders: an item that moves into view from off-screen
    // must already be visible on its way, or the grid looks empty mid-move.
    property bool skipEntrance: false

    Component.onCompleted: {
        root.isInitialLoad = root.index < 20
        if (root.skipEntrance)
            animatedContainer.opacity = 1
        else
            showAnimation.start()
    }

    width: 320
    height: 180

    Item {
        id: animatedContainer
        anchors.fill: parent
        clip: root.isNew // Only needed for NEW orange banner
        opacity: 0  // Start invisible for entrance animation

        Rectangle {
            id: itemWrapper
            anchors.fill: parent
            color: Material.backgroundColor

            Image {
                id: primaryImage
                anchors.fill: parent
                asynchronous: true
                cache: true
                sourceSize: Qt.size(320, 180)
                fillMode: Image.PreserveAspectCrop
                smooth: false

                source: root.primaryImageSource
                opacity: root.hasLicense ? 1 : 0.3
                visible: root.preview !== ""

                // Handle loading states efficiently
                onStatusChanged: {
                    if (status === Image.Error) {
                        source = "qrc:/qt/qml/ScreenPlay/assets/images/missingPreview.png"
                    }
                }
            }

            AnimatedImage {
                id: animatedImage
                anchors.fill: parent
                asynchronous: true
                playing: animatedImage.enabled
                sourceSize: Qt.size(320, 180)
                fillMode: Image.PreserveAspectCrop
                source: root.animatedImageSource
                opacity: animatedImage.enabled ? 1 : 0
                enabled: !root.isScrolling && hoverArea.hovered && root.animatedImageSource !== ""

                OpacityAnimator {
                    running: animatedImage.enabled
                    to: animatedImage.enabled ? 1 : 0
                    duration: 400
                    easing.type: Easing.OutQuart
                }
            }

            // Fallback text for items without images
            Text {
                text: root.title
                font.family: App.settings.font
                font.pointSize: 16
                visible: !primaryImage.visible && root.hasLicense
                color: Material.primaryTextColor
                anchors.centerIn: parent
                horizontalAlignment: Text.AlignHCenter
            }

            Image {
                id: audioIcon
                width: 20
                height: 20
                opacity: 0.25
                visible: root.containsAudio
                source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_contains_audio.svg"
                sourceSize: Qt.size(20, 20)
                asynchronous: true
                // Not anchored to the type badge, which widens when it shows its name.
                anchors {
                    top: parent.top
                    left: parent.left
                    topMargin: 10
                    leftMargin: 40
                }
            }

            SPCore.HoverIconBadge {
                id: typeBadge
                objectName: "typeBadge" + root.index
                iconSource: root.typeIconSource
                label: root.typeName
                labelOnHover: true
                highlighted: root.state === "hover"
                iconSize: 20
                anchors {
                    top: parent.top
                    left: parent.left
                    margins: 6
                }
            }

            Rectangle {
                width: 120
                height: 20
                visible: root.isNew
                color: Material.color(Material.Orange)

                anchors {
                    top: parent.top
                    right: parent.right
                    rightMargin: -60
                    topMargin: -20
                }

                transform: Rotation {
                    angle: 45
                }

                Text {
                    font.family: App.settings.font
                    font.pointSize: 9
                    renderType: Text.QtRendering
                    color: "white"
                    text: qsTr("NEW")
                    smooth: true
                    antialiasing: true
                    anchors.centerIn: parent
                }
            }

            // Only where it matters: an author subscribed to their own item has
            // both versions in the grid, with the same title and preview.
            SPCore.ContentSourceBadge {
                objectName: "contentSourceBadge" + root.index
                readOnly: root.isSteamDownload
                labelOnHover: true
                highlighted: root.state === "hover"
                iconSize: typeBadge.iconSize
                visible: root.isSteamDownload || Number(root.publishedFileID) > 0
                anchors {
                    left: typeBadge.left
                    top: typeBadge.bottom
                    topMargin: 4
                }
            }

            // License lock indicator
            ToolButton {
                enabled: false
                visible: !root.hasLicense
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/font-awsome/lock-solid.svg"
                icon.height: 14
                icon.width: 11
                icon.color: "gold"
                opacity: .5
                anchors {
                    top: parent.top
                    right: parent.right
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            enabled: !root.isScrolling
            // hoverEnabled: !root.isScrolling
            // // cursorShape also changes even when hoverArea is disabled
            // cursorShape: root.isScrolling ? Qt.ArrowCursor : Qt.PointingHandCursor
            acceptedButtons: Qt.LeftButton | Qt.RightButton

            onClicked: function (mouse) {
                if (!root.hasLicense) {
                    root.openOpenLicensePopup()
                    return
                }

                if (mouse.button === Qt.LeftButton && !App.util.isWidget(root.type)) {
                    root.clicked(root.folderName, root.type)
                } else if (mouse.button === Qt.RightButton) {
                    root.openContextMenu(Qt.point(mouseX, mouseY))
                }
            }
        }

        Button {
            id: widgetButton
            objectName: "btnStartWidget"
            text: qsTr("Start")
            visible: widgetButton.enabled
            opacity: hoverArea.hovered ? 1 : 0
            enabled: App.util.isWidget(root.type) && hoverArea.hovered

            anchors {
                horizontalCenter: parent.horizontalCenter
                bottom: parent.bottom
                bottomMargin: 5
            }

            onClicked: {
                App.screenPlayManager.startWidget(root.absoluteStoragePath, App.screenPlayManager.nextWidgetPosition(), {}, true)
            }
        }
        ToolButton {
            objectName: "btnFavorite" + root.index
            opacity: root.isFavorite || hoverArea.hovered ? 1 : 0
            icon.source: root.isFavorite ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_star.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_star_border.svg"
            icon.color: root.isFavorite ? Material.color(Material.Amber) : "white"
            icon.width: 20
            icon.height: 20
            ToolTip.text: root.isFavorite ? qsTr("Remove from favorites") : qsTr("Add to favorites")
            ToolTip.delay: 500
            ToolTip.visible: hovered

            anchors {
                right: parent.right
                bottom: parent.bottom
            }

            onClicked: App.installedListModel.setFavorite(root.folderName, !root.isFavorite)
        }
        HoverHandler {
            id: hoverArea
            target: parent
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            cursorShape: root.isScrolling ? Qt.ArrowCursor : Qt.PointingHandCursor
        }
    }

    states: [
        State {
            name: "hover"
            when: hoverArea.hovered && root.enableAnimations

            PropertyChanges {
                animatedContainer.scale: 1.05
            }
            PropertyChanges {
                audioIcon.opacity: 0.8
            }
        }
    ]

    transitions: [
        Transition {
            enabled: root.enableAnimations

            ParallelAnimation {
                ScaleAnimator {
                    target: animatedContainer
                    duration: 300
                    easing.type: Easing.OutQuart
                }

                OpacityAnimator {
                    target: audioIcon
                    duration: 300
                    easing.type: Easing.OutQuart
                }
            }
        }
    ]

    SequentialAnimation {
        id: showAnimation
        running: false

        PauseAnimation {
            // A delegate the filter just removed has index -1.
            duration: Math.max(0, root.isInitialLoad ? (root.rowIndex + root.columnIndex) * 45 : root.columnIndex * 40)
        }

        ParallelAnimation {
            OpacityAnimator {
                target: animatedContainer
                from: 0
                to: 1
                duration: 250
                easing.type: Easing.OutQuad
            }

            YAnimator {
                target: animatedContainer
                from: 40
                to: 0
                duration: 400
                easing.type: Easing.OutCubic
            }

            ScaleAnimator {
                target: animatedContainer
                from: 0.85
                to: 1
                duration: 400
                easing.type: Easing.OutBack
                easing.overshoot: 2
            }
        }
    }
}
