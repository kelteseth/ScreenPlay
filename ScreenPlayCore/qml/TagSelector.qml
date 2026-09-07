import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import ScreenPlay

Item {
    id: root

    function getTags() {
        var array = []
        for (var i = 0; i < listModel.count; i++) {
            array.push(listModel.get(i)._name)
        }
        return array
    }

    function setTags(tags) {
        listModel.clear()
        for (var i = 0; i < tags.length; i++) {
            listModel.append({
                "_name": tags[i]
            })
        }
    }

    height: 70
    implicitWidth: 200
    onStateChanged: {
        if (root.state === "add") {
            btnAdd.text = qsTr("Save")
            textField.focus = true
        } else {
            btnAdd.text = qsTr("Add tag")
        }
    }

    Rectangle {
        id: rectangle

        color: Material.theme === Material.Light ? Material.backgroundColor : Qt.darker(Material.backgroundColor)
        radius: 3
        clip: true

        anchors {
            fill: parent
            margins: 3
        }

        MaterialListView {
            id: tagListView

            orientation: ListView.Horizontal
            model: listModel
            spacing: 10
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            anchors {
                top: parent.top
                right: btnAdd.left
                bottom: parent.bottom
                left: parent.left
                margins: 10
            }

            delegate: Tag {
                id: delegate

                height: 34
                // Horizontal ListView places delegates at y=0; center them in the
                // taller band so they line up with the Add Tag / Cancel buttons.
                anchors.verticalCenter: parent.verticalCenter
                text: _name
                itemIndex: index

                Connections {
                    function onRemoveThis() {
                        listModel.remove(itemIndex)
                    }

                    target: delegate
                }
            }

            ScrollBar.horizontal: ScrollBar {
                policy: ScrollBar.AsNeeded
                height: 8
            }

            WheelHandler {
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                onWheel: event => {
                    const delta = event.angleDelta.y !== 0 ? event.angleDelta.y : event.angleDelta.x
                    const maxX = Math.max(0, tagListView.contentWidth - tagListView.width)
                    tagListView.contentX = Math.max(0, Math.min(maxX, tagListView.contentX - delta))
                }
            }
        }

        ListModel {
            id: listModel

            onCountChanged: getTags()
        }

        Rectangle {
            id: textFieldWrapper

            opacity: 0
            enabled: false
            radius: 3
            height: parent.height - 20
            width: 200
            color: Material.theme === Material.Light ? Qt.lighter(Material.background) : Material.background

            anchors {
                top: parent.top
                topMargin: -80
                right: btnCancel.left
                margins: 10
            }

            Gradient {
                GradientStop {
                    position: 0
                    color: "#00000000"
                }

                GradientStop {
                    position: 1
                    color: "#FF000000"
                }
            }

            TextField {
                id: textField

                font.family: App.settings.font
                color: Material.primaryTextColor
                onTextChanged: {
                    if (textField.length >= 10)
                        textField.text = textField.text
                }

                anchors {
                    fill: parent
                    rightMargin: 15
                    leftMargin: 15
                }
            }
        }

        Button {
            id: btnCancel

            text: qsTr("Cancel")
            opacity: 0
            height: parent.height - 20
            enabled: false
            Material.accent: Material.color(Material.Red)
            highlighted: true
            font.family: App.settings.font
            onClicked: {
                root.state = ""
                textField.clear()
            }

            anchors {
                right: btnAdd.left
                rightMargin: 10
                verticalCenter: parent.verticalCenter
            }
        }

        Button {
            id: btnAdd

            text: qsTr("Add Tag")
            height: parent.height - 20
            Material.accent: Material.color(Material.LightGreen)
            highlighted: true
            font.family: App.settings.font
            onClicked: {
                if (root.state === "add") {
                    listModel.append({
                        "_name": textField.text
                    })
                    textField.clear()
                    root.state = ""
                } else {
                    root.state = "add"
                }
            }

            anchors {
                right: parent.right
                rightMargin: 10
                verticalCenter: parent.verticalCenter
            }
        }
    }

    states: [
        State {
            name: "add"

            PropertyChanges {
                target: textFieldWrapper
                anchors.topMargin: 10
                opacity: 1
                enabled: true
            }

            PropertyChanges {
                target: btnCancel
                opacity: 1
                enabled: true
            }
        }
    ]
    transitions: [
        Transition {
            from: ""
            to: "add"
            reversible: true

            NumberAnimation {
                properties: "anchors.topMargin, opacity"
                duration: 200
                easing.type: Easing.OutQuart
            }
        }
    ]
}
