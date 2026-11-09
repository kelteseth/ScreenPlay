// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only
#pragma once

#include "godot_cpp/classes/node.hpp"

/// @brief Exposes memory, battery and uptime to Godot wallpapers.
///
/// Reads through ScreenPlaySysInfo::systemmetrics, the same Qt-free backend the
/// QML RAM/Battery/Uptime types use, so a Godot wallpaper and a QML widget
/// always report identical numbers.
///
/// Values refresh on a tick_rate interval rather than every frame, because the
/// underlying counters only move that fast. Anything the platform cannot answer
/// keeps its unknown default (-1, or false for has_battery) instead of a
/// fabricated number.
///
/// Usage from GDScript:
/// @code
///     var info = ScreenPlaySystemInfo.new()
///     add_child(info)
///     info.changed.connect(func(): label.text = "%d%%" % info.memory_usage)
/// @endcode
class ScreenPlaySystemInfo : public godot::Node {
    GDCLASS(ScreenPlaySystemInfo, Node)

public:
    ScreenPlaySystemInfo();

    void _process(double delta) override;

    /// @brief Milliseconds between refreshes. Clamped to at least 100 ms.
    void set_tick_rate(int tickRate);
    int get_tick_rate() const { return m_tickRate; }

    /// @brief Physical memory in use, in percent. -1 when unknown.
    float get_memory_usage() const { return m_memoryUsage; }
    int64_t get_memory_total() const { return int64_t(m_memoryTotal); }
    int64_t get_memory_used() const { return int64_t(m_memoryUsed); }
    int64_t get_swap_total() const { return int64_t(m_swapTotal); }
    int64_t get_swap_used() const { return int64_t(m_swapUsed); }

    bool get_has_battery() const { return m_hasBattery; }
    int get_battery_percent() const { return m_batteryPercent; }
    bool get_battery_charging() const { return m_batteryCharging; }
    bool get_ac_connected() const { return m_acConnected; }
    /// @brief Estimated battery runtime in seconds, -1 when unknown.
    int get_battery_seconds_left() const { return m_batterySecondsLeft; }

    /// @brief Seconds since boot, -1 when unknown.
    int64_t get_uptime_seconds() const { return m_uptimeSeconds; }

    /// @brief Refreshes every value immediately, outside the tick interval.
    void refresh();

protected:
    static void _bind_methods();

private:
    int m_tickRate = 1000;
    double m_elapsed = 0.0;

    float m_memoryUsage = -1.0f;
    uint64_t m_memoryTotal = 0;
    uint64_t m_memoryUsed = 0;
    uint64_t m_swapTotal = 0;
    uint64_t m_swapUsed = 0;

    bool m_hasBattery = false;
    int m_batteryPercent = -1;
    bool m_batteryCharging = false;
    bool m_acConnected = false;
    int m_batterySecondsLeft = -1;

    int64_t m_uptimeSeconds = -1;
};
