// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <QColor>
#include <QObject>
#include <QRect>
#include <QSize>
#include <QString>
#include <QUrl>
#include <qqml.h>

namespace ScreenPlay {

/*!
    \class ScreenPlay::DesktopProperties
    \inmodule ScreenPlayWallpaper
    \brief Cross-platform snapshot of the OS desktop background for one monitor.

    Wraps the Qt-free \c ScreenPlayCoreDesktopBackgroundLib reader and exposes the
    matched monitor's wallpaper image / fill mode / color to QML, so the wallpaper
    can crossfade from the real desktop on startup on Windows, macOS and KDE.
    Replaces the former Windows-only \c WindowsDesktopProperties.
*/
class DesktopProperties : public QObject {
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Owned by the wallpaper window")

public:
    // Mirrors ScreenPlay::DesktopFillMode; exposed to QML as DesktopProperties.Fill etc.
    enum class FillMode {
        Fill,
        Fit,
        Stretch,
        Center,
        Tile,
        Span
    };
    Q_ENUM(FillMode)

    explicit DesktopProperties(QObject* parent = nullptr);

    // Reads the OS desktop background and selects the monitor covering
    // \a screenGeometry (Qt logical coords), falling back to \a screenIndex on
    // platforms that key monitors by index (KDE). Safe to call with an invalid
    // geometry; leaves hasBackground() false.
    Q_INVOKABLE void load(const QRect& screenGeometry, int screenIndex);

    Q_PROPERTY(bool hasBackground READ hasBackground NOTIFY changed)
    Q_PROPERTY(QString imagePath READ imagePath NOTIFY changed)
    // Ready-to-use file URL for the image (empty for a solid-color desktop);
    // built with QUrl::fromLocalFile so it is correct on every OS.
    Q_PROPERTY(QUrl imageUrl READ imageUrl NOTIFY changed)
    Q_PROPERTY(ScreenPlay::DesktopProperties::FillMode fillMode READ fillMode NOTIFY changed)
    Q_PROPERTY(QColor color READ color NOTIFY changed)
    // Native pixel size of the wallpaper image (empty if solid color / unreadable).
    Q_PROPERTY(QSize imageSize READ imageSize NOTIFY changed)
    Q_PROPERTY(bool spanning READ spanning NOTIFY changed)

    bool hasBackground() const { return m_hasBackground; }
    QString imagePath() const { return m_imagePath; }
    QUrl imageUrl() const { return m_imagePath.isEmpty() ? QUrl() : QUrl::fromLocalFile(m_imagePath); }
    FillMode fillMode() const { return m_fillMode; }
    QColor color() const { return m_color; }
    QSize imageSize() const { return m_imageSize; }
    bool spanning() const { return m_spanning; }

signals:
    void changed();

private:
    bool m_hasBackground = false;
    QString m_imagePath;
    FillMode m_fillMode = FillMode::Fill;
    QColor m_color = QColor(0, 0, 0);
    QSize m_imageSize;
    bool m_spanning = false;
};

}
