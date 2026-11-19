// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import ScreenPlay
import ScreenPlayCore as SPCore

AbstractButton {
    id: root

    required property string featureName
    readonly property color surfaceColor: SPCore.Colors.proSurface(Material.theme === Material.Dark)

    function platformIcon(name: string, width: int): string {
        return `<img src="qrc:/qt/qml/ScreenPlay/assets/icons/brand_${name}.svg" width="${width}" height="14" align="middle">`
    }

    implicitWidth: implicitContentWidth + leftPadding + rightPadding
    implicitHeight: 26
    leftPadding: 6
    rightPadding: 10
    visible: App.globalVariables.isProFreeDuringBeta()
    hoverEnabled: true
    text: qsTr("Pro")
    scale: pressed ? 0.97 : 1
    Accessible.name: qsTr("Free during the beta")
    ToolTip.visible: hovered
    ToolTip.delay: 400
    ToolTip.text: Accessible.name
    onClicked: betaPopup.open()

    Behavior on scale {
        NumberAnimation {
            duration: 120
            easing.type: Easing.OutCubic
        }
    }

    background: Item {
        SPCore.RainbowGradient {
            anchors.fill: parent
            radius: height / 2
            running: root.hovered
            opacity: root.hovered ? 1 : 0.7

            Behavior on opacity {
                NumberAnimation {
                    duration: 200
                }
            }
        }

        Rectangle {
            anchors {
                fill: parent
                margins: 1.5
            }
            radius: height / 2
            color: root.surfaceColor
        }
    }

    contentItem: RowLayout {
        spacing: 4

        Image {
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
            source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"
            sourceSize: Qt.size(36, 36)
            fillMode: Image.PreserveAspectFit
            rotation: root.hovered ? -12 : 0

            Behavior on rotation {
                NumberAnimation {
                    duration: 250
                    easing.type: Easing.OutBack
                }
            }
        }

        Label {
            text: root.text
            font.pointSize: 10
            font.weight: Font.DemiBold
            color: Material.foreground
        }
    }

    Popup {
        id: betaPopup
        anchors.centerIn: Overlay.overlay
        width: 400
        padding: 32
        modal: true
        focus: true

        enter: Transition {
            ParallelAnimation {
                NumberAnimation {
                    property: "opacity"
                    from: 0
                    to: 1
                    duration: 200
                    easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    property: "scale"
                    from: 0.94
                    to: 1
                    duration: 300
                    easing.type: Easing.OutBack
                }
            }
        }
        exit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: 120
            }
        }

        Overlay.modal: Rectangle {
            color: Qt.alpha("black", 0.6)
        }

        background: Item {
            SPCore.RainbowGradient {
                anchors.fill: parent
                radius: 18
                running: betaPopup.visible
            }

            Rectangle {
                anchors {
                    fill: parent
                    margins: 1.5
                }
                radius: 16.5
                color: root.surfaceColor
            }
        }

        contentItem: ColumnLayout {
            spacing: 0

            Image {
                Layout.preferredWidth: 64
                Layout.preferredHeight: 64
                Layout.alignment: Qt.AlignHCenter
                source: "qrc:/qt/qml/ScreenPlay/assets/images/rocket_3d.png"
                sourceSize: Qt.size(128, 128)
                fillMode: Image.PreserveAspectFit
            }

            Label {
                Layout.fillWidth: true
                Layout.topMargin: 16
                text: qsTr("Free during the beta")
                color: Material.primaryTextColor
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 22
                font.weight: Font.Bold
                wrapMode: Text.WordWrap
            }

            Label {
                objectName: root.objectName + "Text"
                Layout.fillWidth: true
                Layout.topMargin: 10
                text: qsTr("%1 is free for everyone until the 1.0 release, and <b>will always be free on %2 Linux</b>. After that, %3 Windows and %4 macOS need ScreenPlay Pro, or <b>you can keep using it for free by compiling ScreenPlay yourself</b>.").arg(root.featureName).arg(root.platformIcon("linux", 12)).arg(root.platformIcon("windows", 12)).arg(root.platformIcon("apple", 11))
                textFormat: Text.StyledText
                color: Material.secondaryTextColor
                horizontalAlignment: Text.AlignHCenter
                lineHeight: 1.25
                font.pixelSize: 14
                wrapMode: Text.WordWrap
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                Layout.topMargin: 20
                spacing: 8

                Button {
                    flat: true
                    text: qsTr("Build it yourself")
                    onClicked: Qt.openUrlExternally("https://kelteseth.gitlab.io/ScreenPlayDocs/building-screenplay/")
                }
                Button {
                    objectName: root.objectName + "Close"
                    highlighted: true
                    text: qsTr("Got it")
                    onClicked: betaPopup.close()
                }
            }
        }
    }
}
