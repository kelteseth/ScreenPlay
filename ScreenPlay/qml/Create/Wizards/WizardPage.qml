import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtQuick.Window
import ScreenPlay
import ScreenPlayCore

FocusScope {
    id: root

    property Component sourceComponent
    property alias savePopup: savePopup
    property bool ready: false
    property bool showSaveButton: true

    // Signals for the Sidebar
    signal wizardStarted
    signal wizardExited
    // Show error/success popup
    signal wizardFinished(bool success, string message)
    signal saveClicked
    signal saveFinished
    signal cancelClicked

    Flickable {
        id: scrollView
        contentWidth: width
        contentHeight: loader.height
        clip: true
        boundsBehavior: Flickable.StopAtBounds

        // Show the scrollbar persistently while the content overflows, instead of
        // the Material default that only fades in during an active scroll - the
        // wizard content is taller than the fixed dialog, so it is easy to miss.
        // A Flickable + ScrollBar is used (not ScrollView) because ScrollView does
        // not reliably honour a custom scrollbar's AlwaysOn policy here.
        ScrollBar.vertical: ScrollBar {
            id: verticalScrollBar
            snapMode: ScrollBar.SnapOnRelease
            policy: scrollView.contentHeight > scrollView.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
        }

        anchors {
            margins: 20
            top: parent.top
            right: parent.right
            bottom: footer.top
            left: parent.left
        }

        Loader {
            id: loader

            // Leave a gutter for the scrollbar so it never overlaps the content.
            width: parent.width - (verticalScrollBar.visible ? verticalScrollBar.width + 8 : 0)
            Component.onCompleted: height = item.childrenRect.height
            clip: true
            sourceComponent: root.sourceComponent

            anchors {
                top: parent.top
                left: parent.left
            }
        }
    }

    RowLayout {
        id: footer

        anchors {
            right: parent.right
            bottom: parent.bottom
            left: parent.left
            margins: 20
        }

        Item {
            Layout.fillWidth: true
        }

        Button {
            id: btnSave
            objectName: "btnSave"
            text: qsTr("Save")
            enabled: root.ready
            visible: root.showSaveButton
            Material.background: Material.accent
            Material.foreground: "white"
            Layout.alignment: Qt.AlignRight
            font.family: App.settings.font
            onClicked: {
                btnSave.enabled = false
                root.saveClicked()
                savePopup.open()
                loader.item.create()
            }
        }
    }

    Connections {
        target: root
        function onWizardFinished(success, message) {
            if (success) {
                timerSave.start()
                return
            }
            savePopup.title = message
            savePopup.standardButtons = Dialog.Ok
        }
    }

    Dialog {
        id: savePopup

        modal: true
        focus: true
        width: 250
        height: 200
        anchors.centerIn: Overlay.overlay
        onAccepted: {
            savePopup.close()
            root.wizardExited()
        }
        title: qsTr("Saving...")

        BusyIndicator {
            anchors.centerIn: parent
            running: true
        }
        Timer {
            id: timerSave
            interval: 200 + Math.random() * 500
            onTriggered: {
                savePopup.close()
                root.wizardExited()
            }
        }
    }
}
