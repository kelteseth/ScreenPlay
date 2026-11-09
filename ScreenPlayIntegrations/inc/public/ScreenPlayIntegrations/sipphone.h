// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QTimer>

#include <memory>

class MicStream;
class QAudioSink;
class QAudioSource;
class QIODevice;
class SipEngine;
class SpeakerStream;

/*!
    \class SipPhone
    \inmodule ScreenPlayIntegrations
    \brief This computer as an IP phone of a FRITZ!Box.

    It rings for calls to the phone's numbers and calls out over the box's
    line, with the microphone and speaker picked in ScreenPlay ▸ Settings ▸
    Phone (PhoneAudio).

    The phone is set up in ScreenPlay ▸ Settings ▸ Accounts on a FRITZ!Box
    account: one of the box's IP phones and its password.
*/
class SipPhone : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    Q_PROPERTY(QString accountId READ accountId WRITE setAccountId NOTIFY accountIdChanged FINAL)
    Q_PROPERTY(LineState lineState READ lineState NOTIFY lineStateChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)
    // The IP phone's name and internal number on the box, like "**620".
    Q_PROPERTY(QString phoneName READ phoneName NOTIFY phoneChanged FINAL)
    Q_PROPERTY(QString phoneNumber READ phoneNumber NOTIFY phoneChanged FINAL)
    Q_PROPERTY(CallState callState READ callState NOTIFY callChanged FINAL)
    Q_PROPERTY(QString remoteNumber READ remoteNumber NOTIFY callChanged FINAL)
    // The name the box sends along, usually from its phone book.
    Q_PROPERTY(QString remoteName READ remoteName NOTIFY callChanged FINAL)
    Q_PROPERTY(QDateTime connectedSince READ connectedSince NOTIFY callChanged FINAL)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged FINAL)
    // 0 to 1: our microphone and the other side's voice.
    Q_PROPERTY(qreal micLevel READ micLevel NOTIFY levelsChanged FINAL)
    Q_PROPERTY(qreal speakerLevel READ speakerLevel NOTIFY levelsChanged FINAL)
    Q_PROPERTY(bool ringtone READ ringtone WRITE setRingtone NOTIFY ringtoneChanged FINAL)
    // Why the microphone or speaker could not be opened.
    Q_PROPERTY(QString audioErrorString READ audioErrorString NOTIFY audioErrorStringChanged FINAL)

public:
    /*!
        \brief Whether the box knows this phone, so calls can come in and go
               out.
    */
    enum class LineState {
        // No FRITZ!Box account, or several and none picked.
        NoAccount,
        // The account has no IP phone set up.
        NoPhone,
        Registering,
        Registered,
        // The box refused the phone or did not answer; it keeps trying.
        Failed,
    };
    Q_ENUM(LineState)

    /*!
        \brief The one call this phone can have at a time.
    */
    enum class CallState {
        Idle,
        // Someone is calling us.
        Incoming,
        // We are calling, the box has not reached the other side yet.
        Dialing,
        // The other side's phone rings.
        Ringing,
        Connected,
    };
    Q_ENUM(CallState)

    explicit SipPhone(QObject* parent = nullptr);
    ~SipPhone() override;

    QString accountId() const { return m_accountId; }
    LineState lineState() const { return m_lineState; }
    QString errorString() const { return m_errorString; }
    QString phoneName() const { return m_phoneName; }
    QString phoneNumber() const { return m_phoneNumber; }
    CallState callState() const { return m_callState; }
    QString remoteNumber() const { return m_remoteNumber; }
    QString remoteName() const { return m_remoteName; }
    QDateTime connectedSince() const { return m_connectedSince; }
    bool muted() const { return m_muted; }
    qreal micLevel() const { return m_micLevel; }
    qreal speakerLevel() const { return m_speakerLevel; }
    bool ringtone() const { return m_ringtone; }
    QString audioErrorString() const { return m_audioErrorString; }

    void setAccountId(const QString& accountId);
    void setMuted(bool muted);
    void setRingtone(bool ringtone);

    Q_INVOKABLE void dial(const QString& number);
    Q_INVOKABLE void answer();
    Q_INVOKABLE void hangup();
    Q_INVOKABLE void sendDigit(const QString& digit);

signals:
    void accountIdChanged();
    void lineStateChanged();
    void errorStringChanged();
    void phoneChanged();
    void callChanged();
    void mutedChanged();
    void levelsChanged();
    void ringtoneChanged();
    void audioErrorStringChanged();
    void callEnded(const QString& reason);

private:
    struct Phone {
        QString registrar;
        quint16 port = 5060;
        QString username;
        QString name;
        QString number;
        bool operator==(const Phone&) const = default;
    };

    void useAccount();
    void registerPhone(const QString& registrarAddress, const QString& password);
    void onRegistrationChanged(bool registered, int status, const QString& reason);
    void onIncomingCall(const QString& number, const QString& name);
    void onCallEnded(int status, const QString& reason);
    void setLineState(LineState state);
    void setErrorString(const QString& errorString);
    void setCallState(CallState state);
    void setAudioErrorString(const QString& errorString);
    void startAudio();
    void stopAudio();
    void restartAudio();
    void startRinging();
    void stopRinging();
    void pollLevels();

private:
    std::unique_ptr<SipEngine> m_engine;
    QString m_accountId;
    QString m_resolvedAccount;
    Phone m_phone;
    LineState m_lineState = LineState::NoAccount;
    QString m_errorString;
    QString m_phoneName;
    QString m_phoneNumber;
    CallState m_callState = CallState::Idle;
    QString m_remoteNumber;
    QString m_remoteName;
    QDateTime m_connectedSince;
    bool m_muted = false;
    bool m_ringtone = true;
    qreal m_micLevel = 0;
    qreal m_speakerLevel = 0;
    QString m_audioErrorString;
    // A lookup of the box's name that a newer one replaced is ignored.
    int m_lookup = 0;

    // Each stream is declared before its device, so the device that reads
    // or writes it is destroyed first.
    std::unique_ptr<MicStream> m_micStream;
    std::unique_ptr<QAudioSource> m_micSource;
    std::unique_ptr<SpeakerStream> m_speakerStream;
    std::unique_ptr<QAudioSink> m_speakerSink;
    std::unique_ptr<QIODevice> m_ringStream;
    std::unique_ptr<QAudioSink> m_ringSink;
    QTimer m_levelTimer;
};
