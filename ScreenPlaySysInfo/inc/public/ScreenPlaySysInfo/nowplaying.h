// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QFutureWatcher>
#include <QObject>
#include <QQmlEngine>
#include <QTemporaryDir>
#include <QTimer>
#include <QUrl>

#include "nowplayingbackend.h"

// The track the system is currently playing, and play/pause/next/previous
// for it. available is false when no player reports a session.
class NowPlaying : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available NOTIFY changed FINAL)
    Q_PROPERTY(QString player READ player NOTIFY changed FINAL)
    Q_PROPERTY(QString title READ title NOTIFY changed FINAL)
    Q_PROPERTY(QString artist READ artist NOTIFY changed FINAL)
    Q_PROPERTY(QString album READ album NOTIFY changed FINAL)
    Q_PROPERTY(bool playing READ playing NOTIFY changed FINAL)
    Q_PROPERTY(bool canControl READ canControl NOTIFY changed FINAL)
    Q_PROPERTY(qint64 position READ position NOTIFY changed FINAL)
    Q_PROPERTY(qint64 duration READ duration NOTIFY changed FINAL)
    Q_PROPERTY(QUrl artUrl READ artUrl NOTIFY artUrlChanged FINAL)
    Q_PROPERTY(int tickRate READ tickRate WRITE setTickRate NOTIFY tickRateChanged FINAL)
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    explicit NowPlaying(QObject* parent = nullptr);
    ~NowPlaying() override;

    bool available() const { return m_snapshot.available; }
    QString player() const { return m_snapshot.player; }
    QString title() const { return m_snapshot.title; }
    QString artist() const { return m_snapshot.artist; }
    QString album() const { return m_snapshot.album; }
    bool playing() const { return m_snapshot.playing; }
    bool canControl() const { return m_snapshot.canControl; }
    qint64 position() const { return m_snapshot.positionMs; }
    qint64 duration() const { return m_snapshot.durationMs; }
    QUrl artUrl() const { return m_artUrl; }
    int tickRate() const { return m_tickRate; }

    void setTickRate(int tickRate);

    Q_INVOKABLE void playPause();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();

signals:
    void changed();
    void artUrlChanged();
    void tickRateChanged(int tickRate);

private:
    void poll();
    void apply(const ScreenPlaySysInfo::NowPlayingBackend::Snapshot& snapshot);
    void sendCommand(ScreenPlaySysInfo::NowPlayingBackend::Command command);
    void setArtUrl(const QUrl& url);

private:
    ScreenPlaySysInfo::NowPlayingBackend::Snapshot m_snapshot;
    QString m_trackKey;
    QUrl m_artUrl;
    QTemporaryDir m_artDir;
    int m_artCounter = 0;
    int m_tickRate = 1000;
    QTimer m_pollTimer;
    QFutureWatcher<ScreenPlaySysInfo::NowPlayingBackend::Snapshot> m_pollWatcher;
};
