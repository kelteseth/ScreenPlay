// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "audiocapture.h"

#include <QLoggingCategory>

#import <AudioToolbox/AudioToolbox.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <CoreAudio/CATapDescription.h>
#import <CoreAudio/CoreAudio.h>
#import <Foundation/Foundation.h>

#include <algorithm>
#include <atomic>
#include <cstdint>

Q_LOGGING_CATEGORY(audioCapture, "screenplay.audio.capture")

namespace ScreenPlayAudio {

namespace {

    // macOS has no direct equivalent of WASAPI loopback. Since 14.2 Core Audio can
    // create a "process tap" over the system mixdown, which we then pull through a
    // private aggregate device. Unlike ScreenCaptureKit this needs no screen
    // recording permission and shows no recording indicator - it only asks for the
    // audio recording permission (NSAudioCaptureUsageDescription) once.

    // Single producer (the Core Audio IO thread) / single consumer (the Qt timer in
    // AudioVisualizer) ring buffer. The IO proc must never block, so both sides only
    // exchange atomic indices instead of taking a lock.
    class SampleRing {
    public:
        void push(const float* samples, int count)
        {
            if (count <= 0)
                return;
            const uint64_t write = m_write.load(std::memory_order_relaxed);
            for (int i = 0; i < count; ++i)
                m_data[(write + uint64_t(i)) & kMask] = samples[i];
            m_write.store(write + uint64_t(count), std::memory_order_release);
        }

        int pop(std::vector<float>& out)
        {
            const uint64_t write = m_write.load(std::memory_order_acquire);
            uint64_t read = m_read.load(std::memory_order_relaxed);
            if (write <= read)
                return 0;

            uint64_t available = write - read;
            if (available > kCapacity) {
                // The consumer fell behind (paused wallpaper, stalled frame). Drop
                // everything but the newest window instead of replaying stale audio.
                read = write - kCapacity;
                available = kCapacity;
            }
            for (uint64_t i = 0; i < available; ++i)
                out.push_back(m_data[(read + i) & kMask]);
            m_read.store(write, std::memory_order_relaxed);
            return int(available);
        }

        void reset()
        {
            m_write.store(0, std::memory_order_relaxed);
            m_read.store(0, std::memory_order_relaxed);
        }

    private:
        static constexpr uint64_t kCapacity = 1 << 15; // ~0.68 s at 48 kHz
        static constexpr uint64_t kMask = kCapacity - 1;

        std::vector<float> m_data = std::vector<float>(kCapacity, 0.0f);
        std::atomic<uint64_t> m_write { 0 };
        std::atomic<uint64_t> m_read { 0 };
    };

    AudioObjectID defaultOutputDevice()
    {
        AudioObjectPropertyAddress address {
            kAudioHardwarePropertyDefaultOutputDevice,
            kAudioObjectPropertyScopeGlobal,
            kAudioObjectPropertyElementMain
        };
        AudioObjectID device = kAudioObjectUnknown;
        UInt32 size = sizeof(device);
        if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &address, 0, nullptr, &size, &device) != noErr)
            return kAudioObjectUnknown;
        return device;
    }

    NSString* deviceUID(AudioObjectID device)
    {
        if (device == kAudioObjectUnknown)
            return nil;

        AudioObjectPropertyAddress address {
            kAudioDevicePropertyDeviceUID,
            kAudioObjectPropertyScopeGlobal,
            kAudioObjectPropertyElementMain
        };
        CFStringRef uid = nullptr;
        UInt32 size = sizeof(uid);
        if (AudioObjectGetPropertyData(device, &address, 0, nullptr, &size, &uid) != noErr)
            return nil;
        return (__bridge_transfer NSString*)uid;
    }

    constexpr AudioObjectPropertyAddress kDefaultOutputAddress {
        kAudioHardwarePropertyDefaultOutputDevice,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };

} // namespace

struct AudioCapture::Impl {
    AudioObjectID tap = kAudioObjectUnknown;
    AudioObjectID aggregate = kAudioObjectUnknown;
    AudioDeviceIOProcID ioProc = nullptr;
    dispatch_queue_t queue = nullptr;
    AudioObjectPropertyListenerBlock deviceListener = nil;

    bool running = false;
    int sampleRate = 0;
    std::atomic<bool> outputDeviceChanged { false };

    SampleRing ring;
    std::vector<float> mono; // IO thread scratch, kept to avoid per-frame allocations

    bool open() API_AVAILABLE(macos(14.2));
    void close() API_AVAILABLE(macos(14.2));
    void appendMono(const AudioBufferList* list);
};

// Downmixes one IO proc buffer list to mono and pushes it into the ring. Taps
// hand out 32 bit float, but may do so interleaved or one buffer per channel,
// so handle both layouts.
void AudioCapture::Impl::appendMono(const AudioBufferList* list)
{
    if (!list || list->mNumberBuffers == 0)
        return;

    if (list->mNumberBuffers > 1) {
        // Non interleaved: one buffer per channel.
        const UInt32 frames = list->mBuffers[0].mDataByteSize / sizeof(float);
        if (frames == 0)
            return;
        mono.assign(frames, 0.0f);
        UInt32 channels = 0;
        for (UInt32 b = 0; b < list->mNumberBuffers; ++b) {
            const auto* src = static_cast<const float*>(list->mBuffers[b].mData);
            if (!src || list->mBuffers[b].mDataByteSize / sizeof(float) < frames)
                continue;
            for (UInt32 f = 0; f < frames; ++f)
                mono[f] += src[f];
            ++channels;
        }
        if (channels > 1) {
            for (auto& value : mono)
                value /= float(channels);
        }
        ring.push(mono.data(), int(frames));
        return;
    }

    const AudioBuffer& buffer = list->mBuffers[0];
    const auto* src = static_cast<const float*>(buffer.mData);
    const UInt32 channels = std::max<UInt32>(1, buffer.mNumberChannels);
    const UInt32 frames = buffer.mDataByteSize / sizeof(float) / channels;
    if (!src || frames == 0)
        return;

    mono.assign(frames, 0.0f);
    for (UInt32 f = 0; f < frames; ++f) {
        float sum = 0.0f;
        for (UInt32 c = 0; c < channels; ++c)
            sum += src[f * channels + c];
        mono[f] = sum / float(channels);
    }
    ring.push(mono.data(), int(frames));
}

bool AudioCapture::Impl::open()
{
    NSString* outputUID = deviceUID(defaultOutputDevice());
    if (outputUID.length == 0) {
        qCWarning(audioCapture) << "No default output device to tap";
        return false;
    }

    // An empty exclude list means "everything the system plays", which includes
    // our own video wallpapers - same behaviour as WASAPI loopback on Windows.
    CATapDescription* tapDescription = [[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:@[]];
    tapDescription.name = @"ScreenPlay System Audio";
    // Keep the audio audible: a tap defaults to passing through, but be explicit
    // so a future default change cannot silence the user's speakers.
    tapDescription.muteBehavior = CATapUnmuted;
    // Private taps are only visible to this process and do not show up as a
    // device in the sound settings.
    tapDescription.privateTap = YES;

    OSStatus status = AudioHardwareCreateProcessTap(tapDescription, &tap);
    if (status != noErr) {
        qCWarning(audioCapture) << "Could not create the system audio tap, status" << status
                                << "- ScreenPlay needs the audio recording permission in "
                                   "System Settings > Privacy & Security";
        tap = kAudioObjectUnknown;
        return false;
    }

    AudioObjectPropertyAddress formatAddress {
        kAudioTapPropertyFormat,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    AudioStreamBasicDescription streamFormat { };
    UInt32 formatSize = sizeof(streamFormat);
    if (AudioObjectGetPropertyData(tap, &formatAddress, 0, nullptr, &formatSize, &streamFormat) == noErr
        && streamFormat.mSampleRate > 0) {
        sampleRate = int(streamFormat.mSampleRate);
    } else {
        sampleRate = 48000;
    }

    NSDictionary* aggregateDescription = @{
        @kAudioAggregateDeviceNameKey : @"ScreenPlay Loopback",
        @kAudioAggregateDeviceUIDKey : [[NSUUID UUID] UUIDString],
        @kAudioAggregateDeviceMainSubDeviceKey : outputUID,
        @kAudioAggregateDeviceIsPrivateKey : @YES,
        @kAudioAggregateDeviceIsStackedKey : @NO,
        @kAudioAggregateDeviceTapAutoStartKey : @YES,
        @kAudioAggregateDeviceSubDeviceListKey : @[ @{@kAudioSubDeviceUIDKey : outputUID} ],
        @kAudioAggregateDeviceTapListKey : @[ @{
            @kAudioSubTapDriftCompensationKey : @YES,
            @kAudioSubTapUIDKey : tapDescription.UUID.UUIDString
        } ],
    };

    status = AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)aggregateDescription, &aggregate);
    if (status != noErr) {
        qCWarning(audioCapture) << "Could not create the loopback aggregate device, status" << status;
        aggregate = kAudioObjectUnknown;
        close();
        return false;
    }

    queue = dispatch_queue_create("app.screenplay.audio.capture", DISPATCH_QUEUE_SERIAL);
    status = AudioDeviceCreateIOProcIDWithBlock(&ioProc, aggregate, queue,
        ^(const AudioTimeStamp*, const AudioBufferList* input, const AudioTimeStamp*, AudioBufferList*, const AudioTimeStamp*) {
            appendMono(input);
        });
    if (status != noErr) {
        qCWarning(audioCapture) << "Could not install the capture IO proc, status" << status;
        ioProc = nullptr;
        close();
        return false;
    }

    status = AudioDeviceStart(aggregate, ioProc);
    if (status != noErr) {
        qCWarning(audioCapture) << "Could not start the loopback aggregate device, status" << status;
        close();
        return false;
    }

    // Plugging in headphones swaps the default output device. The tap follows
    // the system mix, but the aggregate device still points at the old endpoint,
    // so rebuild the whole chain on the next read().
    outputDeviceChanged.store(false, std::memory_order_relaxed);
    deviceListener = ^(UInt32, const AudioObjectPropertyAddress*) {
        outputDeviceChanged.store(true, std::memory_order_relaxed);
    };
    AudioObjectAddPropertyListenerBlock(kAudioObjectSystemObject, &kDefaultOutputAddress, queue, deviceListener);

    running = true;
    qCInfo(audioCapture) << "System audio tap started" << sampleRate << "Hz";
    return true;
}

void AudioCapture::Impl::close()
{
    if (deviceListener) {
        AudioObjectRemovePropertyListenerBlock(kAudioObjectSystemObject, &kDefaultOutputAddress, queue, deviceListener);
        deviceListener = nil;
    }
    if (aggregate != kAudioObjectUnknown && ioProc) {
        AudioDeviceStop(aggregate, ioProc);
        AudioDeviceDestroyIOProcID(aggregate, ioProc);
    }
    ioProc = nullptr;
    if (aggregate != kAudioObjectUnknown) {
        AudioHardwareDestroyAggregateDevice(aggregate);
        aggregate = kAudioObjectUnknown;
    }
    if (tap != kAudioObjectUnknown) {
        AudioHardwareDestroyProcessTap(tap);
        tap = kAudioObjectUnknown;
    }
    queue = nullptr;
    running = false;
    sampleRate = 0;
    ring.reset();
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

    if (@available(macOS 14.2, *))
        return d->open();

    qCWarning(audioCapture) << "System audio capture needs macOS 14.2 or newer";
    return false;
}

void AudioCapture::stop()
{
    if (@available(macOS 14.2, *))
        d->close();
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

    if (d->outputDeviceChanged.exchange(false, std::memory_order_relaxed)) {
        qCInfo(audioCapture) << "Default output device changed, restarting capture";
        stop();
        start();
        return 0;
    }

    return d->ring.pop(out);
}

} // namespace ScreenPlayAudio
