// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "tr064client.h"

#include <QCryptographicHash>
#include <QLoggingCategory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include <optional>
#include <utility>

Q_LOGGING_CATEGORY(integrationsTr064, "screenplay.integrations.tr064")
// Every request and answer, off by default:
// QT_LOGGING_RULES="screenplay.integrations.tr064.traffic.debug=true"
Q_LOGGING_CATEGORY(integrationsTr064Traffic, "screenplay.integrations.tr064.traffic", QtInfoMsg)

namespace {
constexpr int timeoutMs = 10000;

QByteArray envelope(const QString& serviceType, const QString& action, const Tr064Client::Arguments& arguments)
{
    QString body;
    for (auto it = arguments.cbegin(); it != arguments.cend(); ++it)
        body += QString("<%1>%2</%1>").arg(it.key(), it.value().toHtmlEscaped());
    return QString(R"(<?xml version="1.0" encoding="utf-8"?>)"
                   R"(<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/" s:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/">)"
                   R"(<s:Body><u:%1 xmlns:u="%2">%3</u:%1></s:Body></s:Envelope>)")
        .arg(action, serviceType, body)
        .toUtf8();
}

// The children of <ActionResponse>, or of <UPnPError> for a fault.
Tr064Client::Arguments childElements(const QByteArray& xml, const QString& parent)
{
    Tr064Client::Arguments values;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || reader.name() != parent)
            continue;
        while (reader.readNextStartElement())
            values.insert(reader.name().toString(), reader.readElementText(QXmlStreamReader::IncludeChildElements));
        break;
    }
    return values;
}

QString md5(const QString& text)
{
    return QString::fromLatin1(QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Md5).toHex());
}

std::optional<Tr064Client::Error> replyError(QNetworkReply* reply, const QByteArray& body)
{
    if (reply->error() == QNetworkReply::NoError)
        return std::nullopt;
    using Kind = Tr064Client::Error::Kind;
    const QVariant status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute);
    if (reply->error() == QNetworkReply::AuthenticationRequiredError || status.toInt() == 401)
        return Tr064Client::Error { Kind::Unauthorized, 401, reply->errorString() };
    if (!status.isValid())
        return Tr064Client::Error { Kind::Unreachable, 0, reply->errorString() };
    const Tr064Client::Arguments fault = childElements(body, "UPnPError");
    if (!fault.isEmpty())
        return Tr064Client::Error { Kind::Fault, fault.value("errorCode").toInt(), fault.value("errorDescription") };
    return Tr064Client::Error { Kind::Invalid, status.toInt(), reply->errorString() };
}
}

// The digest login is done here rather than by QNetworkAccessManager: once
// the box refuses a login, Qt keeps the request waiting without asking for
// new credentials, so a wrong password would only show up as a timeout.
Tr064Client::Tr064Client(QObject* parent)
    : QObject(parent)
{
}

Tr064Client::~Tr064Client()
{
    abort();
}

void Tr064Client::setServer(const QUrl& baseUrl, const QString& username, const QString& password)
{
    abort();
    m_baseUrl = baseUrl;
    m_username = username;
    m_password = password;
    m_challenge = { };
    m_network.clearConnectionCache();
}

void Tr064Client::call(const QString& controlPath, const QString& serviceType, const QString& action, const Arguments& arguments,
    std::function<void(std::expected<Arguments, Error>)> handler)
{
    qCDebug(integrationsTr064Traffic).noquote() << ">>" << action << arguments;
    post(controlPath, serviceType, action, envelope(serviceType, action, arguments), false, std::move(handler));
}

// A request without a valid nonce is answered with 401 and a fresh challenge,
// and sent once more with it. A 401 to that one is a refused login.
void Tr064Client::post(const QString& controlPath, const QString& serviceType, const QString& action, const QByteArray& body, bool retried,
    std::function<void(std::expected<Arguments, Error>)> handler)
{
    QUrl url = m_baseUrl;
    url.setPath(controlPath);
    QNetworkRequest request(url);
    request.setTransferTimeout(timeoutMs);
    request.setHeader(QNetworkRequest::ContentTypeHeader, R"(text/xml; charset="utf-8")");
    request.setRawHeader("SOAPAction", QString(R"("%1#%2")").arg(serviceType, action).toUtf8());
    if (!m_challenge.nonce.isEmpty())
        request.setRawHeader("Authorization", authorization("POST", controlPath));
    QNetworkReply* reply = track(m_network.post(request, body));
    connect(reply, &QNetworkReply::finished, this, [=, this, handler = std::move(handler)]() mutable {
        reply->deleteLater();
        m_pending.removeAll(reply);
        const QByteArray answer = reply->readAll();
        if (reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 401 && !retried) {
            m_challenge = parseChallenge(reply->rawHeader("WWW-Authenticate"));
            if (!m_challenge.nonce.isEmpty()) {
                post(controlPath, serviceType, action, body, true, std::move(handler));
                return;
            }
        }
        qCDebug(integrationsTr064Traffic).noquote() << "<<" << action << answer.left(2000);
        if (const std::optional<Error> error = replyError(reply, answer)) {
            qCDebug(integrationsTr064) << action << "failed:" << error->code << error->message;
            handler(std::unexpected(*error));
            return;
        }
        handler(childElements(answer, action + "Response"));
    });
}

void Tr064Client::get(const QUrl& url, std::function<void(std::expected<QByteArray, Error>)> handler)
{
    QUrl target = m_baseUrl;
    target.setPath(url.path());
    target.setQuery(url.query());
    QNetworkRequest request(target);
    request.setTransferTimeout(timeoutMs);
    QNetworkReply* reply = track(m_network.get(request));
    connect(reply, &QNetworkReply::finished, this, [this, reply, handler = std::move(handler)]() {
        reply->deleteLater();
        m_pending.removeAll(reply);
        const QByteArray body = reply->readAll();
        qCDebug(integrationsTr064Traffic).noquote() << "<<" << reply->url().path() << body.left(2000);
        if (const std::optional<Error> error = replyError(reply, body)) {
            qCDebug(integrationsTr064) << reply->url().path() << "failed:" << error->code << error->message;
            handler(std::unexpected(*error));
            return;
        }
        handler(body);
    });
}

void Tr064Client::abort()
{
    const QList<QPointer<QNetworkReply>> pending = std::exchange(m_pending, { });
    for (const QPointer<QNetworkReply>& reply : pending) {
        if (!reply)
            continue;
        reply->disconnect(this);
        reply->abort();
        reply->deleteLater();
    }
}

Tr064Client::Challenge Tr064Client::parseChallenge(const QByteArray& header)
{
    Challenge challenge;
    if (!header.trimmed().startsWith("Digest")) {
        qCWarning(integrationsTr064) << "Unsupported login:" << header;
        return challenge;
    }
    static const QRegularExpression field(R"re((\w+)=(?:"([^"]*)"|([^,\s]*)))re");
    for (const QRegularExpressionMatch& match : field.globalMatch(QString::fromUtf8(header))) {
        const QString name = match.captured(1).toLower();
        const QString value = match.captured(2).isNull() ? match.captured(3) : match.captured(2);
        if (name == "realm")
            challenge.realm = value;
        else if (name == "nonce")
            challenge.nonce = value;
        else if (name == "opaque")
            challenge.opaque = value;
        else if (name == "qop")
            challenge.qop = value.split(',').contains("auth") ? "auth" : QString();
    }
    return challenge;
}

QByteArray Tr064Client::authorization(const QString& method, const QString& uri)
{
    const QString ha1 = md5(QString("%1:%2:%3").arg(m_username, m_challenge.realm, m_password));
    const QString ha2 = md5(QString("%1:%2").arg(method, uri));
    QString header = QString(R"(Digest username="%1", realm="%2", nonce="%3", uri="%4", algorithm=MD5)")
                         .arg(m_username, m_challenge.realm, m_challenge.nonce, uri);
    if (m_challenge.qop.isEmpty()) {
        header += QString(R"(, response="%1")").arg(md5(QString("%1:%2:%3").arg(ha1, m_challenge.nonce, ha2)));
    } else {
        const QString count = QString::number(++m_challenge.count, 16).rightJustified(8, '0');
        const QString cnonce = QString::number(QRandomGenerator::global()->generate64(), 16);
        const QString response = md5(QString("%1:%2:%3:%4:auth:%5").arg(ha1, m_challenge.nonce, count, cnonce, ha2));
        header += QString(R"(, qop=auth, nc=%1, cnonce="%2", response="%3")").arg(count, cnonce, response);
    }
    if (!m_challenge.opaque.isEmpty())
        header += QString(R"(, opaque="%1")").arg(m_challenge.opaque);
    return header.toUtf8();
}

QNetworkReply* Tr064Client::track(QNetworkReply* reply)
{
    m_pending.append(reply);
    return reply;
}

#include "moc_tr064client.cpp"
