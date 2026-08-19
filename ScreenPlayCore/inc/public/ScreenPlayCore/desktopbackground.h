// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include <cstdint>
#include <string>
#include <vector>

// Reads the current OS desktop background (per monitor) so a freshly started
// wallpaper can crossfade from the real desktop instead of hard-cutting from a
// black frame.
//
// Deliberately Qt-free (std:: only) so the identical code compiles into the
// Godot GDExtension wallpaper, which cannot link Qt - the same rule as
// ipcframebuffer.h / ScreenPlayCoreIpcLib. Qt callers convert the fields with
// QString::fromStdString / QColor::fromRgb; Godot callers use godot::String and
// godot::Color. Do NOT add Qt (or Godot) includes here.
namespace ScreenPlay {

// How the OS fits the wallpaper image into a monitor.
enum class DesktopFillMode {
    Fill, // preserve aspect ratio, crop overflow  (Qt: PreserveAspectCrop)
    Fit, // preserve aspect ratio, letterbox       (Qt: PreserveAspectFit)
    Stretch, // ignore aspect ratio                (Qt: Stretch)
    Center, // 1:1, centered                       (Qt: Pad + centered)
    Tile, // repeat at 1:1                          (Qt: Tile)
    Span // one image stretched across all monitors (handled as Fill per-monitor)
};

// The desktop background of a single monitor.
//
// The monitor is identified by its rect in the OS virtual-desktop coordinate
// space: top-left origin, the primary monitor's top-left at (0,0), sizes in the
// same units the platform reports (logical points on macOS, physical pixels on
// Windows/Linux). Consumers match a background to their own window by geometry;
// DesktopBackgroundList::forPoint() does center-point matching, which tolerates
// minor unit/DPI differences between toolkits.
struct DesktopBackground {
    int x = 0;
    int y = 0;
    int width = 0;
    int height = 0;

    // Zero-based monitor index in the platform's own enumeration order. Windows
    // and macOS also fill the rect above (match by geometry); KDE keys purely by
    // index (its config has no monitor geometry), leaving the rect at 0. -1 when
    // the platform does not report an index.
    int monitorIndex = -1;

    // Absolute path to the wallpaper image, or empty for a solid-color desktop.
    std::string imagePath;
    DesktopFillMode fillMode = DesktopFillMode::Fill;

    // Solid desktop color / letterbox fill behind a Fit or Center image. 0-255.
    // Always valid; defaults to black when the OS does not report one.
    uint8_t colorR = 0;
    uint8_t colorG = 0;
    uint8_t colorB = 0;

    // True when a single image spans the whole virtual desktop (Windows "span",
    // macOS "Fill Screen" across an aggregated desktop). Consumers that only
    // cover one monitor should letterbox/crop accordingly.
    bool spanning = false;
};

// Ordered list of every monitor's background, with a geometry lookup helper.
class DesktopBackgroundList {
public:
    DesktopBackgroundList() = default;
    explicit DesktopBackgroundList(std::vector<DesktopBackground> items)
        : m_items(std::move(items))
    {
    }

    const std::vector<DesktopBackground>& items() const { return m_items; }
    bool empty() const { return m_items.empty(); }
    std::size_t size() const { return m_items.size(); }

    // Returns the background whose monitor rect contains the point (px, py) in
    // virtual-desktop coordinates, or the nearest one by center distance if no
    // rect contains it. Returns nullptr only when the list is empty.
    const DesktopBackground* forPoint(int px, int py) const;

    // Convenience: the background for the center of the rect (rx, ry, rw, rh).
    const DesktopBackground* forRect(int rx, int ry, int rw, int rh) const
    {
        return forPoint(rx + rw / 2, ry + rh / 2);
    }

    // Returns the background whose monitorIndex matches, or nullptr. Used on
    // platforms that key by index (KDE) rather than geometry.
    const DesktopBackground* forIndex(int monitorIndex) const;

private:
    std::vector<DesktopBackground> m_items;
};

// Reads the desktop background of every monitor. Returns an empty list on
// failure (e.g. unsupported desktop environment). Implemented per-platform:
// desktopbackground_win.cpp / desktopbackground_mac.mm / desktopbackground_linux.cpp.
DesktopBackgroundList readDesktopBackgrounds();

}
