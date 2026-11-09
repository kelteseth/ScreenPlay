// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "phoneaudiostream.h"

#include <QLoggingCategory>
#include <QMutexLocker>

#include <speex/speex_resampler.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

Q_LOGGING_CATEGORY(integrationsPhoneAudioStream, "screenplay.integrations.phoneaudio.stream")

namespace {
// Speex' quality runs from 0 to 10; 8 keeps the voice up to 90 % of the lower
// rate's limit, for a few percent of one core.
constexpr int resamplerQuality = 8;
// The most a call may lag behind before the speaker skips ahead: jitter
// that big is a network hiccup, not something to keep for the rest of the call.
constexpr qsizetype maxSpeakerLag = PhoneAudioStream::voiceRate / 5;

void writeSample(char* target, float value, QAudioFormat::SampleFormat format)
{
    value = std::clamp(value, -1.0f, 1.0f);
    switch (format) {
    case QAudioFormat::UInt8: {
        const auto sample = static_cast<quint8>(std::lround((value + 1.0f) * 127.5f));
        std::memcpy(target, &sample, sizeof(sample));
        break;
    }
    case QAudioFormat::Int16: {
        const auto sample = static_cast<qint16>(std::lround(value * 32767.0f));
        std::memcpy(target, &sample, sizeof(sample));
        break;
    }
    case QAudioFormat::Int32: {
        const auto sample = static_cast<qint32>(std::llround(value * 2147483647.0));
        std::memcpy(target, &sample, sizeof(sample));
        break;
    }
    case QAudioFormat::Float:
        std::memcpy(target, &value, sizeof(value));
        break;
    default:
        break;
    }
}

// Writes one mono sample to every channel of a frame.
void writeFrame(char* target, float value, const QAudioFormat& format)
{
    const int bytes = format.bytesPerSample();
    for (int channel = 0; channel < format.channelCount(); ++channel)
        writeSample(target + channel * bytes, value, format.sampleFormat());
}
}

/*!
    \brief The format \a device prefers, which every device supports. The
           streams convert from and to it.
*/
QAudioFormat PhoneAudioStream::formatFor(const QAudioDevice& device)
{
    QAudioFormat format = device.preferredFormat();
    if (!format.isValid()) {
        format.setSampleRate(48000);
        format.setChannelCount(1);
        format.setSampleFormat(QAudioFormat::Int16);
    }
    return format;
}

AudioFifo::AudioFifo(qsizetype capacity)
    : m_capacity(capacity)
{
}

void AudioFifo::push(const int16_t* samples, qsizetype count)
{
    QMutexLocker lock(&m_mutex);
    m_samples.insert(m_samples.end(), samples, samples + count);
    const auto excess = static_cast<qsizetype>(m_samples.size()) - m_capacity;
    if (excess > 0)
        m_samples.erase(m_samples.begin(), m_samples.begin() + excess);
}

qsizetype AudioFifo::pop(int16_t* out, qsizetype count)
{
    QMutexLocker lock(&m_mutex);
    const qsizetype taken = std::min(count, static_cast<qsizetype>(m_samples.size()));
    std::copy_n(m_samples.begin(), taken, out);
    m_samples.erase(m_samples.begin(), m_samples.begin() + taken);
    return taken;
}

qsizetype AudioFifo::size() const
{
    QMutexLocker lock(&m_mutex);
    return static_cast<qsizetype>(m_samples.size());
}

void AudioFifo::clear()
{
    QMutexLocker lock(&m_mutex);
    m_samples.clear();
}

void Resampler::Destroy::operator()(SpeexResamplerState_* state) const
{
    speex_resampler_destroy(state);
}

Resampler::Resampler(int from, int to)
    : m_from(from)
    , m_to(to)
{
    if (from == to)
        return;
    int err = RESAMPLER_ERR_SUCCESS;
    m_state.reset(speex_resampler_init(1, static_cast<spx_uint32_t>(from), static_cast<spx_uint32_t>(to), resamplerQuality, &err));
    if (!m_state)
        qCWarning(integrationsPhoneAudioStream) << "Could not resample from" << from << "to" << to << speex_resampler_strerror(err);
    else
        speex_resampler_skip_zeros(m_state.get());
}

/*!
    \brief Resamples \a count samples from \a in into \a out, which it
           replaces.

    Keeps the filter's history, so a stream can come in pieces of any size.
*/
void Resampler::process(const float* in, qsizetype count, std::vector<float>& out)
{
    out.clear();
    if (!m_state) {
        if (m_from == m_to)
            out.assign(in, in + count);
        return;
    }
    qsizetype done = 0;
    while (done < count) {
        auto inLength = static_cast<spx_uint32_t>(count - done);
        auto outLength = static_cast<spx_uint32_t>(static_cast<qint64>(inLength) * m_to / m_from + 16);
        const size_t start = out.size();
        out.resize(start + outLength);
        speex_resampler_process_float(m_state.get(), 0, in + done, &inLength, out.data() + start, &outLength);
        out.resize(start + outLength);
        if (inLength == 0)
            break;
        done += inLength;
    }
}

/*!
    \brief Turns audio in \a format into 16 kHz mono and pushes it to \a fifo.

    Without a \a fifo it only measures the level, for the microphone test.
*/
MicStream::MicStream(const QAudioFormat& format, AudioFifo* fifo, QObject* parent)
    : QIODevice(parent)
    , m_format(format)
    , m_fifo(fifo)
    , m_resampler(format.sampleRate(), PhoneAudioStream::voiceRate)
{
}

qint64 MicStream::writeData(const char* data, qint64 length)
{
    const int frameBytes = m_format.bytesPerFrame();
    if (frameBytes <= 0)
        return length;
    const qint64 frames = length / frameBytes;
    const int channels = m_format.channelCount();
    const int sampleBytes = m_format.bytesPerSample();
    m_mono.resize(static_cast<size_t>(frames));
    float peak = 0;
    for (qint64 frame = 0; frame < frames; ++frame) {
        float sum = 0;
        for (int channel = 0; channel < channels; ++channel)
            sum += m_format.normalizedSampleValue(data + frame * frameBytes + channel * sampleBytes);
        const float value = sum / channels;
        m_mono[frame] = value;
        peak = std::max(peak, std::abs(value));
    }
    float previous = m_peak.load();
    while (peak > previous && !m_peak.compare_exchange_weak(previous, peak)) { }

    if (m_fifo) {
        m_resampler.process(m_mono.data(), frames, m_voice);
        m_samples.resize(m_voice.size());
        std::ranges::transform(m_voice, m_samples.begin(), [](float value) {
            return static_cast<int16_t>(std::lround(std::clamp(value, -1.0f, 1.0f) * 32767.0f));
        });
        m_fifo->push(m_samples.data(), static_cast<qsizetype>(m_samples.size()));
    }
    return length;
}

/*!
    \brief Plays \a fifo in \a format once it holds \a prebuffer samples.

    With a \a prebuffer of 0 it plays from the first sample, for playing back
    a recording, and ends when the fifo is empty.
*/
SpeakerStream::SpeakerStream(const QAudioFormat& format, AudioFifo* fifo, qsizetype prebuffer, QObject* parent)
    : QIODevice(parent)
    , m_format(format)
    , m_fifo(fifo)
    , m_prebuffer(prebuffer)
    , m_resampler(PhoneAudioStream::voiceRate, format.sampleRate())
{
}

qint64 SpeakerStream::bytesAvailable() const
{
    if (m_drained)
        return QIODevice::bytesAvailable();
    return QIODevice::bytesAvailable() + m_format.bytesForDuration(100000);
}

qint64 SpeakerStream::readData(char* data, qint64 maxSize)
{
    const int frameBytes = m_format.bytesPerFrame();
    if (frameBytes <= 0 || m_drained)
        return 0;
    const auto frames = static_cast<size_t>(maxSize / frameBytes);
    int16_t voice[PhoneAudioStream::frameSamples];
    float samples[PhoneAudioStream::frameSamples];
    while (m_ready.size() < frames) {
        if (m_prebuffer > 0) {
            const qsizetype queued = m_fifo->size();
            if (!m_playing && queued >= m_prebuffer)
                m_playing = true;
            if (queued > m_prebuffer + maxSpeakerLag) {
                std::vector<int16_t> skipped(static_cast<size_t>(queued - m_prebuffer));
                m_fifo->pop(skipped.data(), static_cast<qsizetype>(skipped.size()));
            }
        }
        const qsizetype got = m_playing || m_prebuffer == 0 ? m_fifo->pop(voice, PhoneAudioStream::frameSamples) : 0;
        if (got == 0 && m_prebuffer == 0) {
            m_drained = true;
            break;
        }
        // Ran dry: wait until the buffer is filled again rather than play
        // every late packet the moment it comes.
        if (got < PhoneAudioStream::frameSamples && m_playing)
            m_playing = false;
        for (qsizetype i = 0; i < PhoneAudioStream::frameSamples; ++i)
            samples[i] = i < got ? voice[i] / 32768.0f : 0.0f;
        m_resampler.process(samples, PhoneAudioStream::frameSamples, m_resampled);
        m_ready.insert(m_ready.end(), m_resampled.begin(), m_resampled.end());
    }
    const size_t written = std::min(frames, m_ready.size());
    float peak = 0;
    for (size_t frame = 0; frame < written; ++frame) {
        const float value = m_ready[frame];
        peak = std::max(peak, std::abs(value));
        writeFrame(data + frame * frameBytes, value, m_format);
    }
    m_ready.erase(m_ready.begin(), m_ready.begin() + static_cast<std::ptrdiff_t>(written));
    float previous = m_peak.load();
    while (peak > previous && !m_peak.compare_exchange_weak(previous, peak)) { }
    return static_cast<qint64>(written) * frameBytes;
}

ToneStream::ToneStream(const QAudioFormat& format, const QList<Note>& notes, double loopLength, bool loop, QObject* parent)
    : QIODevice(parent)
    , m_format(format)
    , m_notes(notes)
    , m_loopLength(loopLength)
    , m_loop(loop)
{
}

/*!
    \brief A rising triad, twice, then a pause; loops every ringtoneLength()
           seconds.
*/
QList<ToneStream::Note> ToneStream::ringtone()
{
    return {
        { 0.00, 1046.50, 0.35 },
        { 0.14, 1318.51, 0.35 },
        { 0.28, 1567.98, 0.55 },
        { 0.90, 1046.50, 0.35 },
        { 1.04, 1318.51, 0.35 },
        { 1.18, 1567.98, 0.55 },
    };
}

double ToneStream::ringtoneLength()
{
    return 3.2;
}

QList<ToneStream::Note> ToneStream::chime()
{
    return {
        { 0.00, 523.25, 0.5 },
        { 0.15, 659.25, 0.5 },
        { 0.30, 783.99, 0.5 },
        { 0.45, 1046.50, 1.0 },
    };
}

qint64 ToneStream::bytesAvailable() const
{
    if (!m_loop && m_frame >= m_loopLength * m_format.sampleRate())
        return QIODevice::bytesAvailable();
    return QIODevice::bytesAvailable() + m_format.bytesForDuration(100000);
}

float ToneStream::sample(double time) const
{
    float value = 0;
    for (const Note& note : m_notes) {
        const double t = time - note.start;
        if (t < 0 || t > note.length)
            continue;
        // A quick attack and a bell's decay, faded out at the end so the
        // note does not click.
        const double envelope = std::min(1.0, t / 0.004) * std::exp(-t * 5 / note.length) * std::min(1.0, (note.length - t) / 0.03);
        const double phase = 2 * std::numbers::pi * note.frequency * t;
        value += static_cast<float>(envelope * (std::sin(phase) + 0.25 * std::sin(2 * phase)) * 0.22);
    }
    return value;
}

qint64 ToneStream::readData(char* data, qint64 maxSize)
{
    const int frameBytes = m_format.bytesPerFrame();
    if (frameBytes <= 0)
        return 0;
    const double rate = m_format.sampleRate();
    qint64 frames = maxSize / frameBytes;
    if (!m_loop)
        frames = std::min(frames, std::max<qint64>(0, static_cast<qint64>(m_loopLength * rate) - m_frame));
    for (qint64 frame = 0; frame < frames; ++frame) {
        double time = (m_frame + frame) / rate;
        if (m_loop)
            time = std::fmod(time, m_loopLength);
        writeFrame(data + frame * frameBytes, sample(time), m_format);
    }
    m_frame += frames;
    return frames * frameBytes;
}
