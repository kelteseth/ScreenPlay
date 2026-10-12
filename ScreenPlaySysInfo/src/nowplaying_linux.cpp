// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "nowplayingbackend.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusVariant>
#include <QLoggingCategory>
#include <QMutex>
#include <QVariantMap>

#include <algorithm>

Q_LOGGING_CATEGORY(sysInfoNowPlayingLinux, "screenplay.sysinfo.nowplaying")

namespace ScreenPlaySysInfo::NowPlayingBackend {

namespace {

    const QString mprisPrefix = QStringLiteral("org.mpris.MediaPlayer2.");
    const QString mprisPath = QStringLiteral("/org/mpris/MediaPlayer2");
    const QString playerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");
    const QString propertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");
    constexpr int callTimeoutMs = 500;

    // The player read() picked, so a button press controls what the widget shows.
    QMutex s_lastPlayerMutex;
    QString s_lastPlayer;

    QVariant property(const QDBusConnection& bus, const QString& service, const QString& interface, const QString& name)
    {
        QDBusMessage call = QDBusMessage::createMethodCall(service, mprisPath, propertiesInterface, "Get");
        call << interface << name;
        const QDBusMessage reply = bus.call(call, QDBus::Block, callTimeoutMs);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return { };
        return reply.arguments().constFirst().value<QDBusVariant>().variant();
    }

    QVariantMap toMap(const QVariant& value)
    {
        if (value.canConvert<QDBusArgument>())
            return qdbus_cast<QVariantMap>(value.value<QDBusArgument>());
        return value.toMap();
    }

    // Prefer a player that is actually playing, then a paused one, so a
    // browser tab idling in the background does not hide the music player.
    QString pickPlayer(const QDBusConnection& bus)
    {
        const auto names = bus.interface()->registeredServiceNames();
        if (!names.isValid())
            return { };
        QString paused;
        QString any;
        for (const QString& name : names.value()) {
            if (!name.startsWith(mprisPrefix))
                continue;
            const QString status = property(bus, name, playerInterface, "PlaybackStatus").toString();
            if (status == "Playing")
                return name;
            if (status == "Paused" && paused.isEmpty())
                paused = name;
            if (any.isEmpty())
                any = name;
        }
        return paused.isEmpty() ? any : paused;
    }

}

Snapshot read(const QString& previousTrackKey)
{
    Q_UNUSED(previousTrackKey)
    Snapshot snapshot;
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return snapshot;

    const QString service = pickPlayer(bus);
    {
        QMutexLocker lock(&s_lastPlayerMutex);
        s_lastPlayer = service;
    }
    if (service.isEmpty())
        return snapshot;

    QDBusMessage call = QDBusMessage::createMethodCall(service, mprisPath, propertiesInterface, "GetAll");
    call << playerInterface;
    const QDBusMessage reply = bus.call(call, QDBus::Block, callTimeoutMs);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        qCWarning(sysInfoNowPlayingLinux) << "GetAll failed for" << service << reply.errorMessage();
        return snapshot;
    }
    const QVariantMap player = toMap(reply.arguments().constFirst());
    const QVariantMap metadata = toMap(player.value("Metadata"));

    snapshot.available = true;
    snapshot.player = property(bus, service, "org.mpris.MediaPlayer2", "Identity").toString();
    if (snapshot.player.isEmpty())
        snapshot.player = service.mid(mprisPrefix.size()).section('.', 0, 0);
    snapshot.title = metadata.value("xesam:title").toString();
    snapshot.artist = metadata.value("xesam:artist").toStringList().join(", ");
    snapshot.album = metadata.value("xesam:album").toString();
    snapshot.artUrl = metadata.value("mpris:artUrl").toString();
    snapshot.playing = player.value("PlaybackStatus").toString() == "Playing";
    snapshot.canControl = player.value("CanControl", true).toBool();
    // MPRIS reports microseconds.
    const qint64 lengthUs = metadata.value("mpris:length").toLongLong();
    if (lengthUs > 0) {
        snapshot.durationMs = lengthUs / 1000;
        // Position is not in GetAll for every player, and never sends change
        // signals, so ask for it directly.
        const QVariant position = property(bus, service, playerInterface, "Position");
        if (position.isValid())
            snapshot.positionMs = std::clamp<qint64>(position.toLongLong() / 1000, 0, snapshot.durationMs);
    }
    return snapshot;
}

bool send(Command command)
{
    QString service;
    {
        QMutexLocker lock(&s_lastPlayerMutex);
        service = s_lastPlayer;
    }
    const QDBusConnection bus = QDBusConnection::sessionBus();
    if (service.isEmpty() || !bus.isConnected())
        return false;

    QString method;
    switch (command) {
    case Command::PlayPause:
        method = "PlayPause";
        break;
    case Command::Next:
        method = "Next";
        break;
    case Command::Previous:
        method = "Previous";
        break;
    }
    const QDBusMessage call = QDBusMessage::createMethodCall(service, mprisPath, playerInterface, method);
    const QDBusMessage reply = bus.call(call, QDBus::Block, callTimeoutMs);
    if (reply.type() == QDBusMessage::ErrorMessage) {
        qCWarning(sysInfoNowPlayingLinux) << method << "failed for" << service << reply.errorMessage();
        return false;
    }
    return true;
}

}
