// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlayAudioVisualizer.h"

#include "godot_cpp/classes/engine.hpp"
#include "godot_cpp/core/class_db.hpp"
#include "godot_cpp/variant/utility_functions.hpp"

#include "ScreenPlaySysInfo/audiolog.h"

#include <mutex>

using namespace godot;

ScreenPlayAudioVisualizer::ScreenPlayAudioVisualizer()
{
    // The analyzer library is Qt-free and cannot log on its own, so route its
    // diagnostics into the Godot console, once for every instance.
    static std::once_flag logHandlerOnce;
    std::call_once(logHandlerOnce, [] {
        ScreenPlaySysInfo::setLogHandler([](ScreenPlaySysInfo::LogLevel level, const std::string& message) {
            const String text = String("ScreenPlayAudio: ") + String(message.c_str());
            if (level == ScreenPlaySysInfo::LogLevel::Warning)
                UtilityFunctions::push_warning(text);
            else
                UtilityFunctions::print(text);
        });
    });

    m_bands.resize(m_analyzer.bandCount());
}

ScreenPlayAudioVisualizer::~ScreenPlayAudioVisualizer()
{
    m_analyzer.stop();
}

void ScreenPlayAudioVisualizer::set_running(bool running)
{
    if (m_running == running)
        return;

    m_running = running;
    // The node is instantiated in the editor too; opening a scene saved with
    // running = true must not start capturing (or prompt for audio access).
    if (Engine::get_singleton()->is_editor_hint())
        return;
    if (running) {
        m_available = m_analyzer.start();
        if (!m_available)
            UtilityFunctions::push_warning("ScreenPlayAudioVisualizer: system audio capture unavailable, retrying");
    } else {
        m_analyzer.stop();
    }
}

void ScreenPlayAudioVisualizer::set_band_count(int bandCount)
{
    m_analyzer.setBandCount(bandCount);
    m_bands.resize(m_analyzer.bandCount());
}

int ScreenPlayAudioVisualizer::get_band_count() const
{
    return m_analyzer.bandCount();
}

void ScreenPlayAudioVisualizer::set_gain(float gain)
{
    m_analyzer.setGain(gain);
}

float ScreenPlayAudioVisualizer::get_gain() const
{
    return m_analyzer.gain();
}

void ScreenPlayAudioVisualizer::set_smoothing(float smoothing)
{
    m_analyzer.setSmoothing(smoothing);
}

float ScreenPlayAudioVisualizer::get_smoothing() const
{
    return m_analyzer.smoothing();
}

int ScreenPlayAudioVisualizer::get_sample_rate() const
{
    return m_analyzer.sampleRate();
}

void ScreenPlayAudioVisualizer::_process(double)
{
    if (Engine::get_singleton()->is_editor_hint() || !m_running)
        return;

    const bool beat = m_analyzer.update();
    m_available = m_analyzer.isRunning();

    const std::vector<float>& bands = m_analyzer.bands();
    if (int(bands.size()) != m_bands.size())
        m_bands.resize(int(bands.size()));
    for (int i = 0; i < m_bands.size(); ++i)
        m_bands.set(i, bands[size_t(i)]);

    m_level = m_analyzer.level();
    m_peak = m_analyzer.peak();
    m_bass = m_analyzer.bass();
    m_mid = m_analyzer.mid();
    m_treble = m_analyzer.treble();

    if (beat)
        emit_signal("beat");
}

void ScreenPlayAudioVisualizer::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("set_running", "running"), &ScreenPlayAudioVisualizer::set_running);
    ClassDB::bind_method(D_METHOD("get_running"), &ScreenPlayAudioVisualizer::get_running);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "running"), "set_running", "get_running");

    ClassDB::bind_method(D_METHOD("get_available"), &ScreenPlayAudioVisualizer::get_available);
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "available", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_available");

    ClassDB::bind_method(D_METHOD("set_band_count", "band_count"), &ScreenPlayAudioVisualizer::set_band_count);
    ClassDB::bind_method(D_METHOD("get_band_count"), &ScreenPlayAudioVisualizer::get_band_count);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "band_count", PROPERTY_HINT_RANGE, "2,512,1"), "set_band_count", "get_band_count");

    ClassDB::bind_method(D_METHOD("set_gain", "gain"), &ScreenPlayAudioVisualizer::set_gain);
    ClassDB::bind_method(D_METHOD("get_gain"), &ScreenPlayAudioVisualizer::get_gain);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "gain", PROPERTY_HINT_RANGE, "0.0,100.0,0.1"), "set_gain", "get_gain");

    ClassDB::bind_method(D_METHOD("set_smoothing", "smoothing"), &ScreenPlayAudioVisualizer::set_smoothing);
    ClassDB::bind_method(D_METHOD("get_smoothing"), &ScreenPlayAudioVisualizer::get_smoothing);
    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "smoothing", PROPERTY_HINT_RANGE, "0.0,0.99,0.01"), "set_smoothing", "get_smoothing");

    ClassDB::bind_method(D_METHOD("get_bands"), &ScreenPlayAudioVisualizer::get_bands);
    ADD_PROPERTY(PropertyInfo(Variant::PACKED_FLOAT32_ARRAY, "bands", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_bands");

    ClassDB::bind_method(D_METHOD("get_level"), &ScreenPlayAudioVisualizer::get_level);
    ClassDB::bind_method(D_METHOD("get_peak"), &ScreenPlayAudioVisualizer::get_peak);
    ClassDB::bind_method(D_METHOD("get_bass"), &ScreenPlayAudioVisualizer::get_bass);
    ClassDB::bind_method(D_METHOD("get_mid"), &ScreenPlayAudioVisualizer::get_mid);
    ClassDB::bind_method(D_METHOD("get_treble"), &ScreenPlayAudioVisualizer::get_treble);
    ClassDB::bind_method(D_METHOD("get_sample_rate"), &ScreenPlayAudioVisualizer::get_sample_rate);

    ADD_SIGNAL(MethodInfo("beat"));
}
