// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QAbstractNativeEventFilter>
#include <QDebug>
#include <QObject>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickView>
#include <QScreen>
#include <QSettings>
#include <QString>
#include <QTimer>
#include <QVector>
#include <memory>

#include <qt_windows.h>

#include "basewindow.h"
#include "windowsintegration.h"

namespace ScreenPlay {

class WinWindow : public BaseWindow, public QAbstractNativeEventFilter {
    Q_OBJECT

public:
    WallpaperExit::Code start() override;
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

public slots:
    void setVisible(bool show) override;
    void destroyThis() override;
    void terminate() override;
    void clearComponentCache() override;

private:
    enum class Placement {
        Ok,
        // The monitor is unplugged or off. It can come back, unlike the other failures.
        MonitorMissing,
        Failed,
    };

    void calcOffsets();
    Placement setupWallpaperForOneScreen(int activeScreen);
    bool setupWallpaperForAllScreens();
    bool setupWallpaperForMultipleScreens(const QVector<int>& activeScreensList);
    Placement configureWindowGeometry();
    void reconfigureWindowGeometry();
    void recreateWindow(int attempt);
    void logDiagnostics(const QString& reason);
    std::tuple<int, QString> mapVirtualKeyToQtKey(UINT vkCode);

private slots:
    void checkForFullScreenWindow();

private:
    QPoint m_zeroPoint { };

    WindowsIntegration m_windowsIntegration;
    QTimer m_checkForFullScreenWindowTimer;
    QTimer m_reconfigureTimer;
    bool m_terminating = false;
    qint64 m_framesSwapped = 0;
};
}
