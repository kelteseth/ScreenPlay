// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/spectrumanalyzer.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ScreenPlaySysInfo {

namespace {
    // Log-spaced frequency range that maps well onto a bar visualizer.
    constexpr float kMinFreq = 30.0f;
    constexpr float kMaxFreq = 16000.0f;

    // Converts a raw magnitude into a perceptual 0..1 value. The audio spectrum
    // spans a huge dynamic range, so we compress it with a dB-like curve.
    float shapeMagnitude(float magnitude, float gain)
    {
        const float scaled = magnitude * gain * 0.05f;
        const float db = 20.0f * std::log10(scaled + 1e-6f);
        // Map roughly [-60 dB, 0 dB] onto [0, 1].
        const float v = (db + 60.0f) / 60.0f;
        return std::clamp(v, 0.0f, 1.0f);
    }
}

SpectrumAnalyzer::SpectrumAnalyzer()
{
    m_ring.assign(kFftSize, 0.0f);
    resetBands();
}

SpectrumAnalyzer::~SpectrumAnalyzer()
{
    m_capture.stop();
}

void SpectrumAnalyzer::resetBands()
{
    m_bands.assign(size_t(m_bandCount), 0.0f);
}

bool SpectrumAnalyzer::start()
{
    return m_capture.start();
}

void SpectrumAnalyzer::stop()
{
    m_capture.stop();
}

void SpectrumAnalyzer::setBandCount(int bandCount)
{
    bandCount = std::clamp(bandCount, 2, 512);
    if (m_bandCount == bandCount)
        return;
    m_bandCount = bandCount;
    resetBands();
}

void SpectrumAnalyzer::setGain(float gain)
{
    m_gain = std::clamp(gain, 0.0f, 100.0f);
}

void SpectrumAnalyzer::setSmoothing(float smoothing)
{
    m_smoothing = std::clamp(smoothing, 0.0f, 0.99f);
}

bool SpectrumAnalyzer::update()
{
    // Drain everything the endpoint has buffered and keep only the most recent
    // FFT window. Draining fully (instead of one packet) avoids latency drift.
    m_scratch.clear();
    m_capture.read(m_scratch);

    if (!m_scratch.empty()) {
        if (int(m_scratch.size()) >= kFftSize) {
            std::copy(m_scratch.end() - kFftSize, m_scratch.end(), m_ring.begin());
        } else {
            const int keep = kFftSize - int(m_scratch.size());
            std::memmove(m_ring.data(), m_ring.data() + m_scratch.size(), size_t(keep) * sizeof(float));
            std::copy(m_scratch.begin(), m_scratch.end(), m_ring.begin() + keep);
        }
    } else if (!m_capture.isRunning()) {
        return false; // nothing to do on the silent stub backend
    }

    m_fft.magnitudeSpectrum(m_ring.data(), m_magnitude);
    return computeBands(m_capture.sampleRate() > 0 ? m_capture.sampleRate() : 48000);
}

bool SpectrumAnalyzer::computeBands(int sampleRate)
{
    const int bins = int(m_magnitude.size());
    if (bins <= 0)
        return false;

    const float binHz = float(sampleRate) / float(kFftSize);
    const float decayUp = 1.0f; // rise immediately (attack)
    const float decayDown = m_smoothing; // fall slowly (release)

    float sumLevel = 0.0f;
    float maxVal = 0.0f;
    float bassAcc = 0.0f, midAcc = 0.0f, trebleAcc = 0.0f;
    int bassN = 0, midN = 0, trebleN = 0;

    for (int b = 0; b < m_bandCount; ++b) {
        const float f0 = kMinFreq * std::pow(kMaxFreq / kMinFreq, float(b) / float(m_bandCount));
        const float f1 = kMinFreq * std::pow(kMaxFreq / kMinFreq, float(b + 1) / float(m_bandCount));
        const int lo = int(f0 / binHz);
        const int hi = int(f1 / binHz);

        // At low frequencies a band is narrower than one FFT bin, so several
        // neighbouring bands would otherwise read the exact same bin and render
        // as one flat plateau. Interpolate at the band centre for those narrow
        // bands; for wide (high-frequency) bands, take the peak across the bins
        // they cover so transients are not missed.
        float mag;
        if (hi > lo + 1) {
            const int a = std::clamp(lo, 1, bins - 1);
            const int c = std::clamp(hi, a + 1, bins);
            float peakMag = 0.0f;
            for (int i = a; i < c; ++i)
                peakMag = std::max(peakMag, m_magnitude[i]);
            mag = peakMag;
        } else {
            const float centre = std::sqrt(f0 * f1);
            const float pos = centre / binHz;
            const int i0 = std::clamp(int(pos), 1, bins - 2);
            const float frac = std::clamp(pos - float(i0), 0.0f, 1.0f);
            mag = m_magnitude[i0] * (1.0f - frac) + m_magnitude[i0 + 1] * frac;
        }

        const float target = shapeMagnitude(mag, m_gain);

        // Attack fast, release slow so bars feel snappy but do not flicker.
        float current = m_bands[b];
        current = target > current ? (current + (target - current) * decayUp)
                                   : (current * decayDown + target * (1.0f - decayDown));
        m_bands[b] = current;

        sumLevel += current;
        maxVal = std::max(maxVal, current);

        const float centre = (f0 + f1) * 0.5f;
        if (centre < 250.0f) {
            bassAcc += current;
            ++bassN;
        } else if (centre < 2000.0f) {
            midAcc += current;
            ++midN;
        } else {
            trebleAcc += current;
            ++trebleN;
        }
    }

    m_level = m_bandCount > 0 ? sumLevel / float(m_bandCount) : 0.0f;
    m_peak = maxVal;
    m_bass = bassN > 0 ? bassAcc / float(bassN) : 0.0f;
    m_mid = midN > 0 ? midAcc / float(midN) : 0.0f;
    m_treble = trebleN > 0 ? trebleAcc / float(trebleN) : 0.0f;

    // Beat detection: flag a bass onset when the current bass energy jumps well
    // above its running average, with a short cooldown to avoid double-triggers.
    m_bassAvg = m_bassAvg * 0.9f + m_bass * 0.1f;
    if (m_beatCooldown > 0)
        --m_beatCooldown;
    if (m_bass > m_bassAvg * 1.4f && m_bass > 0.15f && m_beatCooldown == 0) {
        m_beatCooldown = 6;
        return true;
    }
    return false;
}

} // namespace ScreenPlaySysInfo
