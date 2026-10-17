// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QUrl>
#include <QUrlQuery>

#include <functional>

namespace TwitchApi {

// Registered as a public client on dev.twitch.tv, so it is not a secret.
inline constexpr auto clientId = "0uk6ksvhg5qg00smquw6exu4mbeyc4";
inline constexpr auto scopes = "user:read:follows";
inline constexpr auto service = "twitch";
inline const QUrl deviceUrl { "https://id.twitch.tv/oauth2/device" };
inline const QUrl tokenUrl { "https://id.twitch.tv/oauth2/token" };
inline const QUrl validateUrl { "https://id.twitch.tv/oauth2/validate" };
inline const QUrl revokeUrl { "https://id.twitch.tv/oauth2/revoke" };

using JsonHandler = std::function<void(int status, const QJsonObject& json)>;

void get(QNetworkAccessManager& network, QObject* context, const QUrl& url, const QString& accessToken, JsonHandler handler);
void post(QNetworkAccessManager& network, QObject* context, const QUrl& url, const QUrlQuery& form, JsonHandler handler);

}
