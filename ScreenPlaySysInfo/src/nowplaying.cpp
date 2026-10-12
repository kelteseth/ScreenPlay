// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "nowplaying.h"

#include <QFile>
#include <QLoggingCategory>
#include <QtConcurrent>

Q_LOGGING_CATEGORY(sysInfoNowPlaying, "screenplay.sysinfo.nowplaying")

using namespace ScreenPlaySysInfo;

NowPlaying::NowPlaying(QObject* parent)
    : QObject(parent)
{
    connect(&m_pollWatcher, &QFutureWatcher<NowPlayingBackend::Snapshot>::finished, this, [this]() {
        apply(m_pollWatcher.result());
    });
    connect(&m_pollTimer, &QTimer::timeout, this, &NowPlaying::poll);
    m_pollTimer.start(m_tickRate);
    poll();
}

NowPlaying::~NowPlaying()
{
    // The worker only touches its own copies, but the watcher must not
    // deliver into a destroyed object.
    m_pollWatcher.disconnect(this);
    m_pollWatcher.waitForFinished();
}

void NowPlaying::setTickRate(int tickRate)
{
    if (m_tickRate == tickRate)
        return;
    m_tickRate = tickRate;
    m_pollTimer.setInterval(m_tickRate);
    emit tickRateChanged(m_tickRate);
}

void NowPlaying::playPause()
{
    sendCommand(NowPlayingBackend::Command::PlayPause);
}

void NowPlaying::next()
{
    sendCommand(NowPlayingBackend::Command::Next);
}

void NowPlaying::previous()
{
    sendCommand(NowPlayingBackend::Command::Previous);
}

void NowPlaying::poll()
{
    // A player that hangs on IPC must not pile up blocked worker threads.
    if (m_pollWatcher.isRunning())
        return;
    m_pollWatcher.setFuture(QtConcurrent::run([previousKey = m_trackKey]() {
        return NowPlayingBackend::read(previousKey);
    }));
}

void NowPlaying::sendCommand(NowPlayingBackend::Command command)
{
    // Fire and forget; the next poll picks up the new state.
    auto future = QtConcurrent::run([command]() {
        if (!NowPlayingBackend::send(command))
            qCWarning(sysInfoNowPlaying) << "Media command failed:" << static_cast<int>(command);
    });
    Q_UNUSED(future)
}

void NowPlaying::apply(const NowPlayingBackend::Snapshot& snapshot)
{
    const QString key = NowPlayingBackend::trackKey(snapshot);
    const bool trackChanged = key != m_trackKey;

    if (!trackChanged && snapshot.available == m_snapshot.available && snapshot.playing == m_snapshot.playing
        && snapshot.canControl == m_snapshot.canControl && snapshot.positionMs == m_snapshot.positionMs
        && snapshot.durationMs == m_snapshot.durationMs)
        return;

    m_trackKey = key;
    // Artwork bytes are only delivered on a track change; keep the file
    // written for the previous poll instead of the empty buffer.
    const QByteArray artwork = snapshot.artwork;
    const QString remoteArt = snapshot.artUrl;
    m_snapshot = snapshot;
    m_snapshot.artwork.clear();
    emit changed();

    if (!trackChanged)
        return;

    if (!remoteArt.isEmpty()) {
        setArtUrl(QUrl(remoteArt));
        return;
    }
    if (artwork.isEmpty() || !m_artDir.isValid()) {
        setArtUrl({ });
        return;
    }
    // A fresh file name per track, so QML's image cache never shows the
    // previous cover.
    const QString path = m_artDir.filePath(QString("art-%1").arg(++m_artCounter));
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(artwork) != artwork.size()) {
        qCWarning(sysInfoNowPlaying) << "Could not write artwork to" << path << file.errorString();
        setArtUrl({ });
        return;
    }
    file.close();
    setArtUrl(QUrl::fromLocalFile(path));
}

void NowPlaying::setArtUrl(const QUrl& url)
{
    if (m_artUrl == url)
        return;
    if (m_artUrl.isLocalFile())
        QFile::remove(m_artUrl.toLocalFile());
    m_artUrl = url;
    emit artUrlChanged();
}

#include "moc_nowplaying.cpp"
