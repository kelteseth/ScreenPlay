// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "phoneaudio.h"
#include "accountstore.h"
#include "phoneaudiostream.h"

#include <QAudioSink>
#include <QAudioSource>
#include <QCoreApplication>
#include <QFileInfo>
#include <QLoggingCategory>

#include <algorithm>

Q_LOGGING_CATEGORY(integrationsPhoneAudio, "screenplay.integrations.phoneaudio")

namespace {
QVariantList deviceList(const QList<QAudioDevice>& devices, const QAudioDevice& fallback)
{
    QVariantList list {
        QVariantMap { { "id", QString() }, { "name", fallback.isNull() ? QString("System default") : QString("System default (%1)").arg(fallback.description()) } },
    };
    for (const QAudioDevice& device : devices)
        list.append(QVariantMap { { "id", QString::fromUtf8(device.id()) }, { "name", device.description() } });
    return list;
}

QAudioDevice findDevice(const QList<QAudioDevice>& devices, const QString& id, const QAudioDevice& fallback)
{
    if (id.isEmpty())
        return fallback;
    const auto it = std::ranges::find_if(devices, [&id](const QAudioDevice& device) { return QString::fromUtf8(device.id()) == id; });
    return it == devices.end() ? fallback : *it;
}
}

PhoneAudio::PhoneAudio(QObject* parent)
    : QObject(parent)
{
    load();
    connect(&m_devices, &QMediaDevices::audioInputsChanged, this, &PhoneAudio::devicesChanged);
    connect(&m_devices, &QMediaDevices::audioOutputsChanged, this, &PhoneAudio::devicesChanged);
    // The devices are picked in the app while widgets in other processes use
    // them.
    m_watchTimer.setInterval(2000);
    connect(&m_watchTimer, &QTimer::timeout, this, &PhoneAudio::reloadIfChanged);
    m_watchTimer.start();

    m_levelTimer.setInterval(50);
    connect(&m_levelTimer, &QTimer::timeout, this, [this]() {
        const float peak = m_micStream ? m_micStream->takePeak() : 0.0f;
        // Rises at once and falls slowly, like a level meter.
        setMicLevel(std::max<qreal>(peak, m_micLevel * 0.8));
    });

    m_echoTimer.setSingleShot(true);
    m_echoTimer.setInterval(echoTestSeconds * 1000);
    connect(&m_echoTimer, &QTimer::timeout, this, [this]() {
        closeMic();
        const QAudioFormat format = PhoneAudioStream::formatFor(outputDevice());
        if (!openSpeaker(std::make_unique<SpeakerStream>(format, m_echoFifo.get(), 0))) {
            stopEchoTest();
            return;
        }
        setEchoTest(EchoTest::Playing);
    });
}

PhoneAudio::~PhoneAudio() = default;

PhoneAudio* PhoneAudio::instance()
{
    static PhoneAudio* audio = new PhoneAudio(QCoreApplication::instance());
    return audio;
}

PhoneAudio* PhoneAudio::create(QQmlEngine*, QJSEngine*)
{
    PhoneAudio* audio = instance();
    QJSEngine::setObjectOwnership(audio, QJSEngine::CppOwnership);
    return audio;
}

QVariantList PhoneAudio::inputs() const
{
    return deviceList(QMediaDevices::audioInputs(), QMediaDevices::defaultAudioInput());
}

QVariantList PhoneAudio::outputs() const
{
    return deviceList(QMediaDevices::audioOutputs(), QMediaDevices::defaultAudioOutput());
}

QAudioDevice PhoneAudio::inputDevice() const
{
    return findDevice(QMediaDevices::audioInputs(), m_inputId, QMediaDevices::defaultAudioInput());
}

QAudioDevice PhoneAudio::outputDevice() const
{
    return findDevice(QMediaDevices::audioOutputs(), m_outputId, QMediaDevices::defaultAudioOutput());
}

void PhoneAudio::setInputId(const QString& id)
{
    if (m_inputId == id)
        return;
    stopTests();
    m_inputId = id;
    save();
    emit inputIdChanged();
}

void PhoneAudio::setOutputId(const QString& id)
{
    if (m_outputId == id)
        return;
    stopTests();
    m_outputId = id;
    save();
    emit outputIdChanged();
}

void PhoneAudio::startMicTest()
{
    stopTests();
    if (!openMic(nullptr))
        return;
    emit micTestRunningChanged();
}

void PhoneAudio::stopMicTest()
{
    if (!micTestRunning())
        return;
    closeMic();
    emit micTestRunningChanged();
}

/*!
    \brief Records echoTestSeconds of the microphone and plays them back: what the
           other side of a call would hear, on the speaker the call would use.
*/
void PhoneAudio::startEchoTest()
{
    stopTests();
    m_echoFifo = std::make_unique<AudioFifo>(echoTestSeconds * PhoneAudioStream::voiceRate);
    if (!openMic(m_echoFifo.get())) {
        m_echoFifo.reset();
        return;
    }
    m_echoTimer.start();
    setEchoTest(EchoTest::Recording);
}

void PhoneAudio::stopEchoTest()
{
    if (m_echoTest == EchoTest::Idle)
        return;
    m_echoTimer.stop();
    closeMic();
    closeSpeaker();
    m_echoFifo.reset();
    setEchoTest(EchoTest::Idle);
}

void PhoneAudio::playChime()
{
    stopTests();
    const QAudioFormat format = PhoneAudioStream::formatFor(outputDevice());
    if (!openSpeaker(std::make_unique<ToneStream>(format, ToneStream::chime(), 1.6, false)))
        return;
    emit chimePlayingChanged();
}

void PhoneAudio::stopChime()
{
    if (!chimePlaying())
        return;
    closeSpeaker();
    emit chimePlayingChanged();
}

/*!
    \brief Opens the picked microphone and records into \a fifo.

    Without a \a fifo the microphone only drives the level meter. Returns
    false, with errorString set, when there is no microphone or it cannot be
    opened.
*/
bool PhoneAudio::openMic(AudioFifo* fifo)
{
    const QAudioDevice device = inputDevice();
    if (device.isNull()) {
        setErrorString("No microphone found");
        return false;
    }
    const QAudioFormat format = PhoneAudioStream::formatFor(device);
    m_micStream = std::make_unique<MicStream>(format, fifo);
    m_micStream->open(QIODevice::WriteOnly);
    m_micSource = std::make_unique<QAudioSource>(device, format);
    m_micSource->start(m_micStream.get());
    if (m_micSource->error() != QtAudio::NoError) {
        qCWarning(integrationsPhoneAudio) << "Cannot open" << device.description() << m_micSource->error();
        setErrorString(QString("Cannot open %1").arg(device.description()));
        closeMic();
        return false;
    }
    setErrorString({ });
    m_levelTimer.start();
    return true;
}

void PhoneAudio::closeMic()
{
    m_levelTimer.stop();
    m_micSource.reset();
    m_micStream.reset();
    setMicLevel(0);
}

/*!
    \brief Plays \a stream on the picked speaker until it ends.

    Returns false, with errorString set, when there is no speaker or it cannot
    be opened.
*/
bool PhoneAudio::openSpeaker(std::unique_ptr<QIODevice> stream)
{
    const QAudioDevice device = outputDevice();
    if (device.isNull()) {
        setErrorString("No speaker found");
        return false;
    }
    m_speakerStream = std::move(stream);
    m_speakerStream->open(QIODevice::ReadOnly);
    m_speakerSink = std::make_unique<QAudioSink>(device, PhoneAudioStream::formatFor(device));
    connect(m_speakerSink.get(), &QAudioSink::stateChanged, this, [this](QtAudio::State state) {
        if (state != QtAudio::IdleState)
            return;
        // Not from inside the sink's own signal, which deleting it would be.
        QTimer::singleShot(0, this, [this]() {
            if (m_echoTest == EchoTest::Playing)
                stopEchoTest();
            else
                stopChime();
        });
    });
    m_speakerSink->start(m_speakerStream.get());
    if (m_speakerSink->error() != QtAudio::NoError) {
        qCWarning(integrationsPhoneAudio) << "Cannot open" << device.description() << m_speakerSink->error();
        setErrorString(QString("Cannot play on %1").arg(device.description()));
        closeSpeaker();
        return false;
    }
    setErrorString({ });
    return true;
}

void PhoneAudio::closeSpeaker()
{
    m_speakerSink.reset();
    m_speakerStream.reset();
}

QSettings PhoneAudio::settings() const
{
    return QSettings(QSettings::IniFormat, QSettings::UserScope, "ScreenPlay", "Phone" + qEnvironmentVariable(AccountStore::scopeVariable));
}

void PhoneAudio::load()
{
    QSettings store = settings();
    store.sync();
    m_inputId = store.value("input").toString();
    m_outputId = store.value("output").toString();
    m_loadedModified = QFileInfo(store.fileName()).lastModified();
}

void PhoneAudio::save()
{
    QSettings store = settings();
    store.setValue("input", m_inputId);
    store.setValue("output", m_outputId);
    store.sync();
    m_loadedModified = QFileInfo(store.fileName()).lastModified();
}

void PhoneAudio::reloadIfChanged()
{
    const QDateTime modified = QFileInfo(settings().fileName()).lastModified();
    if (modified == m_loadedModified)
        return;
    const QString input = m_inputId;
    const QString output = m_outputId;
    load();
    if (m_inputId != input)
        emit inputIdChanged();
    if (m_outputId != output)
        emit outputIdChanged();
}

void PhoneAudio::setMicLevel(qreal level)
{
    if (qFuzzyCompare(m_micLevel + 1, level + 1))
        return;
    m_micLevel = level < 0.001 ? 0 : level;
    emit micLevelChanged();
}

void PhoneAudio::setEchoTest(EchoTest state)
{
    if (m_echoTest == state)
        return;
    m_echoTest = state;
    emit echoTestChanged();
}

void PhoneAudio::setErrorString(const QString& errorString)
{
    if (m_errorString == errorString)
        return;
    m_errorString = errorString;
    emit errorStringChanged();
}

void PhoneAudio::stopTests()
{
    stopMicTest();
    stopEchoTest();
    stopChime();
}

#include "moc_phoneaudio.cpp"
