// SPDX-License-Identifier: BSD-3-Clause
import QtQuick
import QtMultimedia

// Kept out of main.qml and loaded on the first alert, so the media backend
// only starts in a widget process that actually plays a sound.
Item {
    function play() {
        if (effect.status === SoundEffect.Ready)
            effect.play()
    }

    SoundEffect {
        id: effect
        objectName: "twitchAlertSoundEffect"
        source: Qt.resolvedUrl("alert.wav")
        volume: 0.6
        // The first alert loads this file, so it has to play once the
        // sound is ready.
        onStatusChanged: {
            if (status === SoundEffect.Ready)
                effect.play()
            else if (status === SoundEffect.Error)
                console.warn("Twitch alert sound failed to load:", source)
        }
    }
}
