// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/audiolog.h"

#include <mutex>

namespace ScreenPlaySysInfo {

namespace {
    // Messages are emitted from the capture backends' own threads (the
    // PipeWire loop, the Core Audio IO thread) while a host may install its
    // handler on the main thread.
    std::mutex g_handlerMutex;
    LogHandler g_handler;
}

void setLogHandler(LogHandler handler)
{
    std::lock_guard lock(g_handlerMutex);
    g_handler = std::move(handler);
}

LogStream::~LogStream()
{
    LogHandler handler;
    {
        std::lock_guard lock(g_handlerMutex);
        handler = g_handler;
    }
    if (handler)
        handler(m_level, m_stream.str());
}

} // namespace ScreenPlaySysInfo
