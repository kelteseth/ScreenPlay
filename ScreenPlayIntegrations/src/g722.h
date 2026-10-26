// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <array>
#include <cstdint>
#include <span>

namespace G722 {
/*!
    \class G722::Band
    \inmodule ScreenPlayIntegrations
    \brief The adaptive predictor of one of G.722's two sub-bands.
*/
struct Band {
    int s = 0;
    int sp = 0;
    int sz = 0;
    int nb = 0;
    int det = 0;
    std::array<int, 3> r { };
    std::array<int, 3> a { };
    std::array<int, 3> ap { };
    std::array<int, 3> p { };
    std::array<int, 7> d { };
    std::array<int, 7> b { };
    std::array<int, 7> bp { };
    std::array<int, 7> sg { };

    void update(int difference);
};

/*!
    \class G722::Encoder
    \inmodule ScreenPlayIntegrations
    \brief Encodes 16 kHz audio as G.722 at 64 kbit/s, what a FRITZ!Box calls
           HD voice: one byte for every two samples, as RTP carries it.

    Follows ITU-T G.722 and is bit exact with FFmpeg's encoder. It keeps state
    from one call of encode() to the next, so a call needs its own.
*/
class Encoder {
public:
    Encoder();
    void encode(std::span<const int16_t> samples, uint8_t* out);

private:
    Band m_low;
    Band m_high;
    std::array<int, 24> m_x { };
};

/*!
    \class G722::Decoder
    \inmodule ScreenPlayIntegrations
    \brief Decodes G.722 at 64 kbit/s back to 16 kHz audio, two samples per
           byte.
*/
class Decoder {
public:
    Decoder();
    void decode(std::span<const uint8_t> bytes, int16_t* out);

private:
    Band m_low;
    Band m_high;
    std::array<int, 24> m_x { };
};
}
