// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "nowplayingbackend.h"

#include <QHash>
#include <QLoggingCategory>
#include <QRegularExpression>

#include <algorithm>
#include <mutex>

#include <shlobj.h>
#include <shobjidl.h>

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

Q_LOGGING_CATEGORY(sysInfoNowPlayingWin, "screenplay.sysinfo.nowplaying")

namespace ScreenPlaySysInfo::NowPlayingBackend {

using namespace winrt::Windows::Media::Control;
using winrt::Windows::Storage::Streams::Buffer;
using winrt::Windows::Storage::Streams::InputStreamOptions;

namespace {

    // The caller runs on QThreadPool threads. .get() on a WinRT async is not
    // allowed on an STA, and Qt's GUI thread is one, hence the worker and an
    // explicit MTA here.
    void ensureApartment()
    {
        thread_local bool initialized = false;
        if (initialized)
            return;
        try {
            winrt::init_apartment(winrt::apartment_type::multi_threaded);
        } catch (const winrt::hresult_error&) {
            // Already initialised as STA by someone else: calls still work,
            // they just get marshalled.
        }
        initialized = true;
    }

    // RequestAsync is the slow part of a poll; the manager is agile, so one
    // instance serves every pool thread.
    GlobalSystemMediaTransportControlsSessionManager sessionManager()
    {
        static std::mutex mutex;
        static GlobalSystemMediaTransportControlsSessionManager manager { nullptr };
        std::scoped_lock lock(mutex);
        if (!manager)
            manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
        return manager;
    }

    QString toQString(const winrt::hstring& value)
    {
        return QString::fromWCharArray(value.c_str(), static_cast<qsizetype>(value.size()));
    }

    // The Start menu name of an installed app, e.g. "Firefox" for the hash
    // Firefox registers as its AppUserModelID.
    QString shellDisplayName(const winrt::hstring& appUserModelId)
    {
        winrt::com_ptr<IShellItem> item;
        if (FAILED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder, 0, appUserModelId.c_str(), IID_PPV_ARGS(item.put()))))
            return { };
        PWSTR name = nullptr;
        if (FAILED(item->GetDisplayName(SIGDN_NORMALDISPLAY, &name)) || !name)
            return { };
        const QString result = QString::fromWCharArray(name);
        CoTaskMemFree(name);
        return result;
    }

    // AppUserModelIDs come as "Spotify.exe",
    // "SpotifyAB.SpotifyMusic_zpdnekdrzrea0!Spotify" or, for Chromium
    // browsers, "Brave.M3LLPVRGJRZAH4CKTLAEDO43OM". The shell knows the real
    // name of anything installed; the string surgery is only the fallback.
    QString playerName(const winrt::hstring& appUserModelId)
    {
        static std::mutex mutex;
        static QHash<QString, QString> cache;
        const QString id = toQString(appUserModelId);
        {
            std::scoped_lock lock(mutex);
            if (const auto it = cache.constFind(id); it != cache.cend())
                return *it;
        }

        QString name = shellDisplayName(appUserModelId);
        if (name.isEmpty()) {
            name = id;
            if (const qsizetype bang = name.lastIndexOf('!'); bang >= 0)
                name = name.mid(bang + 1);
            if (name.endsWith(".exe", Qt::CaseInsensitive))
                name.chop(4);
            static const QRegularExpression hash("^[A-Z0-9]{16,}$");
            const QStringList parts = name.split('.', Qt::SkipEmptyParts);
            if (parts.size() > 1 && hash.match(parts.constLast()).hasMatch())
                name = parts.constFirst();
            else if (!parts.isEmpty())
                name = parts.constLast();
            if (hash.match(name).hasMatch())
                name.clear();
        }

        std::scoped_lock lock(mutex);
        cache.insert(id, name);
        return name;
    }

    QByteArray readThumbnail(const winrt::Windows::Storage::Streams::IRandomAccessStreamReference& reference)
    {
        if (!reference)
            return { };
        const auto stream = reference.OpenReadAsync().get();
        const auto size = static_cast<uint32_t>(stream.Size());
        if (size == 0)
            return { };
        Buffer buffer(size);
        const auto filled = stream.ReadAsync(buffer, size, InputStreamOptions::None).get();
        return QByteArray(reinterpret_cast<const char*>(filled.data()), static_cast<qsizetype>(filled.Length()));
    }

}

Snapshot read(const QString& previousTrackKey)
{
    ensureApartment();
    Snapshot snapshot;
    try {
        const auto manager = sessionManager();
        if (!manager)
            return snapshot;
        const auto session = manager.GetCurrentSession();
        if (!session)
            return snapshot;

        const auto properties = session.TryGetMediaPropertiesAsync().get();
        const auto playback = session.GetPlaybackInfo();
        const auto timeline = session.GetTimelineProperties();

        snapshot.available = true;
        snapshot.player = playerName(session.SourceAppUserModelId());
        snapshot.title = toQString(properties.Title());
        snapshot.artist = toQString(properties.Artist());
        snapshot.album = toQString(properties.AlbumTitle());
        snapshot.playing = playback.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing;
        const auto controls = playback.Controls();
        snapshot.canControl = controls.IsPlayPauseToggleEnabled() || controls.IsNextEnabled() || controls.IsPreviousEnabled();

        using std::chrono::duration_cast;
        using std::chrono::milliseconds;
        const auto length = timeline.EndTime() - timeline.StartTime();
        if (length.count() > 0) {
            snapshot.durationMs = duration_cast<milliseconds>(length).count();
            // Players only refresh the timeline every few seconds or on a
            // seek, so extrapolate from when it was last updated.
            auto position = timeline.Position() - timeline.StartTime();
            if (snapshot.playing)
                position += winrt::clock::now() - timeline.LastUpdatedTime();
            snapshot.positionMs = std::clamp<qint64>(duration_cast<milliseconds>(position).count(), 0, snapshot.durationMs);
        }

        if (trackKey(snapshot) != previousTrackKey)
            snapshot.artwork = readThumbnail(properties.Thumbnail());
    } catch (const winrt::hresult_error& error) {
        qCWarning(sysInfoNowPlayingWin) << "Reading the media session failed:" << toQString(error.message());
        return { };
    }
    return snapshot;
}

bool send(Command command)
{
    ensureApartment();
    try {
        const auto manager = sessionManager();
        if (!manager)
            return false;
        const auto session = manager.GetCurrentSession();
        if (!session)
            return false;
        switch (command) {
        case Command::PlayPause:
            return session.TryTogglePlayPauseAsync().get();
        case Command::Next:
            return session.TrySkipNextAsync().get();
        case Command::Previous:
            return session.TrySkipPreviousAsync().get();
        }
    } catch (const winrt::hresult_error& error) {
        qCWarning(sysInfoNowPlayingWin) << "Media command failed:" << toQString(error.message());
    }
    return false;
}

}
