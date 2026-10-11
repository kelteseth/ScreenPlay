// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include "ScreenPlaySysInfo/audiocapture.h"
#include "ScreenPlaySysInfo/fft.h"

#include <chrono>
#include <memory>
#include <optional>
#include <vector>

namespace ScreenPlaySysInfo {

// Turns the captured system audio into a normalized spectrum: log-spaced bands
// with attack/decay smoothing, plus the bass/mid/treble/level/peak summary and
// a bass-onset beat flag.
//
// Deliberately Qt-free so both hosts share one implementation: the QML
// AudioVisualizer wraps it in properties and signals, the Godot node wraps it in
// a PackedFloat32Array and a signal. Neither owns any DSP of its own.
class SpectrumAnalyzer {
public:
    SpectrumAnalyzer();
    ~SpectrumAnalyzer();
    SpectrumAnalyzer(const SpectrumAnalyzer&) = delete;
    SpectrumAnalyzer& operator=(const SpectrumAnalyzer&) = delete;

    // Opens the loopback capture. Returns false when it could not start yet,
    // which callers surface as "available == false" rather than an error;
    // update() keeps retrying until stop().
    bool start();
    void stop();
    bool isRunning() const { return m_capture.isRunning(); }

    void setBandCount(int bandCount);
    int bandCount() const { return m_bandCount; }
    void setGain(float gain);
    float gain() const { return m_gain; }
    void setSmoothing(float smoothing);
    float smoothing() const { return m_smoothing; }

    // Drains the capture buffer, runs the FFT and refreshes every value below.
    // Returns true when this update detected a bass onset (a "beat").
    bool update();

    const std::vector<float>& bands() const { return m_bands; }
    float level() const { return m_level; }
    float peak() const { return m_peak; }
    float bass() const { return m_bass; }
    float mid() const { return m_mid; }
    float treble() const { return m_treble; }
    int sampleRate() const { return m_capture.sampleRate(); }

    static constexpr int kFftSize = 2048;

private:
    using Clock = std::chrono::steady_clock;

    void resetBands();
    bool computeBands(int sampleRate, float dt);

    AudioCapture m_capture;
    // True between start() and stop(). A backend that failed to start, or
    // dropped out on its own (device switch whose reopen failed), is retried
    // while set.
    bool m_wantRunning = false;
    Clock::time_point m_lastRetry;
    Clock::duration m_retryInterval { };
    std::optional<Clock::time_point> m_lastUpdate;
    float m_silentFor = 0.0f;
    FFT m_fft { kFftSize };

    int m_bandCount = 32;
    float m_gain = 1.0f;
    float m_smoothing = 0.65f;

    std::vector<float> m_ring; // last kFftSize mono samples
    std::vector<float> m_scratch; // reused capture drain buffer
    std::vector<float> m_magnitude;

    std::vector<float> m_bands;
    float m_level = 0.0f;
    float m_peak = 0.0f;
    float m_bass = 0.0f;
    float m_mid = 0.0f;
    float m_treble = 0.0f;

    // Simple energy-based beat detection over the bass region.
    float m_bassAvg = 0.0f;
    float m_beatCooldown = 0.0f; // seconds
};

} // namespace ScreenPlaySysInfo
