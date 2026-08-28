// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "ScreenPlaySysInfo/audiolog.h"

namespace ScreenPlaySysInfo {

namespace {
    LogHandler g_handler;
}

void setLogHandler(LogHandler handler)
{
    g_handler = std::move(handler);
}

LogStream::~LogStream()
{
    if (g_handler)
        g_handler(m_level, m_stream.str());
}

} // namespace ScreenPlaySysInfo
