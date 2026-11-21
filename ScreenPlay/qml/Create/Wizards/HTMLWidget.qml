import QtQuick
import QtQuick.Controls.Material
import QtQuick.Controls
import QtQuick.Layouts
import ScreenPlay

import ScreenPlayCore as SPCore

WizardPage {
    id: root

    sourceComponent: ColumnLayout {
        function create() {
            App.wizards.createHTMLWidget(tfTitle.text, cbLicense.name, cbLicense.licenseFile, tfCreatedBy.text, previewSelector.imageSource, tagSelector.getTags()).then(result => {
                wizardFinished(result.success, result.message)
            })
        }

        SPCore.Headline {
            id: txtHeadline

            text: qsTr("Create a HTML widget")
            Layout.fillWidth: true
        }

        Item {
            Layout.preferredHeight: 20
            Layout.fillWidth: true
        }

        RowLayout {
            spacing: 20
            Layout.fillHeight: true
            Layout.fillWidth: true

            ColumnLayout {
                // Cap the preview so the wizard fits the dialog without scrolling.
                Layout.preferredHeight: Math.min(root.width * 0.5, root.height * 0.6)
                Layout.preferredWidth: root.width * 0.5
                spacing: 20

                Rectangle {
                    id: leftWrapper

                    color: SPCore.Colors.previewBackground
                    radius: 3
                    Layout.fillHeight: true
                    Layout.fillWidth: true

                    Image {
                        id: imgPreview

                        source: "qrc:/qt/qml/ScreenPlay/assets/wizards/example_html.png"
                        anchors.fill: parent
                        fillMode: Image.PreserveAspectCrop
                    }
                }

                SPCore.ImageSelector {
                    id: previewSelector

                    Layout.fillWidth: true
                }
            }

            ColumnLayout {
                id: rightWrapper

                spacing: 20
                Layout.fillHeight: true
                Layout.preferredWidth: root.width * 0.5
                Layout.alignment: Qt.AlignTop

                SPCore.HeadlineSection {
                    text: qsTr("General")
                }

                SPCore.TextField {
                    id: tfTitle

                    Layout.fillWidth: true
                    required: true
                    placeholderText: qsTr("Widget name")
                    onTextChanged: root.ready = text.length >= 1
                }

                SPCore.TextField {
                    id: tfCreatedBy

                    Layout.fillWidth: true
                    placeholderText: qsTr("Created by")
                }

                SPCore.LicenseSelector {
                    id: cbLicense
                }

                SPCore.HeadlineSection {
                    text: qsTr("Tags")
                }

                SPCore.TagSelector {
                    id: tagSelector

                    Layout.fillWidth: true
                }
            }
        }
    }
}
