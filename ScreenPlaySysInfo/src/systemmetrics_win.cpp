// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/systemmetrics.h"

// Qt-free native lib: use <windows.h> directly, not Qt's <qt_windows.h>. The
// target already defines WIN32_LEAN_AND_MEAN and NOMINMAX (what qt_windows.h
// sets), and this lib has no Qt include path. <windows.h> pulls in sysinfoapi.h
// for GlobalMemoryStatusEx.
#include <windows.h>

namespace ScreenPlaySysInfo {

MemoryStatus readMemoryStatus()
{
    MemoryStatus out;
    MEMORYSTATUSEX status { };
    status.dwLength = sizeof(MEMORYSTATUSEX); // needed for the internal api
    if (!GlobalMemoryStatusEx(&status))
        return out;

    out.valid = true;
    out.totalPhysical = status.ullTotalPhys;
    out.usedPhysical = status.ullTotalPhys - status.ullAvailPhys;
    out.totalPaging = status.ullTotalPageFile;
    out.usedPaging = status.ullTotalPageFile - status.ullAvailPageFile;
    out.totalVirtual = status.ullTotalVirtual;
    out.usedVirtual = status.ullTotalVirtual - status.ullAvailVirtual;
    out.usagePercent = float(status.dwMemoryLoad);
    return out;
}

BatteryStatus readBatteryStatus()
{
    BatteryStatus out;
    SYSTEM_POWER_STATUS status { };
    if (!GetSystemPowerStatus(&status))
        return out;

    out.valid = true;
    // BatteryFlag bit 128 == "no system battery".
    out.hasBattery = !(status.BatteryFlag & 128) && status.BatteryLifePercent != 255;
    out.percent = status.BatteryLifePercent == 255 ? -1 : int(status.BatteryLifePercent);
    out.acConnected = status.ACLineStatus == 1;
    // Bit 8 of BatteryFlag == charging.
    out.charging = (status.BatteryFlag & 8) != 0;
    out.secondsLeft = status.BatteryLifeTime == DWORD(-1) ? -1 : int(status.BatteryLifeTime);
    return out;
}

int64_t readUptimeSeconds()
{
    return int64_t(GetTickCount64() / 1000);
}

} // namespace ScreenPlaySysInfo
