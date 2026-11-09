// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <functional>
#include <ostream>
#include <sstream>
#include <string>

// Diagnostics sink for the Qt-free capture library. The library cannot log on
// its own, so each host installs a handler: the Qt module forwards into its
// QLoggingCategory, the Godot extension into godot::UtilityFunctions. With no
// handler installed every message is discarded.
namespace ScreenPlaySysInfo {

enum class LogLevel {
    Debug,
    Info,
    Warning
};

using LogHandler = std::function<void(LogLevel, const std::string&)>;

void setLogHandler(LogHandler handler);

// Collects one message and hands it to the installed handler on destruction, so
// call sites keep reading like the streaming logging they replaced.
class LogStream {
public:
    explicit LogStream(LogLevel level)
        : m_level(level)
    {
    }
    ~LogStream();

    LogStream(const LogStream&) = delete;
    LogStream& operator=(const LogStream&) = delete;

    template <typename T>
    LogStream& operator<<(const T& value)
    {
        if (!m_empty)
            m_stream << ' ';
        m_stream << value;
        m_empty = false;
        return *this;
    }

    // Lets call sites keep using manipulators such as std::hex.
    LogStream& operator<<(std::ostream& (*manipulator)(std::ostream&))
    {
        m_stream << manipulator;
        return *this;
    }

private:
    LogLevel m_level;
    std::ostringstream m_stream;
    bool m_empty = true;
};

inline LogStream logDebug() { return LogStream(LogLevel::Debug); }
inline LogStream logInfo() { return LogStream(LogLevel::Info); }
inline LogStream logWarning() { return LogStream(LogLevel::Warning); }

} // namespace ScreenPlaySysInfo
