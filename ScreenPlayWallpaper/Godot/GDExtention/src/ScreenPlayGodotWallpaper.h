// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "godot_cpp/classes/node.hpp"
#include "godot_cpp/classes/scene_tree.hpp"
#include "godot_cpp/classes/viewport.hpp"
#include "godot_cpp/classes/window.hpp"
#include "godot_cpp/variant/dictionary.hpp"
#include "godot_cpp/variant/string.hpp"
#include "godot_cpp/variant/vector2.hpp"

#include <deque>
#include <string>

#include "LocalSocket.h"
#include "ScreenPlayCore/ipcframebuffer.h"

#if defined(_WIN32)
#include "windowsintegration.h"
#elif defined(__APPLE__)
#include "macintegration.h"
#endif

class ScreenPlayGodotWallpaper : public godot::Node {
    GDCLASS(ScreenPlayGodotWallpaper, Node)

public:
    bool init(int activeScreen);
    bool connect_to_named_pipe();
    bool send_welcome();
    bool writeToPipe(const godot::String& message);
    godot::String read_from_pipe();

    godot::PackedInt64Array get_activeScreensList() const;
    void set_activeScreensList(const godot::PackedInt64Array& screens);
    godot::String get_projectPath() const;
    void set_projectPath(const godot::String& path);
    godot::String get_appID() const;
    void set_appID(const godot::String& id);
    float get_volume() const;
    void set_volume(float vol);
    bool get_checkWallpaperVisible() const;
    void set_checkWallpaperVisible(bool visible);
    bool get_screenPlayConnected() const;
    bool get_pipeConnected() const;
    bool send_ping();
    void exit();

    // Desktop background of this wallpaper's monitor, for the startup crossfade.
    // See ScreenPlayCore/desktopbackground.h (shared with the Qt endpoints).
    godot::Dictionary get_desktop_background();

    godot::String get_projectPackageFile() const;
    void set_projectPackageFile(const godot::String& projectPackageFile);

    godot::String get_fps() const;
    void set_fps(const godot::String& fps);

    float get_scale3d() const;
    void set_scale3d(float scale);

    godot::String get_scale3dMode() const;
    void set_scale3dMode(const godot::String& mode);

    godot::String get_fullPckPath() const;

    void _ready() override;

protected:
    static void _bind_methods();

private:
#if defined(_WIN32)
    bool configureWindowGeometry();
    void hideFromTaskbar(HWND hwnd);
#endif

private:
    godot::String m_appID = "";
    godot::String m_projectPath = "";
    godot::String m_projectPackageFile = "";
#if defined(_WIN32)
    ScreenPlay::WindowsIntegration m_windowsIntegration;
#elif defined(__APPLE__)
    void* m_macWindowHandle = nullptr;
#endif
    double m_timesinceLastRead = 0.0;
    bool m_pipeConnected = false;
    bool m_screenPlayConnected = false;
    LocalSocket m_localSocket;
    // Same frame reassembly as the Qt endpoints (ScreenPlayCoreIpcLib):
    // socket reads arrive coalesced or split, never one-message-per-read.
    ScreenPlay::IpcFrameBuffer m_frameBuffer;
    std::deque<std::string> m_pendingMessages;

    godot::PackedInt64Array m_activeScreensList;
    float m_volume = 1.0f;
    bool m_checkWallpaperVisible = false;
    godot::String m_fps = "60";
    float m_scale3d = 1.0f;
    godot::String m_scale3dMode = "0"; // 0=Bilinear, 1=FSR1, 2=FSR2
};
