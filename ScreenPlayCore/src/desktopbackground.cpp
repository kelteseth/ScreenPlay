// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/desktopbackground.h"

#include <cstdint>
#include <limits>

// Platform-independent helpers. The per-OS readDesktopBackgrounds() lives in
// desktopbackground_{win.cpp,mac.mm,linux.cpp}.
namespace ScreenPlay {

const DesktopBackground* DesktopBackgroundList::forPoint(int px, int py) const
{
    if (m_items.empty())
        return nullptr;

    const DesktopBackground* best = nullptr;
    std::int64_t bestDistSq = (std::numeric_limits<std::int64_t>::max)();

    for (const DesktopBackground& bg : m_items) {
        const bool contains = px >= bg.x && px < bg.x + bg.width
            && py >= bg.y && py < bg.y + bg.height;
        if (contains)
            return &bg;

        // Track the nearest monitor by center distance as a fallback: DPI/unit
        // mismatches between toolkits can leave the point just outside a rect.
        const std::int64_t cx = bg.x + bg.width / 2;
        const std::int64_t cy = bg.y + bg.height / 2;
        const std::int64_t dx = cx - px;
        const std::int64_t dy = cy - py;
        const std::int64_t distSq = dx * dx + dy * dy;
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            best = &bg;
        }
    }
    return best;
}

const DesktopBackground* DesktopBackgroundList::forIndex(int monitorIndex) const
{
    for (const DesktopBackground& bg : m_items) {
        if (bg.monitorIndex == monitorIndex)
            return &bg;
    }
    return nullptr;
}

}
