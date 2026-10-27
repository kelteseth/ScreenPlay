// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Slider {
    id: root

    // Emitted once the handle rests, not on every step while dragging.
    signal edited(real value)

    snapMode: Slider.SnapAlways
    Layout.fillWidth: true
    onMoved: saveTimer.restart()

    Timer {
        id: saveTimer
        interval: 100
        onTriggered: root.edited(Number(root.value.toFixed(2)))
    }
}
