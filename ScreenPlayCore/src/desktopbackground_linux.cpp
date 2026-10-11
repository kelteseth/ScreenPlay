// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/desktopbackground.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <utility>
#include <vector>

// Linux (KDE Plasma) desktop-background reader. Parses the Plasma desktop
// applet config (plasma-org.kde.plasma.desktop-appletsrc), which stores one
// "containment" per desktop screen with the org.kde.image wallpaper plugin's
// Image path + FillMode (and org.kde.color's Color fallback). KDE keys monitors
// by index (lastScreen), not geometry, so only monitorIndex is filled.
//
// Qt-free by design (see desktopbackground.h). Best-effort: other desktop
// environments (GNOME, XFCE, ...) return an empty list and the caller falls
// back to a hard cut.
namespace ScreenPlay {

namespace {

    std::string trim(const std::string& s)
    {
        const auto begin = s.find_first_not_of(" \t\r\n");
        if (begin == std::string::npos)
            return { };
        const auto end = s.find_last_not_of(" \t\r\n");
        return s.substr(begin, end - begin + 1);
    }

    std::string stripFileUrl(std::string path)
    {
        constexpr const char* prefix = "file://";
        if (path.rfind(prefix, 0) == 0)
            path.erase(0, 7);
        return path;
    }

    // KDE org.kde.image FillMode -> DesktopFillMode. Values follow Plasma's
    // wallpaper plugin (0 Stretch, 1 PreserveAspectFit, 2 PreserveAspectCrop
    // [default], 6 Pad/center; tiled variants map to Tile).
    DesktopFillMode fillModeFromKde(int mode)
    {
        switch (mode) {
        case 0:
            return DesktopFillMode::Stretch;
        case 1:
            return DesktopFillMode::Fit;
        case 2:
            return DesktopFillMode::Fill;
        case 3:
        case 4:
        case 5:
            return DesktopFillMode::Tile;
        case 6:
            return DesktopFillMode::Center;
        default:
            return DesktopFillMode::Fill;
        }
    }

    std::string configPath()
    {
        if (const char* xdg = std::getenv("XDG_CONFIG_HOME"); xdg && xdg[0] != '\0')
            return std::string(xdg) + "/plasma-org.kde.plasma.desktop-appletsrc";
        if (const char* home = std::getenv("HOME"); home && home[0] != '\0')
            return std::string(home) + "/.config/plasma-org.kde.plasma.desktop-appletsrc";
        return { };
    }

    // Accumulated per-containment data while parsing.
    struct Containment {
        int lastScreen = -1;
        std::string imagePath;
        bool hasFillMode = false;
        int fillMode = 2;
        bool hasColor = false;
        uint8_t colorR = 0, colorG = 0, colorB = 0;
    };

    // Extracts the containment id from a group header such as
    // "[Containments][12][Wallpaper][org.kde.image][General]" -> 12.
    // Returns false if the header is not a Containments group.
    bool parseContainmentId(const std::string& group, int& outId, std::string& outRemainder)
    {
        constexpr const char* head = "[Containments][";
        if (group.rfind(head, 0) != 0)
            return false;
        const std::size_t start = std::string(head).size();
        const std::size_t close = group.find(']', start);
        if (close == std::string::npos)
            return false;
        outId = std::atoi(group.substr(start, close - start).c_str());
        outRemainder = group.substr(close + 1); // e.g. "[Wallpaper][org.kde.image][General]"
        return true;
    }

}

DesktopBackgroundList readDesktopBackgrounds()
{
    const std::string path = configPath();
    if (path.empty())
        return { };

    std::ifstream in(path);
    if (!in.is_open())
        return { };

    std::map<int, Containment> containments;

    int currentId = -1;
    std::string currentRemainder; // subgroup path after [Containments][N]

    std::string line;
    while (std::getline(in, line)) {
        const std::string trimmed = trim(line);
        if (trimmed.empty() || trimmed[0] == '#')
            continue;

        if (trimmed.front() == '[') {
            int id = -1;
            std::string remainder;
            if (parseContainmentId(trimmed, id, remainder)) {
                currentId = id;
                currentRemainder = remainder;
            } else {
                currentId = -1;
                currentRemainder.clear();
            }
            continue;
        }

        if (currentId < 0)
            continue;

        const auto eq = trimmed.find('=');
        if (eq == std::string::npos)
            continue;
        const std::string key = trim(trimmed.substr(0, eq));
        const std::string value = trim(trimmed.substr(eq + 1));
        Containment& c = containments[currentId];

        if (currentRemainder.empty()) {
            // Containment meta group: screen assignment.
            if (key == "lastScreen")
                c.lastScreen = std::atoi(value.c_str());
        } else if (currentRemainder.find("[org.kde.image][General]") != std::string::npos) {
            if (key == "Image")
                c.imagePath = stripFileUrl(value);
            else if (key == "FillMode") {
                c.hasFillMode = true;
                c.fillMode = std::atoi(value.c_str());
            }
        } else if (currentRemainder.find("[org.kde.color][General]") != std::string::npos) {
            if (key == "Color") {
                // Stored as "r,g,b".
                int r = 0, g = 0, b = 0;
                if (std::sscanf(value.c_str(), "%d,%d,%d", &r, &g, &b) == 3) {
                    c.hasColor = true;
                    auto clamp8 = [](int v) -> uint8_t { return (uint8_t)(v < 0 ? 0 : (v > 255 ? 255 : v)); };
                    c.colorR = clamp8(r);
                    c.colorG = clamp8(g);
                    c.colorB = clamp8(b);
                }
            }
        }
    }

    std::vector<DesktopBackground> result;
    for (const auto& [id, c] : containments) {
        // Only desktop containments carry a wallpaper (image or explicit color).
        if (c.imagePath.empty() && !c.hasColor)
            continue;

        DesktopBackground bg;
        bg.monitorIndex = c.lastScreen >= 0 ? c.lastScreen : id;
        bg.imagePath = c.imagePath;
        bg.fillMode = c.hasFillMode ? fillModeFromKde(c.fillMode) : DesktopFillMode::Fill;
        bg.colorR = c.colorR;
        bg.colorG = c.colorG;
        bg.colorB = c.colorB;
        result.push_back(std::move(bg));
    }

    return DesktopBackgroundList(std::move(result));
}

}
