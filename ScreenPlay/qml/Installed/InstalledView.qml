import QtQuick
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQuick.Effects
import QtQuick.Controls.impl
import QtQuick.Controls.Material
import QtCore as QCore
import ScreenPlay
import ScreenPlayCore as SPCore
import "../Components"
import "qrc:/qt/qml/ScreenPlayCore/qml/InstantPopup.js" as InstantPopup

Item {
    id: root

    property bool refresh: false
    property bool enabled: true
    property bool installedLoadingFinished: false

    property Item modalSource
    signal setNavigationItem(var pos)

    function checkIsContentInstalled() {
        if (App.installedListModel.count !== 0) {
            gridView.contentY = -82
        }
    }
    StackView.onStatusChanged: {
        if (StackView.status == StackView.Deactivating) {
            installedDrawer.close()
        }
        if (StackView.status == StackView.Active) {
            App.installedListModel.reset()
        }
    }

    InstalledDrawer {
        id: installedDrawer
        objectName: "installedDrawer"
        width: root.width
        modalSource: root.modalSource
    }

    StackView.onActivated: {
        navWrapper.state = "in"
        root.checkIsContentInstalled()
    }

    Action {
        shortcut: "F5"
        onTriggered: {
            root.installedLoadingFinished = false
            App.installedListModel.reset()
        }
    }

    Connections {
        function onInstalledLoadingFinished() {
            root.installedLoadingFinished = true
            root.checkIsContentInstalled()
        }

        function onCountChanged(count) {
            if (count === 0)
                root.checkIsContentInstalled()
        }

        target: App.installedListModel
    }

    ScreenPlayProPopup {
        id: screenPlayProView
        modalSource: root.modalSource
    }

    Connections {
        function onSortChanged() {
            gridView.positionViewAtBeginning()
        }

        target: App.installedListFilter
    }

    // The filter resets the list on a category change, which would cut the old
    // items away instantly. Fade them out first, then let the new ones wave in.
    SequentialAnimation {
        id: categorySwitchAnimation

        property int searchType
        property bool favorites: false

        ParallelAnimation {
            OpacityAnimator {
                target: gridView
                to: 0
                duration: 100
                easing.type: Easing.InQuad
            }
            ScaleAnimator {
                target: gridView
                to: 0.98
                duration: 100
                easing.type: Easing.InQuad
            }
        }
        ScriptAction {
            script: {
                if (categorySwitchAnimation.favorites)
                    App.installedListFilter.showFavorites()
                else
                    App.installedListFilter.sortBySearchType(categorySwitchAnimation.searchType)
                gridView.opacity = 1
                gridView.scale = 1
            }
        }
    }

    Timer {
        id: reorderWindow
        interval: 450
    }

    Connections {
        function onRowsMoved() {
            reorderWindow.restart()
        }

        target: App.installedListFilter
    }

    SPCore.MaterialGridView {
        id: gridView
        objectName: "gridView"
        visible: root.installedLoadingFinished

        property bool isDragging: false
        property bool isScrolling: gridView.verticalVelocity !== 0

        readonly property int itemsPerRow: Math.floor(gridView.width / gridView.cellWidth)

        anchors.fill: parent
        cellWidth: 340
        cellHeight: 200
        interactive: root.enabled
        onDragStarted: isDragging = true
        onDragEnded: isDragging = false
        model: App.installedListFilter
        delegate: InstalledItem {
            id: delegate
            objectName: "installedItem" + delegate.index
            isScrolling: gridView.isScrolling
            skipEntrance: reorderWindow.running
            focus: true
            itemsPerRow: gridView.itemsPerRow
            onClicked: function (folderName, type) {
                installedDrawer.setInstalledDrawerItem(folderName, type)
            }

            onOpenOpenLicensePopup: function () {
                screenPlayProView.open()
            }

            onOpenContextMenu: function (position) {
                // Set the menu to the current item informations
                contextMenu.publishedFileID = delegate.publishedFileID
                contextMenu.absoluteStoragePath = delegate.absoluteStoragePath
                contextMenu.fileName = delegate.title
                contextMenu.type = delegate.type
                contextMenu.exampleContent = delegate.exampleContent

                if (contextMenu.editGodotItem)
                    contextMenu.editGodotItem.destroy()
                if (contextMenu.updateGodotItem)
                    contextMenu.updateGodotItem.destroy()

                const pos = delegate.mapToItem(root, position.x, position.y)
                // Disable duplicate opening. The can happen if we
                // call popup when we are in the closing animtion.
                if (contextMenu.visible || contextMenu.opened)
                    return
                if (delegate.type === SPCore.ContentTypes.InstalledType.GodotWallpaper) {
                    contextMenu.editGodotItem = editGodotWallpaperComp.createObject()
                    contextMenu.insertItem(0, contextMenu.editGodotItem)
                    contextMenu.updateGodotItem = updateGodotWallpaperComp.createObject()
                    contextMenu.insertItem(0, contextMenu.updateGodotItem)
                }
                contextMenu.popup(pos.x, pos.y)
            }
        }
        move: Transition {
            NumberAnimation {
                properties: "x,y"
                duration: 400
                easing.type: Easing.OutCubic
            }
        }
        removeDisplaced: Transition {
            SequentialAnimation {
                PauseAnimation {
                    duration: 150
                }
                NumberAnimation {
                    properties: "x,y"
                    duration: 250
                    easing.type: Easing.InOutQuart
                }
            }
        }

        anchors {
            topMargin: 0
            rightMargin: 0
            leftMargin: 30
        }

        header: Item {
            height: 82
            width: root.width - gridView.leftMargin
        }

        // To not cover the items on the botton when the
        // Drawer is active
        footer: Item {
            height: 300
            visible: root.installedLoadingFinished && App.installedListModel.count !== 0 && !noFavorites.visible
            width: parent.width

            Text {
                id: txtFooter
                font.family: App.settings.font
                font.pointSize: 14
                text: qsTr("Get more Wallpaper & Widgets from the Steam Workshop!")
                color: Material.hintTextColor
                visible: App.globalVariables.isSteamVersion()
                anchors {
                    top: parent.top
                    topMargin: 20
                    horizontalCenter: parent.horizontalCenter
                }
            }
        }

        ScrollBar.vertical: ScrollBar {
            snapMode: ScrollBar.SnapOnRelease
        }
    }

    ColumnLayout {
        id: noFavorites
        objectName: "installedNoFavorites"
        anchors.centerIn: parent
        spacing: 24
        visible: root.installedLoadingFinished && App.installedListFilter.favoritesOnly && App.installedListFilter.searchText.length === 0 && gridView.count === 0

        IconImage {
            source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_star_border.svg"
            sourceSize: Qt.size(96, 96)
            color: Material.hintTextColor
            Layout.preferredWidth: 96
            Layout.preferredHeight: 96
            Layout.alignment: Qt.AlignHCenter
        }
        Text {
            text: qsTr("You don't have any favorites yet.")
            font.family: App.settings.font
            font.pointSize: 14
            color: Material.secondaryTextColor
            Layout.alignment: Qt.AlignHCenter
        }
    }

    Component {
        id: editGodotWallpaperComp

        MenuItem {
            text: qsTr("Edit in Godot Editor")
            objectName: "editWallpaper"
            enabled: contextMenu.type === SPCore.ContentTypes.InstalledType.GodotWallpaper
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_edit.svg"
            onClicked: {
                App.godotHandler.openGodotEditor(contextMenu.absoluteStoragePath, App.globalVariables.godotEditorExecutablePath)
            }
        }
    }

    SPCore.Dialog {
        id: userManualUpdateGodotWallpaperDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 400
        focus: true
        modalSource: root.modalSource
        closePolicy: Popup.NoAutoClose
        onOpened: {
            const overwrite = true
            App.godotHandler.exportGodotProject(contextMenu.absoluteStoragePath, App.globalVariables.godotEditorExecutablePath, overwrite).then(result => {
                if (result.success) {
                    console.log(LoggingCategories.installed, "Export result:", result.success)
                } else {
                    InstantPopup.openErrorPopup(root, result.message)
                }
                userManualUpdateGodotWallpaperDialog.close()
            })
        }

        ColumnLayout {
            width: parent.width
            spacing: 20

            Text {
                text: qsTr("Updating Godot Wallpaper...")
                color: Material.primaryTextColor
                font.pointSize: 18
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }
            BusyIndicator {
                id: busyIndicator
                Layout.alignment: Qt.AlignHCenter
            }
        }
    }
    Component {
        id: updateGodotWallpaperComp

        MenuItem {
            text: qsTr("Update Godot Wallpaper")
            objectName: "editWallpaper"
            enabled: contextMenu.type === SPCore.ContentTypes.InstalledType.GodotWallpaper
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_cached.svg"
            onClicked: userManualUpdateGodotWallpaperDialog.open()
            hoverEnabled: true
            ToolTip.delay: 500
            ToolTip.visible: hovered
            ToolTip.text: qsTr("Godot Wallpaper must be exported to a zip file to be displayed. This must be done once after you are finished editing the Wallpaper.\nThe project will get automatically reexported if the version number has been increased in the project.json.")
        }
    }
    Menu {
        id: contextMenu
        objectName: "installedItemContextMenu"
        // Must be var to support 64-bit size!
        property var publishedFileID: 0
        property var type: 0
        property int exampleContent: SPCore.ContentTypes.ExampleContent.UserInstalled
        property url absoluteStoragePath
        property string fileName
        // We need to dynamically add this menu item
        // if it is a Godot Wallpaper, see onOpenContextMenu
        property var editGodotItem
        property var updateGodotItem

        width: {
            var result = 0
            var padding = 0
            for (var i = 0; i < count; ++i) {
                var item = itemAt(i)
                result = Math.max(item.contentItem.implicitWidth, result)
                padding = Math.max(item.padding, padding)
            }
            return result + padding * 2
        }

        MenuItem {
            text: qsTr("Open containing folder")
            objectName: "openFolder"
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_folder_open.svg"
            onClicked: {
                App.util.openFolderInExplorer(contextMenu.absoluteStoragePath)
            }
        }

        MenuItem {
            text: qsTr("Edit…")
            objectName: "editContent"
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_edit.svg"
            // Edit title/description/tags; live preview capture for QML content.
            // Shipped examples live in the install (or source) tree and Workshop
            // items are rewritten by Steam on update, so only the user's own
            // content is editable. That also keeps the live preview, which runs
            // the item's QML inside this process, away from Workshop downloads.
            visible: contextMenu.exampleContent === SPCore.ContentTypes.ExampleContent.UserInstalled && contextMenu.publishedFileID === 0 && (App.util.isWidget(contextMenu.type) || contextMenu.type === SPCore.ContentTypes.InstalledType.QMLWallpaper || contextMenu.type === SPCore.ContentTypes.InstalledType.HTMLWallpaper || contextMenu.type === SPCore.ContentTypes.InstalledType.VideoWallpaper)
            onClicked: contentEditPopup.openFor(contextMenu.absoluteStoragePath, contextMenu.type)
        }

        MenuItem {
            text: qsTr("Export to zip")
            objectName: "exportItem"
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_import_export_.svg"
            onClicked: {
                exportFileDialog.absoluteStoragePath = contextMenu.absoluteStoragePath
                let urlFileName = QCore.StandardPaths.writableLocation(QCore.StandardPaths.DesktopLocation) + "/" + contextMenu.fileName + ".screenplay"
                exportFileDialog.currentFile = urlFileName
                exportFileDialog.open()
            }
        }

        MenuItem {
            text: enabled ? qsTr("Remove Item") : qsTr("Remove via Workshop")
            objectName: enabled ? "removeItem" : "removeWorkshopItem"
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_delete.svg"
            // Shipped example content is read-only and cannot be removed.
            visible: contextMenu.exampleContent === SPCore.ContentTypes.ExampleContent.UserInstalled
            enabled: contextMenu.publishedFileID === 0 || !App.globalVariables.isSteamVersion()
            onClicked: {
                deleteDialog.open()
            }
        }

        MenuItem {
            text: qsTr("Open Workshop Page")
            enabled: contextMenu.publishedFileID !== 0 && App.globalVariables.isSteamVersion()
            icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_steam.svg"
            onClicked: {
                Qt.openUrlExternally("steam://url/CommunityFilePage/" + contextMenu.publishedFileID)
            }
        }
    }
    ContentEditPopup {
        id: contentEditPopup
        objectName: "contentEditPopup"
        modalSource: root.modalSource
    }

    SPCore.Dialog {
        id: deleteDialog
        title: qsTr("Are you sure you want to delete this item?")
        standardButtons: Dialog.Ok | Dialog.Cancel
        modal: true
        dim: true
        modalSource: root.modalSource
        anchors.centerIn: Overlay.overlay
        onAccepted: {
            installedDrawer.close()
            if (!App.installedListModel.deinstallItemAt(contextMenu.absoluteStoragePath)) {
                console.error(LoggingCategories.installed, "Unable to uninstall item:", contextMenu.absoluteStoragePath)
            }
        }
    }

    FileDialog {
        id: exportFileDialog
        fileMode: FileDialog.SaveFile
        property string absoluteStoragePath
        onAccepted: {
            exportFileProgressDialog.open()
        }
    }

    SPCore.Dialog {
        id: exportFileProgressDialog
        modal: true
        anchors.centerIn: Overlay.overlay
        width: 400
        focus: true
        modalSource: root.modalSource
        closePolicy: Popup.NoAutoClose
        onOpened: {
            const success = archive.exportProject(exportFileDialog.absoluteStoragePath, exportFileDialog.currentFile)
        }

        onClosed: exportProgressBar.value = 0
        ColumnLayout {
            width: parent.width
            spacing: 20

            Text {
                text: qsTr("Export Content...")
                color: Material.primaryTextColor
                font.pointSize: 18
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }
            ProgressBar {
                id: exportProgressBar
                from: 0
                to: 100
                Layout.alignment: Qt.AlignHCenter
            }
        }
        Connections {
            id: exportConnections
            target: archive
            function onCompressionProgressChanged(file, proc, total, br, bt) {
                exportProgressBar.value = (br * 100 / bt)
            }
            function onCompressionFinished() {
                exportFileProgressDialog.close()
            }
        }
    }

    SPCore.SPArchive {
        id: archive
    }

    DropArea {
        id: dropArea
        anchors.fill: parent
        property string filePath
        onEntered: function (drag) {
            dropPopup.open()
        }
        onDropped: function (drop) {
            dropPopup.close()
            dropArea.enabled = false
            if (drop.urls.length > 1) {
                importProjectErrorDialog.title = qsTr("We only support adding one item at once.")
                importProjectErrorDialog.open()
                return
            }
            var file = ""
            // Convert url to string
            file = "" + drop.urls[0]
            if (!file.endsWith('.screenplay')) {
                importProjectErrorDialog.title = qsTr("File type not supported. We only support '.screenplay' files.")
                importProjectErrorDialog.open()
                return
            }
            importDialog.open()
            dropArea.filePath = file
        }
        onExited: {
            dropPopup.close()
        }

        SPCore.Dialog {
            id: importProjectErrorDialog
            modal: true
            modalSource: root.modalSource
            anchors.centerIn: Overlay.overlay
            standardButtons: Dialog.Ok
            onAccepted: importProjectErrorDialog.close()
        }
        SPCore.Dialog {
            id: importDialog
            modal: true
            modalSource: root.modalSource
            anchors.centerIn: Overlay.overlay
            width: 400
            focus: true
            closePolicy: Popup.NoAutoClose
            onClosed: importProgressBar.value = 0
            onOpened: {
                const success = archive.importProject(dropArea.filePath, App.globalVariables.localStoragePath)
                console.log(LoggingCategories.installed, "Import finished:", success)
                dropArea.filePath = ""
            }
            ColumnLayout {
                width: parent.width
                spacing: 20
                Text {
                    text: qsTr("Import Content...")
                    color: Material.primaryTextColor
                    font.pointSize: 18
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                }
                ProgressBar {
                    id: importProgressBar
                    from: 0
                    to: 100
                    Layout.alignment: Qt.AlignHCenter
                }
                Connections {
                    id: importConnections
                    target: archive
                    function onExtractionProgressChanged(file, proc, total, br, bt) {
                        importProgressBar.value = (br * 100 / bt)
                    }
                    function onExtractionFinished() {
                        importDialog.close()
                    }
                }
            }
        }
    }

    Pane {
        id: invalidStoragePathView
        anchors.centerIn: parent
        width: Math.min(parent.width - 80, 640)
        visible: !isValid && root.installedLoadingFinished
        enabled: visible
        padding: 24
        property bool isValid: (App.globalVariables.localStoragePath + "") !== ""
        property bool isSteam: App.globalVariables.isSteamVersion()
        property bool searchFailed: false

        contentItem: ColumnLayout {
            spacing: 12

            Label {
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
                color: Material.accentColor
                font.pixelSize: 18
                text: invalidStoragePathView.isSteam ? qsTr("Steam Workshop folder not found") : qsTr("Content folder not found")
                wrapMode: Text.WordWrap
            }

            Label {
                Layout.fillWidth: true
                color: Material.secondaryTextColor
                text: invalidStoragePathView.isSteam ? qsTr("ScreenPlay stores your wallpapers and widgets in the Steam Workshop folder, but could not find a Steam library on this computer. Start Steam and search again, or choose the folder yourself. It is usually here:") : qsTr("Choose a folder where ScreenPlay stores your wallpapers and widgets.")
                wrapMode: Text.WordWrap
                lineHeight: 1.2
            }

            TextField {
                Layout.fillWidth: true
                visible: invalidStoragePathView.isSteam
                readOnly: true
                selectByMouse: true
                text: App.settings.typicalSteamWorkshopPath()
            }

            Label {
                Layout.fillWidth: true
                visible: invalidStoragePathView.isSteam
                color: Material.secondaryTextColor
                text: qsTr("If you keep games in another Steam library, choose the \"steamapps/workshop/content/672870\" folder inside it. Create the folder if it does not exist yet.")
                wrapMode: Text.WordWrap
                lineHeight: 1.2
            }

            Label {
                Layout.fillWidth: true
                visible: invalidStoragePathView.searchFailed
                color: Material.color(Material.Orange)
                text: qsTr("Still no Steam library found. Please choose the folder yourself.")
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.topMargin: 12
                Layout.alignment: Qt.AlignHCenter
                spacing: 8

                Button {
                    visible: invalidStoragePathView.isSteam
                    text: qsTr("Search again")
                    onClicked: invalidStoragePathView.searchFailed = !App.settings.initSteamInstalledPath()
                    icon {
                        source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_search.svg"
                        width: 20
                        height: 20
                    }
                }
                Button {
                    text: qsTr("Choose folder")
                    highlighted: true
                    onClicked: storagePathFolderDialog.open()
                    icon {
                        source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_folder_open.svg"
                        width: 20
                        height: 20
                    }
                }
                Button {
                    text: qsTr("Get help")
                    flat: true
                    onClicked: Qt.openUrlExternally("https://forum.screen-play.app/")
                    icon {
                        source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_open_in_new_black.svg"
                        width: 20
                        height: 20
                    }
                }
            }
        }

        FolderDialog {
            id: storagePathFolderDialog
            onAccepted: App.settings.setLocalStoragePath(storagePathFolderDialog.selectedFolder)
        }
    }

    SPCore.RainbowGradient {
        id: rainbowGradient
        visible: false
        running: noInstalledContentView.enabled
        anchors {
            topMargin: parent.height * .666
            top: parent.top
            right: parent.right
            bottom: parent.bottom
            left: parent.left
        }
    }
    MultiEffect {
        id: rainbowEffect
        source: rainbowGradient
        anchors.fill: rainbowGradient

        // Mask effect
        maskSpreadAtMax: .5
        maskSpreadAtMin: 1
        maskThresholdMax: 1
        maskThresholdMin: .5
        maskEnabled: true
        maskSource: Image {
            id: maskImage
            source: "qrc:/qt/qml/ScreenPlay/assets/images/first_startup_mask.png"
            width: rainbowGradient.width
            height: rainbowGradient.height
            fillMode: Image.Stretch
        }
        NumberAnimation {
            id: breathingAnimation
            running: noInstalledContentView.enabled
            from: 0
            to: Math.PI * 2
            duration: 3000
            loops: Animation.Infinite
        }
        opacity: noInstalledContentView.enabled ? 1 : 0
        Behavior on opacity {
            NumberAnimation {
                duration: 300
            }
        }
    }
    Pane {
        id: noInstalledContentView
        anchors.centerIn: parent
        visible: App.installedListModel.count === 0 && invalidStoragePathView.isValid && root.installedLoadingFinished
        enabled: visible
        padding: 40
        background: Rectangle {
            color: Material.backgroundColor

            SPCore.RainbowGradient {
                id: inlineRainbowGradient
                visible: noInstalledContentView.visible
                running: visible
                anchors.fill: parent
                radius: 4
                clip: true
            }

            Rectangle {
                radius: 4
                color: Material.backgroundColor
                anchors.fill: parent
                anchors.margins: 3
            }
        }

        contentItem: RowLayout {
            anchors.centerIn: parent
            width: parent.width
            spacing: 50
            ColumnLayout {
                spacing: 20

                Label {
                    text: qsTr("Lets get started")
                    color: Material.accentColor
                    Layout.fillWidth: true
                    Layout.bottomMargin: 8
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 26
                    wrapMode: Text.WordWrap
                }

                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    color: Material.primaryTextColor
                    text: App.globalVariables.isStandaloneVersion() ? qsTr("Your content library is empty at:") : qsTr("No Steam Workshop items installed at:")
                    wrapMode: Text.WordWrap
                }
                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: -5
                    horizontalAlignment: Text.AlignHCenter
                    color: Material.secondaryTextColor
                    text: App.util.toLocal(App.globalVariables.localStoragePath)
                    wrapMode: Text.WordWrap
                }

                Label {
                    Layout.fillWidth: true
                    Layout.topMargin: 20
                    color: Material.secondaryTextColor
                    text: {
                        if (App.globalVariables.isStandaloneVersion()) {
                            qsTr("To get started:\n• Click the '+' button to add content\n• Import your existing wallpapers\n• Download community wallpapers\n• Create your own wallpaper")
                        } else {
                            qsTr("To get started:\n• Visit the Steam Workshop\n• Subscribe to wallpapers you like\n• Wait for Steam to download them\n• Create and share your own wallpapers")
                        }
                    }
                    wrapMode: Text.WordWrap
                    lineHeight: 1.2
                }

                RowLayout {
                    Layout.topMargin: 20
                    Layout.fillWidth: true

                    Button {
                        text: App.globalVariables.isStandaloneVersion() ? qsTr("Add Content") : qsTr("Open Workshop")
                        onClicked: {
                            if (App.globalVariables.isStandaloneVersion()) {
                                App.uiAppStateSignals.setNavigation("Create")
                            } else {
                                App.uiAppStateSignals.setNavigation("Workshop")
                            }
                        }

                        icon {
                            source: App.globalVariables.isStandaloneVersion() ? "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_plus.svg" : "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_steam.svg"
                            width: 20
                            height: 20
                        }
                    }
                    Button {
                        text: qsTr("Open Install Folder Path")
                        onClicked: App.util.openFolderInExplorer(App.globalVariables.localStoragePath.toString())
                        icon {
                            source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_folder_open.svg"
                            width: 20
                            height: 20
                        }
                    }
                }
            }
            Item {
                Layout.preferredWidth: ship.width
                Layout.preferredHeight: ship.height + 20  // Added extra space for the animation
                Image {
                    id: ship
                    source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"

                    SequentialAnimation {
                        running: true
                        loops: Animation.Infinite

                        NumberAnimation {
                            target: ship
                            property: "y"
                            from: 0
                            to: 10
                            duration: 1500
                            easing.type: Easing.InOutQuad
                        }
                        NumberAnimation {
                            target: ship
                            property: "y"
                            from: 10
                            to: 0
                            duration: 1500
                            easing.type: Easing.InOutQuad
                        }
                    }
                }
            }
        }
    }

    Popup {
        id: dropPopup
        anchors.centerIn: Overlay.overlay
        width: root.width * .95
        height: root.height * .95
        dim: true
        modal: true
        onOpened: fileDropAnimation.state = "fileDrop"
        onClosed: {
            fileDropAnimation.state = ""
            dropArea.enabled = true
        }

        SPCore.FileDropAnimation {
            id: fileDropAnimation
            anchors.centerIn: parent
        }
    }
    InstalledNavigation {
        id: navWrapper
        objectName: "installedNavigation"
        installedDrawer: installedDrawer
        onSearchTypeSelected: function (searchType) {
            if (searchType === App.installedListFilter.searchType && !App.installedListFilter.favoritesOnly)
                return
            categorySwitchAnimation.searchType = searchType
            categorySwitchAnimation.favorites = false
            if (!categorySwitchAnimation.running)
                categorySwitchAnimation.start()
        }
        onFavoritesSelected: {
            if (App.installedListFilter.favoritesOnly)
                return
            categorySwitchAnimation.favorites = true
            if (!categorySwitchAnimation.running)
                categorySwitchAnimation.start()
        }

        anchors {
            top: parent.top
            right: parent.right
            left: parent.left
        }
    }
}
