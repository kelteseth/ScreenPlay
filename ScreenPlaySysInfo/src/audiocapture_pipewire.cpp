// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/audiocapture.h"

#include "ScreenPlaySysInfo/audiolog.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <mutex>

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <spa/utils/result.h>

// PipeWire loopback backend. It mirrors the WASAPI backend's contract: open a
// capture stream on the default output, downmix to mono floats in [-1, 1] and
// hand them back non-blocking via read(). PipeWire's PW_KEY_STREAM_CAPTURE_SINK
// records the sink's own output (the "monitor"), and PW_STREAM_FLAG_AUTOCONNECT
// makes it follow the default output device automatically, so switching
// headphones/speakers keeps the visualizer alive without any reconnect logic.
//
// The stream runs on its own pw_thread_loop; the process callback fires on that
// thread and appends into a mutex-guarded buffer that the Qt-side read() drains.
namespace ScreenPlaySysInfo {

struct AudioCapture::Impl {
    pw_thread_loop* loop = nullptr;
    pw_stream* stream = nullptr;
    spa_hook streamListener { };
    bool pwInitialized = false;
    // Cleared from the loop thread when the stream errors out or disconnects
    // (e.g. the PipeWire daemon restarted), so the analyzer's retry reopens it.
    std::atomic<bool> running = false;

    // Filled in from the negotiated format in the param_changed callback and
    // read from the Qt thread via sampleRate().
    std::atomic<int> sampleRate = 0;
    std::atomic<int> channels = 0;

    std::mutex mutex;
    std::vector<float> buffer; // mono samples, guarded by mutex

    static void onProcess(void* userdata);
    static void onParamChanged(void* userdata, uint32_t id, const spa_pod* param);
    static void onStateChanged(void* userdata, pw_stream_state old, pw_stream_state state, const char* error);

    void teardown()
    {
        // pw_thread_loop_stop joins the loop thread, so no callback can be in
        // flight once it returns; the stream/loop are then safe to destroy.
        if (loop)
            pw_thread_loop_stop(loop);
        if (stream) {
            pw_stream_destroy(stream);
            stream = nullptr;
        }
        if (loop) {
            pw_thread_loop_destroy(loop);
            loop = nullptr;
        }
        {
            std::lock_guard lock(mutex);
            buffer.clear();
        }
        sampleRate = 0;
        channels = 0;
        running = false;
    }
};

void AudioCapture::Impl::onStateChanged(void* userdata, pw_stream_state /*old*/,
    pw_stream_state state, const char* error)
{
    auto* self = static_cast<Impl*>(userdata);
    if (state == PW_STREAM_STATE_ERROR) {
        logWarning() << "PipeWire stream error:" << (error ? error : "unknown");
        self->running = false;
    } else if (state == PW_STREAM_STATE_UNCONNECTED) {
        logDebug() << "PipeWire stream disconnected";
        self->running = false;
    } else {
        logDebug() << "PipeWire stream state:" << pw_stream_state_as_string(state);
    }
}

void AudioCapture::Impl::onParamChanged(void* userdata, uint32_t id, const spa_pod* param)
{
    auto* self = static_cast<Impl*>(userdata);
    if (param == nullptr || id != SPA_PARAM_Format)
        return;

    spa_audio_info info { };
    if (spa_format_parse(param, &info.media_type, &info.media_subtype) < 0)
        return;
    if (info.media_type != SPA_MEDIA_TYPE_audio || info.media_subtype != SPA_MEDIA_SUBTYPE_raw)
        return;
    if (spa_format_audio_raw_parse(param, &info.info.raw) < 0)
        return;

    self->sampleRate = int(info.info.raw.rate);
    self->channels = int(info.info.raw.channels);
    logInfo() << "PipeWire loopback negotiated" << self->sampleRate.load() << "Hz"
              << self->channels.load() << "ch";
}

void AudioCapture::Impl::onProcess(void* userdata)
{
    auto* self = static_cast<Impl*>(userdata);

    pw_buffer* b = pw_stream_dequeue_buffer(self->stream);
    if (b == nullptr)
        return;

    spa_buffer* buf = b->buffer;
    spa_data& d0 = buf->datas[0];
    if (d0.data != nullptr && d0.chunk != nullptr && d0.chunk->size > 0) {
        const auto* base = static_cast<const uint8_t*>(d0.data) + d0.chunk->offset;
        const auto* src = reinterpret_cast<const float*>(base);
        const uint32_t sampleCount = d0.chunk->size / uint32_t(sizeof(float));
        const int channels = self->channels;
        const int ch = channels > 0 ? channels : 1;
        const uint32_t frames = sampleCount / uint32_t(ch);

        std::lock_guard lock(self->mutex);
        for (uint32_t f = 0; f < frames; ++f) {
            float sum = 0.0f;
            for (int c = 0; c < ch; ++c)
                sum += src[f * ch + c];
            self->buffer.push_back(sum / float(ch));
        }

        // Cap the backlog at ~1 s so a stalled Qt timer cannot grow the buffer
        // without bound; keep the most recent samples.
        const int rate = self->sampleRate;
        const size_t cap = size_t(rate > 0 ? rate : 48000);
        if (self->buffer.size() > cap)
            self->buffer.erase(self->buffer.begin(), self->buffer.end() - cap);
    }

    pw_stream_queue_buffer(self->stream, b);
}

AudioCapture::AudioCapture()
    : d(std::make_unique<Impl>())
{
}

AudioCapture::~AudioCapture()
{
    stop();
}

bool AudioCapture::start()
{
    if (d->running)
        return true;

    // A stream that errored out keeps its loop and stream objects until here.
    d->teardown();

    if (!d->pwInitialized) {
        pw_init(nullptr, nullptr);
        d->pwInitialized = true;
    }

    d->loop = pw_thread_loop_new("screenplay-audio", nullptr);
    if (d->loop == nullptr) {
        logWarning() << "Failed to create PipeWire thread loop";
        d->teardown();
        return false;
    }

    // Capture the default sink's own output (loopback) and follow it as the
    // default device changes.
    pw_properties* props = pw_properties_new(
        PW_KEY_MEDIA_TYPE, "Audio",
        PW_KEY_MEDIA_CATEGORY, "Capture",
        PW_KEY_MEDIA_ROLE, "Music",
        PW_KEY_STREAM_CAPTURE_SINK, "true",
        PW_KEY_NODE_NAME, "screenplay-audio-visualizer",
        nullptr);

    // Defined here (a member of AudioCapture) so it can name the private nested
    // Impl; static so its address stays valid for the stream's lifetime.
    static const pw_stream_events streamEvents = {
        .version = PW_VERSION_STREAM_EVENTS,
        .state_changed = &Impl::onStateChanged,
        .param_changed = &Impl::onParamChanged,
        .process = &Impl::onProcess,
    };

    d->stream = pw_stream_new_simple(
        pw_thread_loop_get_loop(d->loop),
        "ScreenPlay Audio Visualizer",
        props,
        &streamEvents,
        d.get());
    if (d->stream == nullptr) {
        logWarning() << "Failed to create PipeWire stream";
        d->teardown();
        return false;
    }

    // Ask for 32-bit float; leave rate and channel count unset so PipeWire
    // negotiates the native mix format and reports it back in param_changed.
    uint8_t podBuffer[1024];
    spa_pod_builder builder = SPA_POD_BUILDER_INIT(podBuffer, sizeof(podBuffer));
    spa_audio_info_raw rawInfo { };
    rawInfo.format = SPA_AUDIO_FORMAT_F32;
    const spa_pod* params[1];
    params[0] = spa_format_audio_raw_build(&builder, SPA_PARAM_EnumFormat, &rawInfo);

    const int res = pw_stream_connect(
        d->stream,
        PW_DIRECTION_INPUT,
        PW_ID_ANY,
        pw_stream_flags(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS),
        params, 1);
    if (res < 0) {
        logWarning() << "PipeWire stream connect failed:" << spa_strerror(res);
        d->teardown();
        return false;
    }

    // Set before the loop starts so an immediate error state is not overwritten.
    d->running = true;
    if (pw_thread_loop_start(d->loop) < 0) {
        logWarning() << "Failed to start PipeWire thread loop";
        d->teardown();
        return false;
    }

    logInfo() << "PipeWire loopback capture started";
    return true;
}

void AudioCapture::stop()
{
    d->teardown();
    if (d->pwInitialized) {
        pw_deinit();
        d->pwInitialized = false;
    }
}

bool AudioCapture::isRunning() const
{
    return d->running;
}

int AudioCapture::sampleRate() const
{
    return d->sampleRate;
}

int AudioCapture::read(std::vector<float>& out)
{
    if (!d->running)
        return 0;

    std::lock_guard lock(d->mutex);
    if (d->buffer.empty())
        return 0;

    const int count = int(d->buffer.size());
    out.insert(out.end(), d->buffer.begin(), d->buffer.end());
    d->buffer.clear();
    return count;
}

} // namespace ScreenPlaySysInfo
