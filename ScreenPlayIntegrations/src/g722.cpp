// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "g722.h"

#include <algorithm>

// The block names (QUANTL, INVQAL, ...) and tables are those of ITU-T G.722,
// so the code can be checked against the standard line by line.
namespace {
constexpr std::array qmfCoefficients { 3, -11, 12, 32, -210, 951, 3876, -805, 362, -156, 53, -11 };

// Low band: the quantizer's decision levels and the codes for each.
constexpr std::array q6 {
    0, 35, 72, 110, 150, 190, 233, 276, 323, 370, 422, 473, 530, 587, 650, 714,
    786, 858, 940, 1023, 1121, 1219, 1339, 1458, 1612, 1765, 1980, 2195, 2557, 2919, 0, 0
};
constexpr std::array iln {
    0, 63, 62, 31, 30, 29, 28, 27, 26, 25, 24, 23, 22, 21, 20, 19,
    18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 0
};
constexpr std::array ilp {
    0, 61, 60, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50, 49, 48, 47,
    46, 45, 44, 43, 42, 41, 40, 39, 38, 37, 36, 35, 34, 33, 32, 0
};
// Inverse quantizers: 6 bits for the output, 4 bits for the predictor.
constexpr std::array qm6 {
    -136, -136, -136, -136, -24808, -21904, -19008, -16704,
    -14984, -13512, -12280, -11192, -10232, -9360, -8576, -7856,
    -7192, -6576, -6000, -5456, -4944, -4464, -4008, -3576,
    -3168, -2776, -2400, -2032, -1688, -1360, -1040, -728,
    24808, 21904, 19008, 16704, 14984, 13512, 12280, 11192,
    10232, 9360, 8576, 7856, 7192, 6576, 6000, 5456,
    4944, 4464, 4008, 3576, 3168, 2776, 2400, 2032,
    1688, 1360, 1040, 728, 432, 136, -432, -136
};
constexpr std::array qm4 {
    0, -20456, -12896, -8968, -6288, -4240, -2584, -1200,
    20456, 12896, 8968, 6288, 4240, 2584, 1200, 0
};
constexpr std::array wl { -60, -30, 58, 172, 334, 538, 1198, 3042 };
constexpr std::array rl42 { 0, 7, 6, 5, 4, 3, 2, 1, 7, 6, 5, 4, 3, 2, 1, 0 };
// 2048 * 2^(i/32): the step size between whole powers of two.
constexpr std::array ilb {
    2048, 2093, 2139, 2186, 2233, 2282, 2332, 2383, 2435, 2489, 2543, 2599, 2656, 2714, 2774, 2834,
    2896, 2960, 3025, 3091, 3158, 3228, 3298, 3371, 3444, 3520, 3597, 3676, 3756, 3838, 3922, 4008
};

// High band.
constexpr std::array ihn { 0, 1, 0 };
constexpr std::array ihp { 0, 3, 2 };
constexpr std::array qm2 { -7408, -1616, 7408, 1616 };
constexpr std::array wh { 0, -214, 798 };
constexpr std::array rh2 { 2, 1, 2, 1 };

int saturate(int value)
{
    return std::clamp(value, -32768, 32767);
}

// SCALEL and SCALEH: the step size from the logarithmic scale factor.
int scale(int nb, int shift)
{
    const int wd1 = (nb >> 6) & 31;
    const int wd2 = shift - (nb >> 11);
    const int wd3 = wd2 < 0 ? ilb[wd1] << -wd2 : ilb[wd1] >> wd2;
    return wd3 << 2;
}

// LOGSCL: adapts the low band's scale factor to the last code.
void adaptLow(G722::Band& band, int code4)
{
    band.nb = std::clamp(((band.nb * 127) >> 7) + wl[rl42[code4]], 0, 18432);
    band.det = scale(band.nb, 8);
}

// LOGSCH.
void adaptHigh(G722::Band& band, int code2)
{
    band.nb = std::clamp(((band.nb * 127) >> 7) + wh[rh2[code2]], 0, 22528);
    band.det = scale(band.nb, 10);
}
}

/*!
    \brief Block 4: updates the pole and zero predictor with the quantized
           \a difference and predicts the next sample.
*/
void G722::Band::update(int difference)
{
    // RECONS, PARREC
    d[0] = difference;
    r[0] = saturate(s + difference);
    p[0] = saturate(sz + difference);

    // UPPOL2
    for (int i = 0; i < 3; ++i)
        sg[i] = p[i] >> 15;
    int wd1 = saturate(a[1] << 2);
    int wd2 = sg[0] == sg[1] ? -wd1 : wd1;
    wd2 = std::min(wd2, 32767);
    int wd3 = (wd2 >> 7) + (sg[0] == sg[2] ? 128 : -128);
    wd3 += (a[2] * 32512) >> 15;
    ap[2] = std::clamp(wd3, -12288, 12288);

    // UPPOL1
    sg[0] = p[0] >> 15;
    sg[1] = p[1] >> 15;
    wd1 = sg[0] == sg[1] ? 192 : -192;
    wd2 = (a[1] * 32640) >> 15;
    ap[1] = saturate(wd1 + wd2);
    wd3 = saturate(15360 - ap[2]);
    ap[1] = std::clamp(ap[1], -wd3, wd3);

    // UPZERO
    wd1 = difference == 0 ? 0 : 128;
    sg[0] = difference >> 15;
    for (int i = 1; i < 7; ++i) {
        sg[i] = d[i] >> 15;
        wd2 = sg[i] == sg[0] ? wd1 : -wd1;
        wd3 = (b[i] * 32640) >> 15;
        bp[i] = saturate(wd2 + wd3);
    }

    // DELAYZ, DELAYA
    for (int i = 6; i > 0; --i) {
        d[i] = d[i - 1];
        b[i] = bp[i];
    }
    for (int i = 2; i > 0; --i) {
        r[i] = r[i - 1];
        p[i] = p[i - 1];
        a[i] = ap[i];
    }

    // FILTEP, FILTEZ, PREDIC
    wd1 = (a[1] * saturate(r[1] + r[1])) >> 15;
    wd2 = (a[2] * saturate(r[2] + r[2])) >> 15;
    sp = saturate(wd1 + wd2);
    sz = 0;
    for (int i = 6; i > 0; --i)
        sz += (b[i] * saturate(d[i] + d[i])) >> 15;
    sz = saturate(sz);
    s = saturate(sp + sz);
}

G722::Encoder::Encoder()
{
    m_low.det = 32;
    m_high.det = 8;
}

/*!
    \brief Encodes \a samples, an even number of them, into
           \c{samples.size() / 2} bytes at \a out.
*/
void G722::Encoder::encode(std::span<const int16_t> samples, uint8_t* out)
{
    for (size_t j = 0; j + 1 < samples.size(); j += 2) {
        // The transmit QMF splits the pair into a low and a high band sample.
        std::copy(m_x.begin() + 2, m_x.end(), m_x.begin());
        m_x[22] = samples[j];
        m_x[23] = samples[j + 1];
        int sumEven = 0;
        int sumOdd = 0;
        for (size_t i = 0; i < 12; ++i) {
            sumOdd += m_x[2 * i] * qmfCoefficients[i];
            sumEven += m_x[2 * i + 1] * qmfCoefficients[11 - i];
        }
        const int xLow = (sumEven + sumOdd) >> 14;
        const int xHigh = (sumEven - sumOdd) >> 14;

        // SUBTRA, QUANTL
        const int el = saturate(xLow - m_low.s);
        const int wdLow = el >= 0 ? el : -(el + 1);
        size_t level = 1;
        while (level < 30 && wdLow >= ((q6[level] * m_low.det) >> 12))
            ++level;
        const int iLow = el < 0 ? iln[level] : ilp[level];

        // INVQAL, LOGSCL, SCALEL
        const int code4 = iLow >> 2;
        const int dLow = (m_low.det * qm4[code4]) >> 15;
        adaptLow(m_low, code4);
        m_low.update(dLow);

        // SUBTRA, QUANTH
        const int eh = saturate(xHigh - m_high.s);
        const int wdHigh = eh >= 0 ? eh : -(eh + 1);
        const int magnitude = wdHigh >= ((564 * m_high.det) >> 12) ? 2 : 1;
        const int iHigh = eh < 0 ? ihn[magnitude] : ihp[magnitude];

        // INVQAH, LOGSCH, SCALEH
        const int dHigh = (m_high.det * qm2[iHigh]) >> 15;
        adaptHigh(m_high, iHigh);
        m_high.update(dHigh);

        *out++ = static_cast<uint8_t>((iHigh << 6) | iLow);
    }
}

G722::Decoder::Decoder()
{
    m_low.det = 32;
    m_high.det = 8;
}

/*!
    \brief Decodes \a bytes into \c{bytes.size() * 2} samples at \a out.
*/
void G722::Decoder::decode(std::span<const uint8_t> bytes, int16_t* out)
{
    for (const uint8_t code : bytes) {
        const int iLow = code & 0x3F;
        const int iHigh = (code >> 6) & 0x03;

        // INVQBL, RECONS, LIMIT
        const int rLow = std::clamp(m_low.s + ((m_low.det * qm6[iLow]) >> 15), -16384, 16383);

        // INVQAL, LOGSCL, SCALEL
        const int code4 = iLow >> 2;
        const int dLow = (m_low.det * qm4[code4]) >> 15;
        adaptLow(m_low, code4);
        m_low.update(dLow);

        // INVQAH, RECONS, LIMIT
        const int dHigh = (m_high.det * qm2[iHigh]) >> 15;
        const int rHigh = std::clamp(dHigh + m_high.s, -16384, 16383);

        // LOGSCH, SCALEH
        adaptHigh(m_high, iHigh);
        m_high.update(dHigh);

        // The receive QMF joins the bands back into two samples.
        std::copy(m_x.begin() + 2, m_x.end(), m_x.begin());
        m_x[22] = rLow + rHigh;
        m_x[23] = rLow - rHigh;
        int first = 0;
        int second = 0;
        for (size_t i = 0; i < 12; ++i) {
            second += m_x[2 * i] * qmfCoefficients[i];
            first += m_x[2 * i + 1] * qmfCoefficients[11 - i];
        }
        *out++ = static_cast<int16_t>(saturate(first >> 11));
        *out++ = static_cast<int16_t>(saturate(second >> 11));
    }
}
