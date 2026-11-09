// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/audiovisualizer.h"

#include "ScreenPlaySysInfo/audiolog.h"
#include "ScreenPlaySysInfo/spectrumanalyzer.h"

#include <QLoggingCategory>
#include <mutex>

Q_LOGGING_CATEGORY(audioVisualizer, "screenplay.audio.visualizer")
// Keeps the category name the capture backends logged under before they were
// split out into the Qt-free ScreenPlaySysInfoNativeLib.
Q_LOGGING_CATEGORY(audioCapture, "screenplay.audio.capture")

using namespace ScreenPlaySysInfo;

AudioVisualizer::AudioVisualizer(QObject* parent)
    : QObject(parent)
    , m_analyzer(std::make_unique<SpectrumAnalyzer>())
{
    // The analyzer library is Qt-free so it cannot log on its own. Forward its
    // diagnostics into our category once, for every instance.
    static std::once_flag logHandlerOnce;
    std::call_once(logHandlerOnce, [] {
        ScreenPlaySysInfo::setLogHandler([](ScreenPlaySysInfo::LogLevel level, const std::string& message) {
            const QString text = QString::fromStdString(message);
            switch (level) {
            case ScreenPlaySysInfo::LogLevel::Warning:
                qCWarning(audioCapture) << text;
                break;
            case ScreenPlaySysInfo::LogLevel::Info:
                qCInfo(audioCapture) << text;
                break;
            case ScreenPlaySysInfo::LogLevel::Debug:
                qCDebug(audioCapture) << text;
                break;
            }
        });
    });

    m_analyzer->setBandCount(m_bandCount);
    m_analyzer->setGain(float(m_gain));
    m_analyzer->setSmoothing(float(m_smoothing));
    resetBands();

    m_timer.setInterval(m_updateInterval);
    connect(&m_timer, &QTimer::timeout, this, &AudioVisualizer::process);
}

AudioVisualizer::~AudioVisualizer()
{
    m_analyzer->stop();
}

void AudioVisualizer::resetBands()
{
    m_bands = QList<qreal>(m_bandCount, 0.0);
    emit bandsChanged();
}

void AudioVisualizer::setRunning(bool running)
{
    if (m_running == running)
        return;

    m_running = running;
    if (running) {
        const bool ok = m_analyzer->start();
        setAvailable(ok);
        if (!ok)
            qCWarning(audioVisualizer) << "Audio loopback capture unavailable, retrying in the background";
        m_timer.start();
    } else {
        m_timer.stop();
        m_analyzer->stop();
        setAvailable(false);
    }
    emit runningChanged(m_running);
}

void AudioVisualizer::setAvailable(bool available)
{
    if (m_available == available)
        return;
    m_available = available;
    emit availableChanged(m_available);
}

void AudioVisualizer::setBandCount(int bandCount)
{
    m_analyzer->setBandCount(bandCount);
    if (m_bandCount == m_analyzer->bandCount())
        return;
    m_bandCount = m_analyzer->bandCount();
    resetBands();
    emit bandCountChanged(m_bandCount);
}

void AudioVisualizer::setGain(qreal gain)
{
    m_analyzer->setGain(float(gain));
    const qreal clamped = qreal(m_analyzer->gain());
    if (qFuzzyCompare(m_gain, clamped))
        return;
    m_gain = clamped;
    emit gainChanged(m_gain);
}

void AudioVisualizer::setSmoothing(qreal smoothing)
{
    m_analyzer->setSmoothing(float(smoothing));
    const qreal clamped = qreal(m_analyzer->smoothing());
    if (qFuzzyCompare(m_smoothing, clamped))
        return;
    m_smoothing = clamped;
    emit smoothingChanged(m_smoothing);
}

void AudioVisualizer::setUpdateInterval(int intervalMs)
{
    intervalMs = std::clamp(intervalMs, 8, 1000);
    if (m_updateInterval == intervalMs)
        return;
    m_updateInterval = intervalMs;
    m_timer.setInterval(m_updateInterval);
    emit updateIntervalChanged(m_updateInterval);
}

void AudioVisualizer::process()
{
    const bool wasAvailable = m_available;
    const bool beatDetected = m_analyzer->update();
    setAvailable(m_analyzer->isRunning());
    if (!m_available) {
        if (wasAvailable)
            resetBands();
        return;
    }
    publish(beatDetected);
}

void AudioVisualizer::publish(bool beatDetected)
{
    const std::vector<float>& bands = m_analyzer->bands();
    if (int(bands.size()) != m_bands.size())
        m_bands.resize(int(bands.size()));
    for (int i = 0; i < m_bands.size(); ++i)
        m_bands[i] = qreal(bands[size_t(i)]);

    m_level = qreal(m_analyzer->level());
    m_peak = qreal(m_analyzer->peak());
    m_bass = qreal(m_analyzer->bass());
    m_mid = qreal(m_analyzer->mid());
    m_treble = qreal(m_analyzer->treble());

    if (beatDetected)
        emit beat();

    emit bandsChanged();
    emit valuesChanged();
}

#include "moc_audiovisualizer.cpp"
