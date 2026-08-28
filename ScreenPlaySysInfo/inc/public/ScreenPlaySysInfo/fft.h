// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <cmath>
#include <cstddef>
#include <vector>

// Small dependency-free radix-2 Cooley-Tukey FFT used by the audio
// visualizer. It works in place on interleaved real/imaginary arrays and is
// only ever called on power-of-two sizes (the visualizer uses 1024 samples).
namespace ScreenPlaySysInfo {

inline constexpr float kPi = 3.14159265358979323846f;

class FFT {
public:
    explicit FFT(std::size_t size)
        : m_size(size)
    {
        // Precompute the Hann window and bit-reversal table once so the
        // per-frame work in process() stays cheap.
        m_window.resize(size);
        for (std::size_t i = 0; i < size; ++i)
            m_window[i] = 0.5f * (1.0f - std::cos(2.0f * kPi * float(i) / float(size - 1)));

        m_bitRev.resize(size);
        std::size_t bits = 0;
        while ((std::size_t(1) << bits) < size)
            ++bits;
        for (std::size_t i = 0; i < size; ++i) {
            std::size_t x = i;
            std::size_t r = 0;
            for (std::size_t b = 0; b < bits; ++b) {
                r = (r << 1) | (x & 1);
                x >>= 1;
            }
            m_bitRev[i] = r;
        }
    }

    std::size_t size() const { return m_size; }

    // Applies the Hann window to `samples` (length == size()) and fills
    // `magnitude` (length == size()/2) with the linear magnitude spectrum.
    void magnitudeSpectrum(const float* samples, std::vector<float>& magnitude)
    {
        m_re.assign(m_size, 0.0f);
        m_im.assign(m_size, 0.0f);

        for (std::size_t i = 0; i < m_size; ++i) {
            const std::size_t j = m_bitRev[i];
            m_re[j] = samples[i] * m_window[i];
        }

        for (std::size_t len = 2; len <= m_size; len <<= 1) {
            const float ang = -2.0f * kPi / float(len);
            const float wRe = std::cos(ang);
            const float wIm = std::sin(ang);
            for (std::size_t i = 0; i < m_size; i += len) {
                float curRe = 1.0f;
                float curIm = 0.0f;
                for (std::size_t k = 0; k < len / 2; ++k) {
                    const std::size_t a = i + k;
                    const std::size_t b = i + k + len / 2;
                    const float tRe = curRe * m_re[b] - curIm * m_im[b];
                    const float tIm = curRe * m_im[b] + curIm * m_re[b];
                    m_re[b] = m_re[a] - tRe;
                    m_im[b] = m_im[a] - tIm;
                    m_re[a] += tRe;
                    m_im[a] += tIm;
                    const float nextRe = curRe * wRe - curIm * wIm;
                    curIm = curRe * wIm + curIm * wRe;
                    curRe = nextRe;
                }
            }
        }

        const std::size_t half = m_size / 2;
        magnitude.resize(half);
        for (std::size_t i = 0; i < half; ++i)
            magnitude[i] = std::sqrt(m_re[i] * m_re[i] + m_im[i] * m_im[i]);
    }

private:
    std::size_t m_size;
    std::vector<float> m_window;
    std::vector<std::size_t> m_bitRev;
    std::vector<float> m_re;
    std::vector<float> m_im;
};

} // namespace ScreenPlaySysInfo
