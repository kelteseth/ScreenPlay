// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QAudioDevice>
#include <QDateTime>
#include <QMediaDevices>
#include <QObject>
#include <QQmlEngine>
#include <QSettings>
#include <QTimer>
#include <QVariantList>

#include <memory>

class AudioFifo;
class MicStream;
class QAudioSink;
class QIODevice;
class QAudioSource;

/*!
    \class PhoneAudio
    \inmodule ScreenPlayIntegrations
    \brief The microphone and speaker the phone widgets use, picked in
           ScreenPlay ▸ Settings ▸ Phone.

    Like the accounts, the choice is shared by the app and every widget
    process through an ini file, so a widget switches devices as soon as the
    user picks another one, even during a call.

    It also runs the tests on that settings page: a live microphone level, a
    recording played back, and a chime on the speaker.
*/
class PhoneAudio : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")
    // Each entry: id and name. The first entry is always the system's
    // default device, with an empty id.
    Q_PROPERTY(QVariantList inputs READ inputs NOTIFY devicesChanged FINAL)
    Q_PROPERTY(QVariantList outputs READ outputs NOTIFY devicesChanged FINAL)
    // An empty id, or one of a device that is gone, uses the default device.
    Q_PROPERTY(QString inputId READ inputId WRITE setInputId NOTIFY inputIdChanged FINAL)
    Q_PROPERTY(QString outputId READ outputId WRITE setOutputId NOTIFY outputIdChanged FINAL)
    Q_PROPERTY(bool micTestRunning READ micTestRunning NOTIFY micTestRunningChanged FINAL)
    // 0 to 1, while the microphone test runs.
    Q_PROPERTY(qreal micLevel READ micLevel NOTIFY micLevelChanged FINAL)
    Q_PROPERTY(EchoTest echoTest READ echoTest NOTIFY echoTestChanged FINAL)
    Q_PROPERTY(int echoSeconds READ echoSeconds CONSTANT FINAL)
    Q_PROPERTY(bool chimePlaying READ chimePlaying NOTIFY chimePlayingChanged FINAL)
    Q_PROPERTY(QString errorString READ errorString NOTIFY errorStringChanged FINAL)

public:
    /*!
        \brief The microphone test that records a few seconds and plays them
               back.
    */
    enum class EchoTest {
        Idle,
        Recording,
        Playing,
    };
    Q_ENUM(EchoTest)

    static constexpr int echoTestSeconds = 3;

    static PhoneAudio* instance();
    static PhoneAudio* create(QQmlEngine*, QJSEngine*);
    ~PhoneAudio() override;

    QVariantList inputs() const;
    QVariantList outputs() const;
    QString inputId() const { return m_inputId; }
    QString outputId() const { return m_outputId; }
    bool micTestRunning() const { return m_micSource && m_echoTest == EchoTest::Idle; }
    qreal micLevel() const { return m_micLevel; }
    EchoTest echoTest() const { return m_echoTest; }
    int echoSeconds() const { return echoTestSeconds; }
    bool chimePlaying() const { return m_speakerSink && m_echoTest == EchoTest::Idle; }
    QString errorString() const { return m_errorString; }

    QAudioDevice inputDevice() const;
    QAudioDevice outputDevice() const;

    void setInputId(const QString& id);
    void setOutputId(const QString& id);

    Q_INVOKABLE void startMicTest();
    Q_INVOKABLE void stopMicTest();
    Q_INVOKABLE void startEchoTest();
    Q_INVOKABLE void stopEchoTest();
    Q_INVOKABLE void playChime();
    Q_INVOKABLE void stopChime();

signals:
    void devicesChanged();
    void inputIdChanged();
    void outputIdChanged();
    void micTestRunningChanged();
    void micLevelChanged();
    void echoTestChanged();
    void chimePlayingChanged();
    void errorStringChanged();

private:
    explicit PhoneAudio(QObject* parent = nullptr);
    QSettings settings() const;
    void load();
    void save();
    void reloadIfChanged();
    void setMicLevel(qreal level);
    void setEchoTest(EchoTest state);
    void setErrorString(const QString& errorString);
    void stopTests();
    bool openMic(AudioFifo* fifo);
    void closeMic();
    bool openSpeaker(std::unique_ptr<QIODevice> stream);
    void closeSpeaker();

private:
    QMediaDevices m_devices;
    QString m_inputId;
    QString m_outputId;
    QDateTime m_loadedModified;
    QTimer m_watchTimer;
    QString m_errorString;

    // The microphone, for the level test or the echo recording, and the
    // speaker, for the echo playback or the chime; never both tests at once.
    // Each stream is declared before its device, so the device that reads
    // or writes it is destroyed first.
    std::unique_ptr<MicStream> m_micStream;
    std::unique_ptr<QAudioSource> m_micSource;
    std::unique_ptr<QIODevice> m_speakerStream;
    std::unique_ptr<QAudioSink> m_speakerSink;
    QTimer m_levelTimer;
    qreal m_micLevel = 0;

    EchoTest m_echoTest = EchoTest::Idle;
    std::unique_ptr<AudioFifo> m_echoFifo;
    QTimer m_echoTimer;
};
