// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlayAudio/audiovisualizer.h"

#include "audiocapture.h"
#include "fft.h"

#include <QLoggingCategory>
#include <algorithm>
#include <cmath>
#include <cstring>

Q_LOGGING_CATEGORY(audioVisualizer, "screenplay.audio.visualizer")

using namespace ScreenPlayAudio;

namespace {
// Log-spaced frequency range that maps well onto a bar visualizer.
constexpr float kMinFreq = 30.0f;
constexpr float kMaxFreq = 16000.0f;

// Converts a raw magnitude into a perceptual 0..1 value. The audio spectrum
// spans a huge dynamic range, so we compress it with a dB-like curve.
qreal shapeMagnitude(float magnitude, qreal gain)
{
    const float scaled = magnitude * float(gain) * 0.05f;
    const float db = 20.0f * std::log10(scaled + 1e-6f);
    // Map roughly [-60 dB, 0 dB] onto [0, 1].
    float v = (db + 60.0f) / 60.0f;
    return std::clamp(v, 0.0f, 1.0f);
}
}

AudioVisualizer::AudioVisualizer(QObject* parent)
    : QObject(parent)
    , m_capture(std::make_unique<AudioCapture>())
{
    m_ring.assign(kFftSize, 0.0f);
    resetBands();

    m_timer.setInterval(m_updateInterval);
    connect(&m_timer, &QTimer::timeout, this, &AudioVisualizer::process);
}

AudioVisualizer::~AudioVisualizer()
{
    m_capture->stop();
}

void AudioVisualizer::resetBands()
{
    m_bands = QList<qreal>(m_bandCount, 0.0);
    emit bandsChanged();
}

void AudioVisualizer::setRunning(bool running)
{
    if (m_running == running)
        return;

    m_running = running;
    if (running) {
        const bool ok = m_capture->start();
        if (m_available != ok) {
            m_available = ok;
            emit availableChanged(m_available);
        }
        if (!ok)
            qCWarning(audioVisualizer) << "Audio loopback capture unavailable on this platform/device";
        m_timer.start();
    } else {
        m_timer.stop();
        m_capture->stop();
    }
    emit runningChanged(m_running);
}

void AudioVisualizer::setBandCount(int bandCount)
{
    bandCount = std::clamp(bandCount, 2, 512);
    if (m_bandCount == bandCount)
        return;
    m_bandCount = bandCount;
    resetBands();
    emit bandCountChanged(m_bandCount);
}

void AudioVisualizer::setGain(qreal gain)
{
    gain = std::clamp(gain, 0.0, 100.0);
    if (qFuzzyCompare(m_gain, gain))
        return;
    m_gain = gain;
    emit gainChanged(m_gain);
}

void AudioVisualizer::setSmoothing(qreal smoothing)
{
    smoothing = std::clamp(smoothing, 0.0, 0.99);
    if (qFuzzyCompare(m_smoothing, smoothing))
        return;
    m_smoothing = smoothing;
    emit smoothingChanged(m_smoothing);
}

void AudioVisualizer::setUpdateInterval(int intervalMs)
{
    intervalMs = std::clamp(intervalMs, 8, 1000);
    if (m_updateInterval == intervalMs)
        return;
    m_updateInterval = intervalMs;
    m_timer.setInterval(m_updateInterval);
    emit updateIntervalChanged(m_updateInterval);
}

void AudioVisualizer::process()
{
    // Drain everything the endpoint has buffered and keep only the most recent
    // FFT window. Draining fully (instead of one packet) avoids latency drift.
    static std::vector<float> scratch;
    scratch.clear();
    m_capture->read(scratch);

    if (!scratch.empty()) {
        if (int(scratch.size()) >= kFftSize) {
            std::copy(scratch.end() - kFftSize, scratch.end(), m_ring.begin());
        } else {
            const int keep = kFftSize - int(scratch.size());
            std::memmove(m_ring.data(), m_ring.data() + scratch.size(), keep * sizeof(float));
            std::copy(scratch.begin(), scratch.end(), m_ring.begin() + keep);
        }
    } else if (!m_available) {
        return; // nothing to do on the silent stub backend
    }

    static FFT fft(kFftSize);
    fft.magnitudeSpectrum(m_ring.data(), m_magnitude);
    computeBands(m_magnitude, m_capture->sampleRate() > 0 ? m_capture->sampleRate() : 48000);
}

void AudioVisualizer::computeBands(const std::vector<float>& magnitude, int sampleRate)
{
    const int bins = int(magnitude.size());
    if (bins <= 0)
        return;

    const float binHz = float(sampleRate) / float(kFftSize);
    const qreal decayUp = 1.0; // rise immediately (attack)
    const qreal decayDown = m_smoothing; // fall slowly (release)

    qreal sumLevel = 0.0;
    qreal maxVal = 0.0;
    qreal bassAcc = 0.0, midAcc = 0.0, trebleAcc = 0.0;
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
                peakMag = std::max(peakMag, magnitude[i]);
            mag = peakMag;
        } else {
            const float centre = std::sqrt(f0 * f1);
            const float pos = centre / binHz;
            const int i0 = std::clamp(int(pos), 1, bins - 2);
            const float frac = std::clamp(pos - float(i0), 0.0f, 1.0f);
            mag = magnitude[i0] * (1.0f - frac) + magnitude[i0 + 1] * frac;
        }

        const qreal target = shapeMagnitude(mag, m_gain);

        // Attack fast, release slow so bars feel snappy but do not flicker.
        qreal current = m_bands[b];
        current = target > current ? (current + (target - current) * decayUp)
                                   : (current * decayDown + target * (1.0 - decayDown));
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

    m_level = m_bandCount > 0 ? sumLevel / m_bandCount : 0.0;
    m_peak = maxVal;
    m_bass = bassN > 0 ? bassAcc / bassN : 0.0;
    m_mid = midN > 0 ? midAcc / midN : 0.0;
    m_treble = trebleN > 0 ? trebleAcc / trebleN : 0.0;

    // Beat detection: flag a bass onset when the current bass energy jumps well
    // above its running average, with a short cooldown to avoid double-triggers.
    m_bassAvg = m_bassAvg * 0.9 + m_bass * 0.1;
    if (m_beatCooldown > 0)
        --m_beatCooldown;
    if (m_bass > m_bassAvg * 1.4 && m_bass > 0.15 && m_beatCooldown == 0) {
        m_beatCooldown = 6;
        emit beat();
    }

    emit bandsChanged();
    emit valuesChanged();
}

#include "moc_audiovisualizer.cpp"
