// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "twitchapi.h"

#include <QJsonDocument>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QNetworkRequest>

Q_LOGGING_CATEGORY(integrationsTwitchApi, "screenplay.integrations.twitch.api")

namespace TwitchApi {

namespace {
    void finish(QNetworkReply* reply, QObject* context, JsonHandler handler)
    {
        QObject::connect(reply, &QNetworkReply::finished, context, [reply, handler = std::move(handler)]() {
            reply->deleteLater();
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (status == 0)
                qCWarning(integrationsTwitchApi) << reply->url().toString(QUrl::RemoveQuery) << reply->errorString();
            handler(status, QJsonDocument::fromJson(reply->readAll()).object());
        });
    }
}

void get(QNetworkAccessManager& network, QObject* context, const QUrl& url, const QString& accessToken, JsonHandler handler)
{
    QNetworkRequest request(url);
    request.setRawHeader("Client-Id", clientId);
    // The validate endpoint wants "OAuth", Helix wants "Bearer".
    const QByteArray scheme = url.host() == validateUrl.host() ? "OAuth " : "Bearer ";
    request.setRawHeader("Authorization", scheme + accessToken.toUtf8());
    finish(network.get(request), context, std::move(handler));
}

void post(QNetworkAccessManager& network, QObject* context, const QUrl& url, const QUrlQuery& form, JsonHandler handler)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    finish(network.post(request, form.toString(QUrl::FullyEncoded).toUtf8()), context, std::move(handler));
}

}
