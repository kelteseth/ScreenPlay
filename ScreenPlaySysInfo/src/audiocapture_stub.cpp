// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/audiocapture.h"

// Portable fallback backend. It keeps the AudioVisualizer fully functional at
// the QML level (all bands simply stay silent) on platforms without a native
// loopback implementation yet. A PipeWire/PulseAudio monitor backend can drop
// in here later behind the same interface.
namespace ScreenPlaySysInfo {

struct AudioCapture::Impl { };

AudioCapture::AudioCapture()
    : d(nullptr)
{
}

AudioCapture::~AudioCapture() = default;

bool AudioCapture::start()
{
    return false;
}

void AudioCapture::stop()
{
}

bool AudioCapture::isRunning() const
{
    return false;
}

int AudioCapture::read(std::vector<float>&)
{
    return 0;
}

int AudioCapture::sampleRate() const
{
    return 0;
}

} // namespace ScreenPlaySysInfo
