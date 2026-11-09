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
    void calcOffsets();
    void setupWallpaperForOneScreen(int activeScreen);
    void setupWallpaperForAllScreens();
    void setupWallpaperForMultipleScreens(const QVector<int>& activeScreensList);
    void configureWindowGeometry();
    void recreateWindow(int attempt);
    std::tuple<int, QString> mapVirtualKeyToQtKey(UINT vkCode);

private slots:
    void checkForFullScreenWindow();

private:
    QPoint m_zeroPoint { };

    WindowsIntegration m_windowsIntegration;
    QTimer m_checkForFullScreenWindowTimer;
    QTimer m_reconfigureTimer;
    bool m_terminating = false;
};
}
