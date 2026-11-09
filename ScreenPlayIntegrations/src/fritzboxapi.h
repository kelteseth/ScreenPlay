// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDateTime>
#include <QHash>
#include <QList>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QXmlStreamReader>

#include <optional>

// The parts of AVM's TR-064 interface and call monitor the FRITZ!Box widgets
// use. Control paths are fixed on every FRITZ!Box, so tr64desc.xml is not read.
namespace FritzBoxApi {
inline constexpr const char* service = "fritzbox";
inline constexpr int port = 49000;
// Off until someone dials #96*5* on a phone connected to the box.
inline constexpr quint16 callMonitorPort = 1012;
inline constexpr int maxCalls = 20;

struct Service {
    const char* type;
    const char* controlPath;
};
inline constexpr Service deviceInfo { "urn:dslforum-org:service:DeviceInfo:1", "/upnp/control/deviceinfo" };
inline constexpr Service wanCommon { "urn:dslforum-org:service:WANCommonInterfaceConfig:1", "/upnp/control/wancommonifconfig1" };
inline constexpr Service wanIp { "urn:dslforum-org:service:WANIPConnection:1", "/upnp/control/wanipconnection1" };
inline constexpr Service wanPpp { "urn:dslforum-org:service:WANPPPConnection:1", "/upnp/control/wanpppconn1" };
inline constexpr Service hosts { "urn:dslforum-org:service:Hosts:1", "/upnp/control/hosts" };
inline constexpr Service onTel { "urn:dslforum-org:service:X_AVM-DE_OnTel:1", "/upnp/control/x_contact" };
inline constexpr Service voip { "urn:dslforum-org:service:X_VoIP:1", "/upnp/control/x_voip" };

/*!
    \namespace FritzBoxApi::Phone
    \inmodule ScreenPlayIntegrations
    \brief The keys of an account's IP phone: in its details, and the password
           in its secret.
*/
namespace Phone {
    inline constexpr const char* username = "phoneUsername";
    inline constexpr const char* name = "phoneName";
    inline constexpr const char* number = "phoneNumber";
    inline constexpr const char* registrar = "phoneRegistrar";
    inline constexpr const char* registrarPort = "phoneRegistrarPort";
    inline constexpr const char* password = "phonePassword";
}

// The address the user typed, which may carry a port, as the TR-064 base URL.
inline QUrl baseUrl(const QString& host)
{
    const QUrl input = QUrl::fromUserInput(host.trimmed());
    QUrl url;
    url.setScheme("http");
    url.setHost(input.host());
    url.setPort(input.port(port));
    return url;
}

// The text children of every <tag> element.
inline QList<QMap<QString, QString>> items(const QByteArray& xml, QStringView tag)
{
    QList<QMap<QString, QString>> result;
    QXmlStreamReader reader(xml);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || reader.name() != tag)
            continue;
        QMap<QString, QString> item;
        while (reader.readNextStartElement())
            item.insert(reader.name().toString(), reader.readElementText(QXmlStreamReader::IncludeChildElements));
        result.append(item);
    }
    return result;
}

// The online monitor's comma separated samples, which come newest first,
// oldest first.
inline QVariantList samples(const QString& list)
{
    QVariantList values;
    const QStringList parts = list.split(',', Qt::SkipEmptyParts);
    for (auto it = parts.crbegin(); it != parts.crend(); ++it)
        values.append(it->trimmed().toLongLong());
    return values;
}

// "+49 30 1234567" and "030 1234567" are the same number. The last nine
// digits match across both forms without knowing the country code.
inline QString numberKey(const QString& number)
{
    QString digits;
    for (const QChar c : number) {
        if (c.isDigit())
            digits.append(c);
    }
    return digits.size() > 9 ? digits.right(9) : digits;
}

/*!
    \brief Every number of every contact in the phone book \a xml: name and
           number.
*/
inline QVariantList phonebookEntries(const QByteArray& xml)
{
    QVariantList entries;
    QXmlStreamReader reader(xml);
    QString name;
    QStringList numbers;
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            if (reader.name() == u"contact") {
                name.clear();
                numbers.clear();
            } else if (reader.name() == u"realName") {
                name = reader.readElementText().trimmed();
            } else if (reader.name() == u"number") {
                numbers.append(reader.readElementText());
            }
        } else if (reader.isEndElement() && reader.name() == u"contact" && !name.isEmpty()) {
            for (const QString& number : std::as_const(numbers)) {
                if (!numberKey(number).isEmpty())
                    entries.append(QVariantMap { { "name", name }, { "number", number.trimmed() } });
            }
        }
    }
    return entries;
}

inline QHash<QString, QString> phonebook(const QByteArray& xml)
{
    QHash<QString, QString> names;
    for (const QVariant& entry : phonebookEntries(xml)) {
        const QVariantMap contact = entry.toMap();
        names.insert(numberKey(contact.value("number").toString()), contact.value("name").toString());
    }
    return names;
}

/*!
    \brief The IP phones in \a xml, the answer of \c X_AVM-DE_GetClients:
           username, name, number (the internal one, like "**620"), registrar
           and registrarPort.
*/
inline QVariantList ipPhones(const QString& xml)
{
    QVariantList phones;
    for (const QMap<QString, QString>& client : items(xml.toUtf8(), u"Item")) {
        const QString username = client.value("X_AVM-DE_ClientUsername");
        if (username.isEmpty())
            continue;
        const QString internal = client.value("X_AVM-DE_InternalNumber");
        phones.append(QVariantMap {
            { "username", username },
            { "name", client.value("X_AVM-DE_PhoneName", username) },
            { "number", internal.isEmpty() ? QString() : "**" + internal },
            { "registrar", client.value("X_AVM-DE_ClientRegistrar") },
            { "registrarPort", client.value("X_AVM-DE_ClientRegistrarPort", "5060").toInt() },
        });
    }
    return phones;
}

// The call list, newest first: direction ("incoming", "missed", "outgoing",
// "rejected"), number, name (from the box's phone book), device, date and
// durationMinutes.
inline QVariantList callList(const QByteArray& xml)
{
    QVariantList calls;
    for (const QMap<QString, QString>& call : items(xml, u"Call")) {
        QString direction;
        switch (call.value("Type").toInt()) {
        case 1:
        case 9:
            direction = "incoming";
            break;
        case 2:
            direction = "missed";
            break;
        case 3:
        case 11:
            direction = "outgoing";
            break;
        case 10:
            direction = "rejected";
            break;
        default:
            continue;
        }
        const QStringList duration = call.value("Duration").split(':');
        const int minutes = duration.size() == 2 ? duration.at(0).toInt() * 60 + duration.at(1).toInt() : 0;
        calls.append(QVariantMap {
            { "id", call.value("Id") },
            { "direction", direction },
            { "number", direction == "outgoing" ? call.value("Called") : call.value("Caller") },
            { "name", call.value("Name") },
            { "device", call.value("Device") },
            { "date", QDateTime::fromString(call.value("Date"), u"dd.MM.yy hh:mm", 2000) },
            { "durationMinutes", minutes },
        });
        if (calls.size() == maxCalls)
            break;
    }
    return calls;
}

// How many devices are online, and how many of them over Wi-Fi and cable.
inline QVariantMap deviceCounts(const QByteArray& xml)
{
    int active = 0;
    int wifi = 0;
    int lan = 0;
    for (const QMap<QString, QString>& host : items(xml, u"Item")) {
        if (host.value("Active") != "1")
            continue;
        ++active;
        const QString type = host.value("InterfaceType");
        if (type == "802.11")
            ++wifi;
        else if (type == "Ethernet")
            ++lan;
    }
    return { { "activeDevices", active }, { "wifiDevices", wifi }, { "lanDevices", lan } };
}

// One line of the call monitor, like
// "24.10.26 18:03:01;RING;0;0301234567;987654;SIP0;".
struct CallEvent {
    enum class Kind {
        Ring,
        Call,
        Connect,
        Disconnect,
    };
    Kind kind;
    QString connectionId;
    QString number;
    int durationSeconds = 0;
};

inline std::optional<CallEvent> callEvent(const QString& line)
{
    const QStringList fields = line.trimmed().split(';');
    if (fields.size() < 4)
        return std::nullopt;
    const QString kind = fields.at(1);
    const QString id = fields.at(2);
    if (kind == "RING")
        return CallEvent { CallEvent::Kind::Ring, id, fields.at(3) };
    if (kind == "CALL" && fields.size() >= 6)
        return CallEvent { CallEvent::Kind::Call, id, fields.at(5) };
    if (kind == "CONNECT" && fields.size() >= 5)
        return CallEvent { CallEvent::Kind::Connect, id, fields.at(4) };
    if (kind == "DISCONNECT")
        return CallEvent { CallEvent::Kind::Disconnect, id, { }, fields.at(3).toInt() };
    return std::nullopt;
}
}
