// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QString>
#include <QUrl>

namespace HomeAssistantApi {

inline constexpr auto service = "homeassistant";

// Accepts what users copy from the browser, "homeassistant.local:8123" or
// "https://example.ui.nabu.casa/lovelace/0", and turns it into the
// WebSocket endpoint.
inline QUrl websocketUrl(const QString& serverUrl)
{
    QString text = serverUrl.trimmed();
    if (!text.contains("://"))
        text.prepend("http://");
    QUrl url(text);
    if (url.scheme() == "https" || url.scheme() == "wss")
        url.setScheme("wss");
    else
        url.setScheme("ws");
    url.setPath("/api/websocket");
    url.setQuery(QString());
    url.setFragment(QString());
    return url;
}

}
