// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QAudioDevice>
#include <QAudioFormat>
#include <QIODevice>
#include <QList>
#include <QMutex>

#include <atomic>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

struct SpeexResamplerState_;

/*!
    \namespace PhoneAudioStream
    \inmodule ScreenPlayIntegrations
    \brief The audio of a phone call: 16 kHz mono samples, which is what
           G.722 carries. A G.711 call is resampled to 8 kHz on the way.

    The classes next to it adapt those samples to the audio devices, which run
    at whatever rate and format the device prefers.
*/
namespace PhoneAudioStream {
inline constexpr int voiceRate = 16000;
// One RTP packet: 20 ms.
inline constexpr int frameSamples = 320;

QAudioFormat formatFor(const QAudioDevice& device);
}

/*!
    \class AudioFifo
    \inmodule ScreenPlayIntegrations
    \brief Hands samples between threads: from the microphone to the SIP
           thread, and from the SIP thread to the speaker.

    It drops the oldest samples when full, so a reader that stalls never
    builds up delay.
*/
class AudioFifo {
public:
    explicit AudioFifo(qsizetype capacity);

    void push(const int16_t* samples, qsizetype count);
    qsizetype pop(int16_t* out, qsizetype count);
    qsizetype size() const;
    void clear();

private:
    mutable QMutex m_mutex;
    std::deque<int16_t> m_samples;
    qsizetype m_capacity;
};

/*!
    \class Resampler
    \inmodule ScreenPlayIntegrations
    \brief Changes the sample rate of mono audio, with speexdsp's windowed
           sinc filter.

    It filters out what the lower rate cannot carry, instead of letting it
    fold back into the voice as a harsh hiss.
*/
class Resampler {
public:
    Resampler(int from, int to);

    void process(const float* in, qsizetype count, std::vector<float>& out);

private:
    struct Destroy {
        void operator()(SpeexResamplerState_* state) const;
    };

    int m_from;
    int m_to;
    std::unique_ptr<SpeexResamplerState_, Destroy> m_state;
};

/*!
    \class MicStream
    \inmodule ScreenPlayIntegrations
    \brief Where the microphone's QAudioSource writes to.

    Turns what the device records into 16 kHz mono and hands it on.
*/
class MicStream : public QIODevice {
public:
    MicStream(const QAudioFormat& format, AudioFifo* fifo, QObject* parent = nullptr);

    // The loudest sample since the last call, 0 to 1.
    float takePeak() { return m_peak.exchange(0); }

protected:
    qint64 readData(char*, qint64) override { return -1; }
    qint64 writeData(const char* data, qint64 length) override;

private:
    QAudioFormat m_format;
    AudioFifo* m_fifo;
    Resampler m_resampler;
    std::atomic<float> m_peak = 0;
    std::vector<float> m_mono;
    std::vector<float> m_voice;
    std::vector<int16_t> m_samples;
};

/*!
    \class SpeakerStream
    \inmodule ScreenPlayIntegrations
    \brief Where the speaker's QAudioSink reads from.

    Plays the fifo once a few packets have arrived, so network jitter does not
    cut words, and silence while there is nothing to play. QAudioSink may read
    on its own thread.
*/
class SpeakerStream : public QIODevice {
public:
    SpeakerStream(const QAudioFormat& format, AudioFifo* fifo, qsizetype prebuffer, QObject* parent = nullptr);

    // The loudest sample since the last call, 0 to 1.
    float takePeak() { return m_peak.exchange(0); }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override;

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    QAudioFormat m_format;
    AudioFifo* m_fifo;
    qsizetype m_prebuffer;
    bool m_playing = false;
    bool m_drained = false;
    Resampler m_resampler;
    std::atomic<float> m_peak = 0;
    std::deque<float> m_ready;
    std::vector<float> m_resampled;
};

/*!
    \class ToneStream
    \inmodule ScreenPlayIntegrations
    \brief A melody of bell-like notes, played once or over and over: the
           ringtone and the speaker test.
*/
class ToneStream : public QIODevice {
public:
    struct Note {
        double start;
        double frequency;
        double length;
    };
    ToneStream(const QAudioFormat& format, const QList<Note>& notes, double loopLength, bool loop, QObject* parent = nullptr);

    static QList<Note> ringtone();
    static double ringtoneLength();
    static QList<Note> chime();

    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override;

protected:
    qint64 readData(char* data, qint64 maxSize) override;
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    float sample(double time) const;

private:
    QAudioFormat m_format;
    QList<Note> m_notes;
    double m_loopLength;
    bool m_loop;
    qint64 m_frame = 0;
};
