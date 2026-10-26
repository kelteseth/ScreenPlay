// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QObject>
#include <QString>

#include <atomic>
#include <functional>
#include <future>
#include <memory>
#include <thread>

#include "phoneaudiostream.h"

struct mqueue;

/*!
    \class SipEngine
    \inmodule ScreenPlayIntegrations
    \brief A SIP phone line: registers at a FRITZ!Box as one of its IP phones,
           and makes and takes one call at a time with G.722 (HD voice) or
           G.711 audio and DTMF tones.

    libre does the SIP and RTP work in its own event loop, which runs on a
    thread of this class. Calls from the Qt side are queued to that thread and
    its events come back as queued signals; libre's objects are only ever
    touched on its thread. Audio crosses in two fifos of 16 kHz samples.
*/
class SipEngine : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    struct Account {
        // An IP address: libre runs without a DNS client.
        QString registrar;
        quint16 port = 5060;
        QString username;
        QString password;
        QString displayName;
    };

    explicit SipEngine(QObject* parent = nullptr);
    ~SipEngine() override;

    // Filled by the microphone, sent every 20 ms during a call.
    AudioFifo& microphone() { return m_microphone; }
    // Filled from the network, read by the speaker.
    AudioFifo& speaker() { return m_speaker; }
    bool muted() const { return m_muted; }
    void setMuted(bool muted) { m_muted = muted; }

    void registerAccount(const Account& account);
    void unregister();
    void dial(const QString& number);
    void answer();
    void hangup();
    void sendDigit(QChar digit);

    // The libre side of the line, only ever used on the SIP thread.
    struct Line;

signals:
    void registrationChanged(bool registered, int status, const QString& reason);
    void incomingCall(const QString& number, const QString& name);
    void remoteRinging();
    void callConnected();
    void callEnded(int status, const QString& reason);

private:
    void post(std::function<void(Line&)> task);
    void run(std::promise<int> ready);
    static void onQueue(int id, void* data, void* arg);

private:
    AudioFifo m_microphone;
    AudioFifo m_speaker;
    std::atomic<bool> m_muted = false;
    std::unique_ptr<Line> m_line;
    mqueue* m_queue = nullptr;
    std::thread m_thread;
};
