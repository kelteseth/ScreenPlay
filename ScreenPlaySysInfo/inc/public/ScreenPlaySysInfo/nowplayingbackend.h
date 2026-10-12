// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QByteArray>
#include <QString>

// Per-OS readers behind the NowPlaying QML type, one backend file each:
// nowplaying_win.cpp (Global System Media Transport Controls), nowplaying_mac.mm
// (Music and Spotify over Apple Events) and nowplaying_linux.cpp (MPRIS over
// D-Bus). Unlike systemmetrics.h these use Qt types: the Godot GDExtension has
// no use for them, and Linux needs QtDBus anyway.
//
// Every function blocks on IPC with the media player, so NowPlaying only calls
// them from a worker thread.
namespace ScreenPlaySysInfo::NowPlayingBackend {

struct Snapshot {
    bool available = false;
    QString player;
    QString title;
    QString artist;
    QString album;
    bool playing = false;
    bool canControl = false;
    qint64 positionMs = -1;
    qint64 durationMs = -1;
    // A URL the player hands out (MPRIS, Spotify). Takes precedence over artwork.
    QString artUrl;
    // Encoded image bytes (Windows, Apple Music).
    QByteArray artwork;
};

enum class Command {
    PlayPause,
    Next,
    Previous,
};

inline QString trackKey(const Snapshot& snapshot)
{
    return snapshot.player + '\n' + snapshot.title + '\n' + snapshot.artist + '\n' + snapshot.album;
}

// Artwork is only read when trackKey() differs from previousTrackKey, because
// fetching it is by far the most expensive part of a poll.
Snapshot read(const QString& previousTrackKey);
bool send(Command command);

} // namespace ScreenPlaySysInfo::NowPlayingBackend
