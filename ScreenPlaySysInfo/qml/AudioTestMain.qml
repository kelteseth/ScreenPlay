// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import ScreenPlaySysInfo

// Minimal harness for eyeballing the AudioVisualizer output during development.
Item {
    id: root
    implicitWidth: 800
    implicitHeight: 300

    AudioVisualizer {
        id: audio
        running: true
        bandCount: 48
    }

    Row {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 2
        Repeater {
            model: audio.bands
            delegate: Rectangle {
                required property real modelData
                width: (root.width - 16) / audio.bandCount - 2
                height: Math.max(2, modelData * root.height)
                anchors.bottom: parent.bottom
                color: "#ff8800"
            }
        }
    }
}
