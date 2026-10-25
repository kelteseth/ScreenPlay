// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QList>
#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QPointer>
#include <QUrl>

#include <expected>
#include <functional>

class QNetworkReply;

// SOAP calls to a router's TR-064 interface (the FRITZ!Box one), with the
// HTTP digest login it asks for. Requests run one after another per call
// site; abort() drops every pending one without calling its handler, so a
// handler never runs for a server that was replaced in the meantime.
class Tr064Client : public QObject {
    Q_OBJECT
    Q_CLASSINFO("RegisterEnumClassesUnscoped", "false")

public:
    struct Error {
        enum class Kind {
            // The user name or password was refused.
            Unauthorized,
            // No answer: wrong address, the box is off, or TR-064 is disabled.
            Unreachable,
            // The box answered with a SOAP fault, see code.
            Fault,
            Invalid,
        };
        Kind kind = Kind::Invalid;
        int code = 0;
        QString message;
    };
    using Arguments = QMap<QString, QString>;

    explicit Tr064Client(QObject* parent = nullptr);
    ~Tr064Client() override;

    void setServer(const QUrl& baseUrl, const QString& username, const QString& password);
    QUrl baseUrl() const { return m_baseUrl; }

    void call(const QString& controlPath, const QString& serviceType, const QString& action, const Arguments& arguments,
        std::function<void(std::expected<Arguments, Error>)> handler);
    // Fetches a file the box named in an answer, such as the call list. Only
    // its path and query are used, since the box names itself by its LAN
    // address, which may not be the one we reach it under.
    void get(const QUrl& url, std::function<void(std::expected<QByteArray, Error>)> handler);
    void abort();

private:
    struct Challenge {
        QString realm;
        QString nonce;
        QString opaque;
        QString qop;
        quint32 count = 0;
    };

    void post(const QString& controlPath, const QString& serviceType, const QString& action, const QByteArray& body, bool retried,
        std::function<void(std::expected<Arguments, Error>)> handler);
    static Challenge parseChallenge(const QByteArray& header);
    QByteArray authorization(const QString& method, const QString& uri);
    QNetworkReply* track(QNetworkReply* reply);

private:
    QNetworkAccessManager m_network;
    QList<QPointer<QNetworkReply>> m_pending;
    QUrl m_baseUrl;
    QString m_username;
    QString m_password;
    // The box's last digest challenge, reused until it asks for a new one.
    Challenge m_challenge;
};
