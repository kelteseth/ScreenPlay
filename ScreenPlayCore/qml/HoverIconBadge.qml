// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material

/*!
    \qmltype HoverIconBadge
    \brief A white icon with a label, on a dark background. Used for the small
           indicators on Installed cards, which show their label on hover.
*/
Item {
    id: root

    required property url iconSource
    required property string label
    // Off: a faint icon without background, as on an Installed card that is not hovered.
    property bool highlighted: true
    // Shows only the icon until the badge itself is hovered.
    property bool labelOnHover: false
    property int iconSize: 12
    property color backgroundColor: Qt.rgba(0, 0, 0, 0.5)
    readonly property bool labelShown: !root.labelOnHover || badgeHover.hovered

    implicitWidth: badgeRow.implicitWidth + 8
    implicitHeight: root.iconSize + 8

    Rectangle {
        objectName: root.objectName + "Background"
        anchors.fill: parent
        radius: 3
        color: root.backgroundColor
        opacity: root.highlighted ? 1 : 0

        Behavior on opacity {
            OpacityAnimator {
                duration: 300
                easing.type: Easing.OutQuart
            }
        }
    }

    Row {
        id: badgeRow
        anchors.centerIn: parent
        spacing: 5

        ColorImage {
            objectName: root.objectName + "Icon"
            anchors.verticalCenter: parent.verticalCenter
            width: root.iconSize
            height: root.iconSize
            color: "white"
            opacity: root.highlighted ? 1 : 0.25
            fillMode: Image.PreserveAspectFit
            source: root.iconSource
            sourceSize: Qt.size(root.iconSize, root.iconSize)

            Behavior on opacity {
                NumberAnimation {
                    duration: 300
                    easing.type: Easing.OutQuart
                }
            }
        }

        Label {
            visible: root.labelShown
            anchors.verticalCenter: parent.verticalCenter
            text: root.label
            color: "white"
            font.pointSize: 8
            rightPadding: 4
        }
    }

    HoverHandler {
        id: badgeHover
    }
}
