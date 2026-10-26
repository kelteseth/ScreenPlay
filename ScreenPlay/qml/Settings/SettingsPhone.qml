// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayIntegrations

// Settings ▸ Phone: the microphone and speaker of the phone widget, and a
// quick way to hear that both work before the first call.
SettingsPage {
    id: root
    objectName: "settingsPhone"

    readonly property color okColor: Material.color(Material.Green, Material.theme === Material.Dark ? Material.Shade400 : Material.Shade600)

    // Stops the tests when the settings are left.
    onVisibleChanged: {
        if (!visible) {
            PhoneAudio.stopMicTest()
            PhoneAudio.stopEchoTest()
            PhoneAudio.stopChime()
        }
    }

    header: SettingsHeader {
        text: qsTr("Phone")
        image: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_call.svg"
    }

    component Headline: ColumnLayout {
        property alias title: titleText.text
        property alias description: descriptionText.text
        Layout.fillWidth: true
        spacing: 6

        Text {
            id: titleText
            color: Material.foreground
            font.family: App.settings.font
            font.pointSize: 12
        }
        Text {
            id: descriptionText
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Material.secondaryTextColor
            font.family: App.settings.font
            font.pointSize: 10
        }
    }

    // The microphone's level, rising at once and falling slowly.
    component LevelMeter: Rectangle {
        id: meter
        property real level: 0
        Layout.fillWidth: true
        Layout.preferredHeight: 8
        radius: height / 2
        color: Qt.alpha(Material.foreground, 0.1)

        Rectangle {
            width: parent.width * Math.min(1, Math.sqrt(meter.level))
            height: parent.height
            radius: parent.radius
            color: meter.level > 0.7 ? Material.color(Material.Amber) : root.okColor

            Behavior on width {
                NumberAnimation {
                    duration: 60
                }
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 20

        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: qsTr("The phone widget makes this computer an IP phone of your FRITZ!Box. Set the IP phone up on the FRITZ!Box account under Accounts, and pick a headset here.")
            color: Material.secondaryTextColor
            font.family: App.settings.font
            font.pointSize: 10
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 20

            Headline {
                title: qsTr("Microphone")
                description: qsTr("Speak to see the level move.")
            }
            ComboBox {
                id: inputBox
                objectName: "phoneInput"
                Layout.preferredWidth: 330
                font.family: App.settings.font
                model: PhoneAudio.inputs
                textRole: "name"
                valueRole: "id"
                currentIndex: Math.max(0, PhoneAudio.inputs.findIndex(device => device.id === PhoneAudio.inputId))
                onActivated: PhoneAudio.inputId = currentValue
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            LevelMeter {
                objectName: "phoneMicLevel"
                level: PhoneAudio.micLevel
            }
            Button {
                objectName: "phoneMicTest"
                Layout.preferredWidth: 190
                text: PhoneAudio.micTestRunning ? qsTr("Stop") : qsTr("Test microphone")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_mic.svg"
                font.family: App.settings.font
                highlighted: PhoneAudio.micTestRunning
                onClicked: PhoneAudio.micTestRunning ? PhoneAudio.stopMicTest() : PhoneAudio.startMicTest()
            }
        }

        SettingsHorizontalSeperator {
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 20

            Headline {
                title: qsTr("Speaker")
                description: qsTr("Calls and the ringtone play here.")
            }
            ComboBox {
                objectName: "phoneOutput"
                Layout.preferredWidth: 330
                font.family: App.settings.font
                model: PhoneAudio.outputs
                textRole: "name"
                valueRole: "id"
                currentIndex: Math.max(0, PhoneAudio.outputs.findIndex(device => device.id === PhoneAudio.outputId))
                onActivated: PhoneAudio.outputId = currentValue
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 14

            Item {
                Layout.fillWidth: true
            }
            Button {
                objectName: "phoneSpeakerTest"
                Layout.preferredWidth: 190
                text: PhoneAudio.chimePlaying ? qsTr("Playing…") : qsTr("Play a sound")
                icon.source: "qrc:/qt/qml/ScreenPlayCore/assets/icons/icon_volume_up.svg"
                font.family: App.settings.font
                highlighted: PhoneAudio.chimePlaying
                onClicked: PhoneAudio.chimePlaying ? PhoneAudio.stopChime() : PhoneAudio.playChime()
            }
        }

        SettingsHorizontalSeperator {
            Layout.fillWidth: true
        }

        // Both together: what the other side of a call would hear.
        RowLayout {
            Layout.fillWidth: true
            spacing: 20

            Headline {
                title: qsTr("Hear yourself")
                description: {
                    switch (PhoneAudio.echoTest) {
                    case PhoneAudio.EchoTest.Recording:
                        return qsTr("Recording… say something.")
                    case PhoneAudio.EchoTest.Playing:
                        return qsTr("Playing back what you said.")
                    }
                    return qsTr("Records %n seconds and plays them back on the speaker, as the other side of a call would hear you.", "", PhoneAudio.echoSeconds)
                }
            }
            Button {
                objectName: "phoneEchoTest"
                Layout.preferredWidth: 190
                text: PhoneAudio.echoTest === PhoneAudio.EchoTest.Idle ? qsTr("Start") : qsTr("Stop")
                font.family: App.settings.font
                highlighted: PhoneAudio.echoTest !== PhoneAudio.EchoTest.Idle
                onClicked: PhoneAudio.echoTest === PhoneAudio.EchoTest.Idle ? PhoneAudio.startEchoTest() : PhoneAudio.stopEchoTest()
            }
        }
        ProgressBar {
            objectName: "phoneEchoProgress"
            Layout.fillWidth: true
            visible: PhoneAudio.echoTest !== PhoneAudio.EchoTest.Idle
            indeterminate: PhoneAudio.echoTest === PhoneAudio.EchoTest.Playing
            from: 0
            to: 1
            value: 0

            NumberAnimation on value {
                running: PhoneAudio.echoTest === PhoneAudio.EchoTest.Recording
                from: 0
                to: 1
                duration: PhoneAudio.echoSeconds * 1000
            }
        }

        Text {
            objectName: "phoneAudioError"
            Layout.fillWidth: true
            visible: PhoneAudio.errorString !== ""
            wrapMode: Text.WordWrap
            text: PhoneAudio.errorString
            color: Material.color(Material.Red, Material.Shade300)
            font.family: App.settings.font
            font.pointSize: 10
        }
    }
}
