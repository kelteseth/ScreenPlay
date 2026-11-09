// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "nowplayingbackend.h"

#include <QLoggingCategory>
#include <QMutex>
#include <QProcess>

#include <algorithm>
#include <optional>

#import <AppKit/AppKit.h>

Q_LOGGING_CATEGORY(sysInfoNowPlayingMac, "screenplay.sysinfo.nowplaying")

// The system-wide now-playing info (MediaRemote) is private and, since macOS
// 15.4, refuses every caller that is not signed by Apple. So, like other
// desktop widget apps, ask the two big players directly over Apple Events.
// That needs the Automation permission, which macOS asks for on first use
// (NSAppleEventsUsageDescription in ScreenPlay's Info.plist).
namespace ScreenPlaySysInfo::NowPlayingBackend {

namespace {

    struct Player {
        const char* bundleId;
        const char* name;
        bool spotify;
    };

    constexpr Player s_players[] = {
        { "com.spotify.client", "Spotify", true },
        { "com.apple.Music", "Music", false },
    };

    QMutex s_lastPlayerMutex;
    const Player* s_lastPlayer = nullptr;

    // "tell application" launches a player that is not running, so every
    // script is guarded by this check first.
    bool isRunning(const Player& player)
    {
        @autoreleasepool {
            NSString* bundleId = [NSString stringWithUTF8String:player.bundleId];
            return [NSRunningApplication runningApplicationsWithBundleIdentifier:bundleId].count > 0;
        }
    }

    std::optional<QString> runScript(const QString& script)
    {
        QProcess process;
        process.start("/usr/bin/osascript", { "-e", script });
        if (!process.waitForFinished(3000)) {
            process.kill();
            process.waitForFinished();
            qCWarning(sysInfoNowPlayingMac) << "osascript timed out";
            return std::nullopt;
        }
        if (process.exitCode() != 0) {
            // -1743: the user denied Automation access. This repeats every
            // poll, so it stays at debug level.
            qCDebug(sysInfoNowPlayingMac) << "osascript failed:" << process.readAllStandardError().trimmed();
            return std::nullopt;
        }
        return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    }

    // Fields separated by ASCII unit separator, which no track title contains.
    QString stateScript(const Player& player)
    {
        // Music reports the duration in seconds, Spotify in milliseconds; only
        // Spotify has an artwork URL.
        const QString duration = player.spotify ? "(duration of t)" : "((duration of t) * 1000 as integer)";
        const QString artwork = player.spotify ? " & sep & (artwork url of t)" : "";
        return QString(R"(tell application "%1"
set s to player state as text
if s is "stopped" then return s
set t to current track
set sep to character id 31
return s & sep & (name of t) & sep & (artist of t) & sep & (album of t) & sep & ((player position * 1000) as integer) & sep & %2%3
end tell)")
            .arg(player.name, duration, artwork);
    }

    // Music has no artwork URL, only the raw image, which osascript prints as
    // «data PNGf89504E47...» or «data JPEG...».
    QByteArray musicArtwork()
    {
        const auto output = runScript(R"(tell application "Music" to get raw data of artwork 1 of current track)");
        if (!output)
            return {};
        const qsizetype start = output->indexOf(QStringView(u"«data "));
        const qsizetype end = output->lastIndexOf(QChar(u'»'));
        // 6 chars for "«data ", then a 4-char type code.
        if (start < 0 || end < start + 10)
            return {};
        return QByteArray::fromHex(output->mid(start + 10, end - start - 10).toLatin1());
    }

    std::optional<Snapshot> readPlayer(const Player& player)
    {
        if (!isRunning(player))
            return std::nullopt;
        const auto output = runScript(stateScript(player));
        if (!output || *output == "stopped")
            return std::nullopt;
        const QStringList fields = output->split(QChar(31));
        if (fields.size() < 6)
            return std::nullopt;

        Snapshot snapshot;
        snapshot.available = true;
        snapshot.canControl = true;
        snapshot.player = player.name;
        snapshot.playing = fields.at(0) == "playing";
        snapshot.title = fields.at(1);
        snapshot.artist = fields.at(2);
        snapshot.album = fields.at(3);
        snapshot.durationMs = fields.at(5).toLongLong();
        if (snapshot.durationMs > 0)
            snapshot.positionMs = std::clamp<qint64>(fields.at(4).toLongLong(), 0, snapshot.durationMs);
        if (fields.size() > 6)
            snapshot.artUrl = fields.at(6);
        return snapshot;
    }

}

Snapshot read(const QString& previousTrackKey)
{
    std::optional<Snapshot> paused;
    const Player* pausedPlayer = nullptr;
    std::optional<Snapshot> chosen;
    const Player* chosenPlayer = nullptr;
    for (const Player& player : s_players) {
        auto snapshot = readPlayer(player);
        if (!snapshot)
            continue;
        if (snapshot->playing) {
            chosen = snapshot;
            chosenPlayer = &player;
            break;
        }
        if (!paused) {
            paused = snapshot;
            pausedPlayer = &player;
        }
    }
    if (!chosen) {
        chosen = paused;
        chosenPlayer = pausedPlayer;
    }

    {
        QMutexLocker lock(&s_lastPlayerMutex);
        s_lastPlayer = chosenPlayer;
    }
    if (!chosen)
        return {};

    if (!chosenPlayer->spotify && trackKey(*chosen) != previousTrackKey)
        chosen->artwork = musicArtwork();
    return *chosen;
}

bool send(Command command)
{
    const Player* player = nullptr;
    {
        QMutexLocker lock(&s_lastPlayerMutex);
        player = s_lastPlayer;
    }
    if (!player || !isRunning(*player))
        return false;

    QString verb;
    switch (command) {
    case Command::PlayPause:
        verb = "playpause";
        break;
    case Command::Next:
        verb = "next track";
        break;
    case Command::Previous:
        verb = "previous track";
        break;
    }
    return runScript(QString(R"(tell application "%1" to %2)").arg(player->name, verb)).has_value();
}

}
