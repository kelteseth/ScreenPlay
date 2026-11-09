// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include <QtTest>

#include "g722.h"
#include "phoneaudiostream.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace {
// Sawtooth-like tones and noise in integer math, so the signal is the same on
// every platform. The second half is three times louder and clips.
std::vector<int16_t> testSignal(int count)
{
    std::vector<int16_t> samples;
    uint32_t seed = 1;
    for (int n = 0; n < count; ++n) {
        int low = n % 40;
        low = (low < 20 ? low : 40 - low) * 800 - 8000;
        int high = n % 6;
        high = (high < 3 ? high : 6 - high) * 2000 - 3000;
        seed = seed * 1103515245u + 12345u;
        int value = low + high + static_cast<int>((seed >> 16) & 0x7FF) - 1024;
        if (n >= count / 2)
            value *= 3;
        samples.push_back(static_cast<int16_t>(std::clamp(value, -32768, 32767)));
    }
    return samples;
}

uint32_t fnv1a(const void* data, size_t size)
{
    uint32_t hash = 0x811C9DC5;
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ static_cast<const uint8_t*>(data)[i]) * 0x01000193;
    return hash;
}

std::vector<float> sine(double frequency, int rate, int count)
{
    std::vector<float> samples(static_cast<size_t>(count));
    for (int i = 0; i < count; ++i)
        samples[static_cast<size_t>(i)] = static_cast<float>(0.5 * std::sin(2 * std::numbers::pi * frequency * i / rate));
    return samples;
}

// The loudest sample after the resampler has settled.
float peak(const std::vector<float>& samples)
{
    float loudest = 0;
    for (size_t i = samples.size() / 4; i < samples.size(); ++i)
        loudest = std::max(loudest, std::abs(samples[i]));
    return loudest;
}
}

class PhoneAudioTest : public QObject {
    Q_OBJECT

private slots:
    // The reference is FFmpeg's G.722, which passes the ITU test vectors:
    //   ffmpeg -f s16le -ar 16000 -ac 1 -i in.raw -c:a g722 -f g722 out.g722
    //   ffmpeg -f g722 -i out.g722 -f s16le out.raw
    void g722MatchesReference()
    {
        const std::vector<int16_t> signal = testSignal(16000);
        std::vector<uint8_t> encoded(signal.size() / 2);
        G722::Encoder encoder;
        // In 20 ms packets, as a call sends it.
        for (size_t i = 0; i < signal.size(); i += PhoneAudioStream::frameSamples)
            encoder.encode(std::span(signal).subspan(i, PhoneAudioStream::frameSamples), encoded.data() + i / 2);
        QCOMPARE(encoded[0], 0x2C);
        QCOMPARE(fnv1a(encoded.data(), encoded.size()), 0x7f5279cbu);

        std::vector<int16_t> decoded(encoded.size() * 2);
        G722::Decoder decoder;
        decoder.decode(encoded, decoded.data());
        QCOMPARE(fnv1a(decoded.data(), decoded.size() * sizeof(int16_t)), 0x64e63e41u);
    }

    void resamplerKeepsVoice()
    {
        const std::vector<float> voice = sine(1000, 48000, 48000);
        std::vector<float> down;
        Resampler(48000, 16000).process(voice.data(), static_cast<qsizetype>(voice.size()), down);
        QVERIFY(std::abs(static_cast<qsizetype>(down.size()) - 16000) < 100);
        QVERIFY(peak(down) > 0.45f && peak(down) < 0.55f);

        std::vector<float> up;
        Resampler(16000, 48000).process(down.data(), static_cast<qsizetype>(down.size()), up);
        QVERIFY(peak(up) > 0.45f && peak(up) < 0.55f);
    }

    // A tone above the new rate's limit must vanish, not fold back into the
    // voice as a harsh one.
    void resamplerFiltersAliasing()
    {
        const std::vector<float> hiss = sine(10000, 48000, 48000);
        std::vector<float> down;
        Resampler(48000, 16000).process(hiss.data(), static_cast<qsizetype>(hiss.size()), down);
        QVERIFY2(peak(down) < 0.005f, qPrintable(QString::number(peak(down))));
    }
};

QTEST_GUILESS_MAIN(PhoneAudioTest)
#include "tst_phoneaudio.moc"
