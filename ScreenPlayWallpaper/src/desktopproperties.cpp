// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "desktopproperties.h"

#include "ScreenPlayCore/desktopbackground.h"

#include <QImage>

namespace ScreenPlay {

namespace {
    DesktopProperties::FillMode toQmlFillMode(DesktopFillMode mode)
    {
        switch (mode) {
        case DesktopFillMode::Fill:
            return DesktopProperties::FillMode::Fill;
        case DesktopFillMode::Fit:
            return DesktopProperties::FillMode::Fit;
        case DesktopFillMode::Stretch:
            return DesktopProperties::FillMode::Stretch;
        case DesktopFillMode::Center:
            return DesktopProperties::FillMode::Center;
        case DesktopFillMode::Tile:
            return DesktopProperties::FillMode::Tile;
        case DesktopFillMode::Span:
            return DesktopProperties::FillMode::Span;
        }
        return DesktopProperties::FillMode::Fill;
    }
}

DesktopProperties::DesktopProperties(QObject* parent)
    : QObject(parent)
{
}

void DesktopProperties::load(const QRect& screenGeometry, int screenIndex)
{
    const DesktopBackgroundList list = readDesktopBackgrounds();
    if (list.empty())
        return;

    // Prefer a geometry hit (Windows/macOS report real monitor rects). If the
    // matched entry has no geometry (KDE keys purely by index), fall back to the
    // monitor index. forRect() returns the nearest monitor even when the point
    // is not strictly inside, so an all-zero-rect list would still return an
    // entry - hence the explicit zero-area check.
    const DesktopBackground* bg = nullptr;
    if (screenGeometry.isValid())
        bg = list.forRect(screenGeometry.x(), screenGeometry.y(), screenGeometry.width(), screenGeometry.height());
    if (!bg || (bg->width == 0 && bg->height == 0)) {
        if (const DesktopBackground* byIndex = list.forIndex(screenIndex))
            bg = byIndex;
    }
    if (!bg)
        return;

    m_imagePath = QString::fromStdString(bg->imagePath);
    m_fillMode = toQmlFillMode(bg->fillMode);
    m_color = QColor(bg->colorR, bg->colorG, bg->colorB);
    m_spanning = bg->spanning;

    m_imageSize = QSize();
    if (!m_imagePath.isEmpty()) {
        // Cheap header-only read of the native dimensions (needed for the
        // Windows fill offset math); does not decode the pixels.
        QImage probe(m_imagePath);
        if (!probe.isNull())
            m_imageSize = probe.size();
    }

    m_hasBackground = !m_imagePath.isEmpty() || m_color.isValid();
    emit changed();
}

}
#include "moc_desktopproperties.cpp"
