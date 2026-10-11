// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#include "ScreenPlayCore/desktopbackground.h"

#include <string>
#include <utility>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <objbase.h>
#include <shobjidl.h> // IDesktopWallpaper
#include <windows.h>

// Windows desktop-background reader. Prefers the per-monitor IDesktopWallpaper
// COM API (Windows 8+); falls back to the single global HKCU wallpaper reported
// for every monitor when COM is unavailable. Qt-free by design (see
// desktopbackground.h) so it can also be compiled into the Godot GDExtension.
namespace ScreenPlay {

namespace {

    std::string wideToUtf8(const wchar_t* wide)
    {
        if (!wide || wide[0] == L'\0')
            return { };
        const int len = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
        if (len <= 1)
            return { };
        std::string out(static_cast<size_t>(len - 1), '\0');
        WideCharToMultiByte(CP_UTF8, 0, wide, -1, out.data(), len, nullptr, nullptr);
        return out;
    }

    DesktopFillMode fillModeFromPosition(DESKTOP_WALLPAPER_POSITION pos)
    {
        switch (pos) {
        case DWPOS_CENTER:
            return DesktopFillMode::Center;
        case DWPOS_TILE:
            return DesktopFillMode::Tile;
        case DWPOS_STRETCH:
            return DesktopFillMode::Stretch;
        case DWPOS_FIT:
            return DesktopFillMode::Fit;
        case DWPOS_FILL:
            return DesktopFillMode::Fill;
        case DWPOS_SPAN:
            return DesktopFillMode::Span;
        default:
            return DesktopFillMode::Fill;
        }
    }

    // Reads the HKCU registry wallpaper as one global entry. Used as a fallback
    // and to synthesize a rect when COM enumeration is unavailable.
    DesktopBackground readRegistryGlobal()
    {
        DesktopBackground bg;

        HKEY key = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Desktop", 0, KEY_READ, &key) == ERROR_SUCCESS) {
            wchar_t buffer[MAX_PATH] = { };
            DWORD size = sizeof(buffer);
            DWORD type = 0;
            if (RegQueryValueExW(key, L"WallPaper", nullptr, &type, reinterpret_cast<LPBYTE>(buffer), &size) == ERROR_SUCCESS
                && (type == REG_SZ || type == REG_EXPAND_SZ)) {
                bg.imagePath = wideToUtf8(buffer);
            }

            wchar_t styleBuf[16] = { };
            size = sizeof(styleBuf);
            int style = 10; // fill
            if (RegQueryValueExW(key, L"WallpaperStyle", nullptr, nullptr, reinterpret_cast<LPBYTE>(styleBuf), &size) == ERROR_SUCCESS)
                style = _wtoi(styleBuf);

            wchar_t tileBuf[16] = { };
            size = sizeof(tileBuf);
            bool tiled = false;
            if (RegQueryValueExW(key, L"TileWallpaper", nullptr, nullptr, reinterpret_cast<LPBYTE>(tileBuf), &size) == ERROR_SUCCESS)
                tiled = _wtoi(tileBuf) != 0;

            switch (style) {
            case 10:
                bg.fillMode = DesktopFillMode::Fill;
                break;
            case 6:
                bg.fillMode = DesktopFillMode::Fit;
                break;
            case 2:
                bg.fillMode = DesktopFillMode::Stretch;
                break;
            case 22:
                bg.fillMode = DesktopFillMode::Span;
                break;
            case 0:
            default:
                bg.fillMode = tiled ? DesktopFillMode::Tile : DesktopFillMode::Center;
                break;
            }
            RegCloseKey(key);
        }

        HKEY colorKey = nullptr;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Control Panel\\Colors", 0, KEY_READ, &colorKey) == ERROR_SUCCESS) {
            wchar_t colorBuf[64] = { };
            DWORD size = sizeof(colorBuf);
            if (RegQueryValueExW(colorKey, L"Background", nullptr, nullptr, reinterpret_cast<LPBYTE>(colorBuf), &size) == ERROR_SUCCESS) {
                int r = 0, g = 0, b = 0;
                if (swscanf_s(colorBuf, L"%d %d %d", &r, &g, &b) == 3) {
                    bg.colorR = static_cast<uint8_t>(r < 0 ? 0 : (r > 255 ? 255 : r));
                    bg.colorG = static_cast<uint8_t>(g < 0 ? 0 : (g > 255 ? 255 : g));
                    bg.colorB = static_cast<uint8_t>(b < 0 ? 0 : (b > 255 ? 255 : b));
                }
            }
            RegCloseKey(colorKey);
        }
        return bg;
    }

}

DesktopBackgroundList readDesktopBackgrounds()
{
    // COM may already be initialized on this thread; tolerate RPC_E_CHANGED_MODE.
    const HRESULT coInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool shouldUninit = SUCCEEDED(coInit);

    std::vector<DesktopBackground> result;

    IDesktopWallpaper* wallpaper = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_DesktopWallpaper, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&wallpaper));
    if (SUCCEEDED(hr) && wallpaper) {
        DESKTOP_WALLPAPER_POSITION position = DWPOS_FILL;
        wallpaper->GetPosition(&position);
        const DesktopFillMode fill = fillModeFromPosition(position);
        const bool spanning = position == DWPOS_SPAN;

        // Global solid background color, shared by every monitor.
        uint8_t colorR = 0, colorG = 0, colorB = 0;
        COLORREF bgColor = 0;
        if (SUCCEEDED(wallpaper->GetBackgroundColor(&bgColor))) {
            colorR = GetRValue(bgColor);
            colorG = GetGValue(bgColor);
            colorB = GetBValue(bgColor);
        }

        UINT count = 0;
        if (SUCCEEDED(wallpaper->GetMonitorDevicePathCount(&count)) && count > 0) {
            for (UINT i = 0; i < count; ++i) {
                LPWSTR monitorId = nullptr;
                if (FAILED(wallpaper->GetMonitorDevicePathAt(i, &monitorId)) || !monitorId)
                    continue;

                DesktopBackground bg;
                bg.monitorIndex = static_cast<int>(i);
                bg.fillMode = fill;
                bg.spanning = spanning;
                bg.colorR = colorR;
                bg.colorG = colorG;
                bg.colorB = colorB;

                RECT rect = { };
                if (SUCCEEDED(wallpaper->GetMonitorRECT(monitorId, &rect))) {
                    bg.x = rect.left;
                    bg.y = rect.top;
                    bg.width = rect.right - rect.left;
                    bg.height = rect.bottom - rect.top;
                }

                LPWSTR path = nullptr;
                if (SUCCEEDED(wallpaper->GetWallpaper(monitorId, &path)) && path) {
                    bg.imagePath = wideToUtf8(path);
                    CoTaskMemFree(path);
                }

                CoTaskMemFree(monitorId);

                // Skip phantom/duplicate monitor ids with no geometry.
                if (bg.width > 0 && bg.height > 0)
                    result.push_back(std::move(bg));
            }
        }
        wallpaper->Release();
    }

    // Fallback: no per-monitor data. Report the registry global wallpaper across
    // the whole virtual desktop.
    if (result.empty()) {
        DesktopBackground bg = readRegistryGlobal();
        bg.x = GetSystemMetrics(SM_XVIRTUALSCREEN);
        bg.y = GetSystemMetrics(SM_YVIRTUALSCREEN);
        bg.width = GetSystemMetrics(SM_CXVIRTUALSCREEN);
        bg.height = GetSystemMetrics(SM_CYVIRTUALSCREEN);
        bg.spanning = true;
        result.push_back(std::move(bg));
    }

    if (shouldUninit)
        CoUninitialize();

    return DesktopBackgroundList(std::move(result));
}

}
