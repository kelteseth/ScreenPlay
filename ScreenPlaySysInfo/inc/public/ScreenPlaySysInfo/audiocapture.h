// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <memory>
#include <vector>

namespace ScreenPlaySysInfo {

// Captures the system audio output (loopback) and hands back mono float
// samples in the range [-1, 1]. The platform specific backend is hidden behind
// the Impl pointer so the QML-facing AudioVisualizer stays portable. On
// Windows this is a WASAPI loopback client, on macOS a Core Audio process tap
// and on Linux a PipeWire capture stream; on other platforms it is a silent
// stub until a native backend is added.
class AudioCapture {
public:
    AudioCapture();
    ~AudioCapture();
    AudioCapture(const AudioCapture&) = delete;
    AudioCapture& operator=(const AudioCapture&) = delete;

    // Opens the default render endpoint for loopback capture. Safe to call
    // again after stop(). Returns false if no backend is available.
    bool start();
    void stop();
    bool isRunning() const;

    // Appends all currently buffered mono samples to `out` and returns how many
    // were added. Non-blocking; call it from a timer at the desired frame rate.
    int read(std::vector<float>& out);

    // The endpoint sample rate in Hz (0 until start() succeeds).
    int sampleRate() const;

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace ScreenPlaySysInfo
