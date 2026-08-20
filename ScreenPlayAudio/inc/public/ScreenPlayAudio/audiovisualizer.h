// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QList>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <memory>
#include <vector>

namespace ScreenPlayAudio {
class AudioCapture;
}

// AudioVisualizer captures the system's audio output and turns it into a
// normalized spectrum that QML can bind to directly. It follows the same
// "C++ produces, QML binds" split as the ScreenPlaySysInfo types: all of the
// capture and FFT work happens here and QML only ever sees the smoothed
// `bands` list plus a few summary values.
//
// Typical use from a widget or wallpaper:
//   AudioVisualizer { id: audio; running: true; bandCount: 48 }
//   Repeater { model: audio.bands; delegate: Rectangle { height: modelData * h } }
class AudioVisualizer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ running WRITE setRunning NOTIFY runningChanged)
    Q_PROPERTY(bool available READ available NOTIFY availableChanged)
    Q_PROPERTY(int bandCount READ bandCount WRITE setBandCount NOTIFY bandCountChanged)
    Q_PROPERTY(QList<qreal> bands READ bands NOTIFY bandsChanged)
    Q_PROPERTY(qreal level READ level NOTIFY valuesChanged)
    Q_PROPERTY(qreal peak READ peak NOTIFY valuesChanged)
    Q_PROPERTY(qreal bass READ bass NOTIFY valuesChanged)
    Q_PROPERTY(qreal mid READ mid NOTIFY valuesChanged)
    Q_PROPERTY(qreal treble READ treble NOTIFY valuesChanged)
    Q_PROPERTY(qreal gain READ gain WRITE setGain NOTIFY gainChanged)
    Q_PROPERTY(qreal smoothing READ smoothing WRITE setSmoothing NOTIFY smoothingChanged)
    Q_PROPERTY(int updateInterval READ updateInterval WRITE setUpdateInterval NOTIFY updateIntervalChanged)
    QML_ELEMENT

public:
    explicit AudioVisualizer(QObject* parent = nullptr);
    ~AudioVisualizer() override;

    bool running() const { return m_running; }
    bool available() const { return m_available; }
    int bandCount() const { return m_bandCount; }
    QList<qreal> bands() const { return m_bands; }
    qreal level() const { return m_level; }
    qreal peak() const { return m_peak; }
    qreal bass() const { return m_bass; }
    qreal mid() const { return m_mid; }
    qreal treble() const { return m_treble; }
    qreal gain() const { return m_gain; }
    qreal smoothing() const { return m_smoothing; }
    int updateInterval() const { return m_updateInterval; }

    void setRunning(bool running);
    void setBandCount(int bandCount);
    void setGain(qreal gain);
    void setSmoothing(qreal smoothing);
    void setUpdateInterval(int intervalMs);

signals:
    void runningChanged(bool running);
    void availableChanged(bool available);
    void bandCountChanged(int bandCount);
    void bandsChanged();
    void valuesChanged();
    void gainChanged(qreal gain);
    void smoothingChanged(qreal smoothing);
    void updateIntervalChanged(int updateInterval);
    // Emitted on a detected bass onset. Handy to drive pulses/flashes in QML.
    void beat();

private slots:
    void process();

private:
    void resetBands();
    void computeBands(const std::vector<float>& magnitude, int sampleRate);

    std::unique_ptr<ScreenPlayAudio::AudioCapture> m_capture;
    QTimer m_timer;

    bool m_running = false;
    bool m_available = false;
    int m_bandCount = 32;
    qreal m_gain = 1.0;
    qreal m_smoothing = 0.65;
    int m_updateInterval = 16; // ~60 fps

    static constexpr int kFftSize = 1024;
    std::vector<float> m_ring; // last kFftSize mono samples
    std::vector<float> m_magnitude;

    QList<qreal> m_bands;
    qreal m_level = 0.0;
    qreal m_peak = 0.0;
    qreal m_bass = 0.0;
    qreal m_mid = 0.0;
    qreal m_treble = 0.0;

    // Simple energy-based beat detection over the bass region.
    qreal m_bassAvg = 0.0;
    int m_beatCooldown = 0;
};
