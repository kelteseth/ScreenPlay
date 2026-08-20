// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "audiocapture.h"

#include <QLoggingCategory>

#include <audioclient.h>
#include <mmdeviceapi.h>

Q_LOGGING_CATEGORY(audioCapture, "screenplay.audio.capture")

namespace ScreenPlayAudio {

namespace {
    // WASAPI hands us floats for a typical shared-mode mix format, but we stay
    // defensive and also handle 16-bit PCM. Everything is downmixed to mono.
    bool isFloatFormat(const WAVEFORMATEX* fmt)
    {
        if (fmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT)
            return true;
        if (fmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
            const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(fmt);
            return ext->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT;
        }
        return false;
    }
}

struct AudioCapture::Impl {
    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX* mixFormat = nullptr;
    bool comInitialized = false;
    bool running = false;
    int sampleRate = 0;
    int channels = 0;
    bool isFloat = false;

    void release()
    {
        if (client && running)
            client->Stop();
        running = false;
        if (capture) {
            capture->Release();
            capture = nullptr;
        }
        if (client) {
            client->Release();
            client = nullptr;
        }
        if (mixFormat) {
            CoTaskMemFree(mixFormat);
            mixFormat = nullptr;
        }
        if (device) {
            device->Release();
            device = nullptr;
        }
        if (enumerator) {
            enumerator->Release();
            enumerator = nullptr;
        }
    }
};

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

    // The wallpaper/widget process may or may not have COM up already; be
    // tolerant of an existing apartment.
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    d->comInitialized = SUCCEEDED(hr);
    if (hr == RPC_E_CHANGED_MODE)
        d->comInitialized = false; // already initialized elsewhere, don't uninit

    hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&d->enumerator));
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "Failed to create device enumerator" << Qt::hex << hr;
        d->release();
        return false;
    }

    hr = d->enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &d->device);
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "No default render endpoint" << Qt::hex << hr;
        d->release();
        return false;
    }

    hr = d->device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
        reinterpret_cast<void**>(&d->client));
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "Failed to activate audio client" << Qt::hex << hr;
        d->release();
        return false;
    }

    hr = d->client->GetMixFormat(&d->mixFormat);
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "GetMixFormat failed" << Qt::hex << hr;
        d->release();
        return false;
    }

    d->sampleRate = int(d->mixFormat->nSamplesPerSec);
    d->channels = int(d->mixFormat->nChannels);
    d->isFloat = isFloatFormat(d->mixFormat);

    // 200 ms of buffer is plenty for a 60 fps poll and keeps latency low.
    const REFERENCE_TIME bufferDuration = 2'000'000; // 100-ns units
    hr = d->client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
        bufferDuration, 0, d->mixFormat, nullptr);
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "Audio client Initialize failed" << Qt::hex << hr;
        d->release();
        return false;
    }

    hr = d->client->GetService(__uuidof(IAudioCaptureClient),
        reinterpret_cast<void**>(&d->capture));
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "GetService(IAudioCaptureClient) failed" << Qt::hex << hr;
        d->release();
        return false;
    }

    hr = d->client->Start();
    if (FAILED(hr)) {
        qCWarning(audioCapture) << "Audio client Start failed" << Qt::hex << hr;
        d->release();
        return false;
    }

    d->running = true;
    qCInfo(audioCapture) << "Loopback capture started" << d->sampleRate << "Hz" << d->channels << "ch"
                         << (d->isFloat ? "float" : "pcm16");
    return true;
}

void AudioCapture::stop()
{
    d->release();
    if (d->comInitialized) {
        CoUninitialize();
        d->comInitialized = false;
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
    if (!d->running || !d->capture)
        return 0;

    int total = 0;
    UINT32 packetLength = 0;
    HRESULT hr = d->capture->GetNextPacketSize(&packetLength);
    if (hr == AUDCLNT_E_DEVICE_INVALIDATED) {
        // Default device changed (e.g. headphones plugged in). Reopen.
        qCInfo(audioCapture) << "Endpoint invalidated, restarting capture";
        stop();
        start();
        return 0;
    }

    while (SUCCEEDED(hr) && packetLength > 0) {
        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        if (FAILED(d->capture->GetBuffer(&data, &frames, &flags, nullptr, nullptr)))
            break;

        const int ch = d->channels > 0 ? d->channels : 1;
        if (flags & AUDCLNT_BUFFERFLAGS_SILENT) {
            out.insert(out.end(), frames, 0.0f);
            total += int(frames);
        } else if (d->isFloat) {
            const auto* src = reinterpret_cast<const float*>(data);
            for (UINT32 f = 0; f < frames; ++f) {
                float sum = 0.0f;
                for (int c = 0; c < ch; ++c)
                    sum += src[f * ch + c];
                out.push_back(sum / float(ch));
                ++total;
            }
        } else {
            const auto* src = reinterpret_cast<const int16_t*>(data);
            for (UINT32 f = 0; f < frames; ++f) {
                int sum = 0;
                for (int c = 0; c < ch; ++c)
                    sum += src[f * ch + c];
                out.push_back(float(sum) / (float(ch) * 32768.0f));
                ++total;
            }
        }

        d->capture->ReleaseBuffer(frames);
        hr = d->capture->GetNextPacketSize(&packetLength);
    }
    return total;
}

} // namespace ScreenPlayAudio
