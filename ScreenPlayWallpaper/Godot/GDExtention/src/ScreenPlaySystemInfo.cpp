// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySystemInfo.h"

#include "godot_cpp/core/class_db.hpp"

#include "ScreenPlaySysInfo/systemmetrics.h"

#include <algorithm>

using namespace godot;

ScreenPlaySystemInfo::ScreenPlaySystemInfo()
{
    refresh();
}

void ScreenPlaySystemInfo::set_tick_rate(int tickRate)
{
    m_tickRate = std::max(100, tickRate);
}

void ScreenPlaySystemInfo::_process(double delta)
{
    m_elapsed += delta * 1000.0;
    if (m_elapsed < double(m_tickRate))
        return;
    m_elapsed = 0.0;
    refresh();
}

void ScreenPlaySystemInfo::refresh()
{
    bool changed = false;

    const auto memory = ScreenPlaySysInfo::readMemoryStatus();
    if (memory.valid) {
        if (m_memoryTotal != memory.totalPhysical || m_memoryUsed != memory.usedPhysical
            || m_swapTotal != memory.totalPaging || m_swapUsed != memory.usedPaging) {
            m_memoryTotal = memory.totalPhysical;
            m_memoryUsed = memory.usedPhysical;
            m_swapTotal = memory.totalPaging;
            m_swapUsed = memory.usedPaging;
            m_memoryUsage = memory.usagePercent;
            changed = true;
        }
    }

    const auto battery = ScreenPlaySysInfo::readBatteryStatus();
    if (battery.valid) {
        if (m_hasBattery != battery.hasBattery || m_batteryPercent != battery.percent
            || m_batteryCharging != battery.charging || m_acConnected != battery.acConnected
            || m_batterySecondsLeft != battery.secondsLeft) {
            m_hasBattery = battery.hasBattery;
            m_batteryPercent = battery.percent;
            m_batteryCharging = battery.charging;
            m_acConnected = battery.acConnected;
            m_batterySecondsLeft = battery.secondsLeft;
            changed = true;
        }
    }

    const int64_t uptime = ScreenPlaySysInfo::readUptimeSeconds();
    if (uptime != m_uptimeSeconds) {
        m_uptimeSeconds = uptime;
        changed = true;
    }

    if (changed)
        emit_signal("changed");
}

void ScreenPlaySystemInfo::_bind_methods()
{
    ClassDB::bind_method(D_METHOD("refresh"), &ScreenPlaySystemInfo::refresh);

    ClassDB::bind_method(D_METHOD("set_tick_rate", "tick_rate"), &ScreenPlaySystemInfo::set_tick_rate);
    ClassDB::bind_method(D_METHOD("get_tick_rate"), &ScreenPlaySystemInfo::get_tick_rate);
    ADD_PROPERTY(PropertyInfo(Variant::INT, "tick_rate", PROPERTY_HINT_RANGE, "100,60000,100"), "set_tick_rate", "get_tick_rate");

    ClassDB::bind_method(D_METHOD("get_memory_usage"), &ScreenPlaySystemInfo::get_memory_usage);
    ClassDB::bind_method(D_METHOD("get_memory_total"), &ScreenPlaySystemInfo::get_memory_total);
    ClassDB::bind_method(D_METHOD("get_memory_used"), &ScreenPlaySystemInfo::get_memory_used);
    ClassDB::bind_method(D_METHOD("get_swap_total"), &ScreenPlaySystemInfo::get_swap_total);
    ClassDB::bind_method(D_METHOD("get_swap_used"), &ScreenPlaySystemInfo::get_swap_used);

    ClassDB::bind_method(D_METHOD("get_has_battery"), &ScreenPlaySystemInfo::get_has_battery);
    ClassDB::bind_method(D_METHOD("get_battery_percent"), &ScreenPlaySystemInfo::get_battery_percent);
    ClassDB::bind_method(D_METHOD("get_battery_charging"), &ScreenPlaySystemInfo::get_battery_charging);
    ClassDB::bind_method(D_METHOD("get_ac_connected"), &ScreenPlaySystemInfo::get_ac_connected);
    ClassDB::bind_method(D_METHOD("get_battery_seconds_left"), &ScreenPlaySystemInfo::get_battery_seconds_left);

    ClassDB::bind_method(D_METHOD("get_uptime_seconds"), &ScreenPlaySystemInfo::get_uptime_seconds);

    ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "memory_usage", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_memory_usage");
    ADD_PROPERTY(PropertyInfo(Variant::BOOL, "has_battery", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_has_battery");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "battery_percent", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_battery_percent");
    ADD_PROPERTY(PropertyInfo(Variant::INT, "uptime_seconds", PROPERTY_HINT_NONE, "", PROPERTY_USAGE_READ_ONLY), "", "get_uptime_seconds");

    ADD_SIGNAL(MethodInfo("changed"));
}
