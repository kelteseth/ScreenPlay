// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
import QtQuick

SequentialAnimation {
    id: root

    property Flickable flickable
    property real overshoot: 24
    property real to
    property real overshootTo

    function scrollTo(target: Item, mode: int) {
        stop()
        const from = flickable.contentY
        flickable.positionViewAtChild(target, mode)
        to = flickable.contentY
        flickable.contentY = from
        const distance = to - from
        if (Math.abs(distance) < 1)
            return
        // Easing.OutBack overshoots by a share of the distance, far too much on
        // long jumps, so overshoot by a fixed amount instead.
        overshootTo = to + Math.sign(distance) * Math.min(overshoot, Math.abs(distance) / 4)
        start()
    }

    NumberAnimation {
        target: root.flickable
        property: "contentY"
        to: root.overshootTo
        duration: 450
        easing.type: Easing.OutCubic
    }

    NumberAnimation {
        target: root.flickable
        property: "contentY"
        to: root.to
        duration: 250
        easing.type: Easing.InOutQuad
    }
}
