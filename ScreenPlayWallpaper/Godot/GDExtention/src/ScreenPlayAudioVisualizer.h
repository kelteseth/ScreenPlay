// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include "godot_cpp/classes/node.hpp"
#include "godot_cpp/variant/packed_float32_array.hpp"

#include "ScreenPlaySysInfo/spectrumanalyzer.h"

/// @brief Exposes the system audio spectrum to Godot wallpapers.
///
/// All of the work - loopback capture, FFT, log-spaced banding, attack/decay
/// smoothing and beat detection - happens in ScreenPlaySysInfo::SpectrumAnalyzer,
/// the same Qt-free library the QML AudioVisualizer uses. This node only turns
/// its output into Godot types once per frame, so Godot and QML wallpapers react
/// to audio identically.
///
/// Usage from GDScript:
/// @code
///     var audio = ScreenPlayAudioVisualizer.new()
///     add_child(audio)
///     audio.band_count = 64
///     audio.running = true
///     audio.beat.connect(func(): flash())
///     # then per frame: audio.bands[i], audio.bass, audio.level, ...
/// @endcode
class ScreenPlayAudioVisualizer : public godot::Node {
    GDCLASS(ScreenPlayAudioVisualizer, Node)

public:
    ScreenPlayAudioVisualizer();
    ~ScreenPlayAudioVisualizer() override;

    void _process(double delta) override;

    void set_running(bool running);
    bool get_running() const { return m_running; }

    /// @brief False when no loopback backend is available (unsupported OS,
    /// missing permission, or no output device). Bands then stay at zero.
    bool get_available() const { return m_available; }

    void set_band_count(int bandCount);
    int get_band_count() const;

    void set_gain(float gain);
    float get_gain() const;

    void set_smoothing(float smoothing);
    float get_smoothing() const;

    godot::PackedFloat32Array get_bands() const { return m_bands; }
    float get_level() const { return m_level; }
    float get_peak() const { return m_peak; }
    float get_bass() const { return m_bass; }
    float get_mid() const { return m_mid; }
    float get_treble() const { return m_treble; }
    int get_sample_rate() const;

protected:
    static void _bind_methods();

private:
    ScreenPlaySysInfo::SpectrumAnalyzer m_analyzer;
    godot::PackedFloat32Array m_bands;

    bool m_running = false;
    bool m_available = false;
    float m_level = 0.0f;
    float m_peak = 0.0f;
    float m_bass = 0.0f;
    float m_mid = 0.0f;
    float m_treble = 0.0f;
};
