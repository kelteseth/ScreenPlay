// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <cstdlib>
#include <string>

namespace ScreenPlay {

// Set by an --isolated-appdata run. Every process the manager starts inherits
// it, so a test run's wallpapers and widgets never connect to a ScreenPlay the
// user has open: Windows lets several pipe servers share one name.
inline constexpr const char* ipcServerNameVariable = "SCREENPLAY_IPC_NAME";

// The local socket the manager listens on and every wallpaper and widget
// connects to. Not "ScreenPlay": on Linux Qt binds the socket at
// <temp>/<name>, and <temp>/ScreenPlay is the app's log directory.
inline std::string ipcServerName()
{
#if defined(_MSC_VER)
    char* name = nullptr;
    size_t length = 0;
    if (_dupenv_s(&name, &length, ipcServerNameVariable) == 0 && name) {
        std::string value(name);
        std::free(name);
        if (!value.empty())
            return value;
    }
#else
    if (const char* name = std::getenv(ipcServerNameVariable); name && *name)
        return name;
#endif
    return "ScreenPlayIPC";
}

}
