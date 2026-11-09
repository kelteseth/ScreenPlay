// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include "wifibackend.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusVariant>
#include <QFile>
#include <QList>

#include <optional>

namespace ScreenPlaySysInfo::WifiBackend {

namespace {

    const QString nmService = QStringLiteral("org.freedesktop.NetworkManager");
    constexpr uint nmDeviceTypeWifi = 2;
    constexpr uint nmDeviceStateActivated = 100;
    constexpr int callTimeoutMs = 500;

    QVariant nmProperty(const QDBusConnection& bus, const QString& path, const QString& interface, const QString& name)
    {
        QDBusMessage call = QDBusMessage::createMethodCall(nmService, path, "org.freedesktop.DBus.Properties", "Get");
        call << interface << name;
        const QDBusMessage reply = bus.call(call, QDBus::Block, callTimeoutMs);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return { };
        return reply.arguments().constFirst().value<QDBusVariant>().variant();
    }

    std::optional<Snapshot> readNetworkManager()
    {
        const QDBusConnection bus = QDBusConnection::systemBus();
        if (!bus.isConnected())
            return std::nullopt;
        const QDBusMessage call = QDBusMessage::createMethodCall(
            nmService, "/org/freedesktop/NetworkManager", "org.freedesktop.NetworkManager", "GetDevices");
        const QDBusMessage reply = bus.call(call, QDBus::Block, callTimeoutMs);
        if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty())
            return std::nullopt;

        Snapshot snapshot;
        const auto devices = qdbus_cast<QList<QDBusObjectPath>>(reply.arguments().constFirst());
        for (const QDBusObjectPath& device : devices) {
            const QString path = device.path();
            if (nmProperty(bus, path, "org.freedesktop.NetworkManager.Device", "DeviceType").toUInt() != nmDeviceTypeWifi)
                continue;
            const bool connected = nmProperty(bus, path, "org.freedesktop.NetworkManager.Device", "State").toUInt() == nmDeviceStateActivated;
            if (snapshot.hasAdapter && !connected)
                continue;
            snapshot = { };
            snapshot.hasAdapter = true;
            snapshot.connected = connected;
            snapshot.interfaceName = nmProperty(bus, path, "org.freedesktop.NetworkManager.Device", "Interface").toString();
            if (!connected)
                continue;

            const auto accessPoint = nmProperty(bus, path, "org.freedesktop.NetworkManager.Device.Wireless", "ActiveAccessPoint")
                                         .value<QDBusObjectPath>();
            if (!accessPoint.path().isEmpty() && accessPoint.path() != "/") {
                const QString apPath = accessPoint.path();
                snapshot.ssid = QString::fromUtf8(nmProperty(bus, apPath, "org.freedesktop.NetworkManager.AccessPoint", "Ssid").toByteArray());
                const QVariant strength = nmProperty(bus, apPath, "org.freedesktop.NetworkManager.AccessPoint", "Strength");
                if (strength.isValid())
                    snapshot.signalPercent = static_cast<int>(strength.toUInt());
            }
            break;
        }
        return snapshot;
    }

    // Distros without NetworkManager (iwd or wpa_supplicant alone): the kernel
    // still lists every associated wireless interface with its signal level,
    // but has no SSID here.
    //   Inter-| sta-|   Quality        |   Discarded packets ...
    //    face | tus | link level noise |  nwid  crypt ...
    //   wlan0: 0000   54.  -56.  -256        0      0 ...
    Snapshot readProcWireless()
    {
        Snapshot snapshot;
        QFile file("/proc/net/wireless");
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return snapshot;
        const QList<QByteArray> lines = file.readAll().split('\n');
        for (qsizetype i = 2; i < lines.size(); ++i) {
            const QList<QByteArray> fields = lines.at(i).simplified().split(' ');
            if (fields.size() < 4 || !fields.at(0).endsWith(':'))
                continue;
            snapshot.hasAdapter = true;
            snapshot.interfaceName = QString::fromLatin1(fields.at(0).chopped(1));
            bool ok = false;
            const int level = static_cast<int>(fields.at(3).chopped(fields.at(3).endsWith('.') ? 1 : 0).toDouble(&ok));
            if (ok && level < 0) {
                snapshot.connected = true;
                snapshot.rssiDbm = level;
                snapshot.signalPercent = percentFromRssi(level);
                break;
            }
        }
        return snapshot;
    }

}

Snapshot read()
{
    if (const auto snapshot = readNetworkManager())
        return *snapshot;
    return readProcWireless();
}

}
