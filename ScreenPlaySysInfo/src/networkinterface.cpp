// networkinterface.cpp
#include "networkinterface.h"

#include "ScreenPlaySysInfo/networkmetrics.h"

#include <QDateTime>
#include <QLoggingCategory>
#include <algorithm>

Q_LOGGING_CATEGORY(sysInfoNetwork, "screenplay.sysinfo.network")

NetworkInterface::NetworkInterface(QObject* parent)
    : QObject { parent }
{
    selectInterface();

    connect(&m_updateTimer, &QTimer::timeout, this, &NetworkInterface::updateStats);
    m_updateTimer.start(1000);

    // m_lastUpdateTime is still 0, so this first sample only primes the byte
    // counters. Timing it would divide the total since boot by ~1 ms.
    updateStats();
}

NetworkInterface::~NetworkInterface() = default;

QString NetworkInterface::findMainInterface()
{
    const auto interfaces = QNetworkInterface::allInterfaces();

    // Windows names adapters by description ("TAP-Windows Adapter"), Linux and
    // macOS by device prefix. Linux bridges (docker0, virbr0, br-*) report as
    // Ethernet and carry an IPv4 address, so they must be excluded by name.
    const auto isVirtualInterface = [](const QNetworkInterface& iface) {
        static const QStringList virtualKeywords { "TAP", "Tunnel", "VPN", "Virtual", "Tailscale" };
        static const QStringList virtualPrefixes { "docker", "virbr", "br-", "veth", "vmnet", "vboxnet", "lxcbr", "lxdbr", "cni", "flannel", "bridge", "utun", "awdl", "llw" };
        const QString name = iface.name();
        const QString humanName = iface.humanReadableName();
        return std::ranges::any_of(virtualKeywords, [&](const QString& keyword) { return humanName.contains(keyword, Qt::CaseInsensitive); })
            || std::ranges::any_of(virtualPrefixes, [&](const QString& prefix) { return name.startsWith(prefix, Qt::CaseInsensitive); });
    };

    const auto hasIPv4 = [](const QNetworkInterface& iface) {
        return std::ranges::any_of(iface.addressEntries(), [](const QNetworkAddressEntry& addr) {
            return addr.ip().protocol() == QAbstractSocket::IPv4Protocol;
        });
    };

    const auto isUsable = [&](const QNetworkInterface& iface) {
        const auto flags = iface.flags();
        return flags.testFlag(QNetworkInterface::IsUp) && !flags.testFlag(QNetworkInterface::IsLoopBack) && !flags.testFlag(QNetworkInterface::IsPointToPoint) && hasIPv4(iface) && !isVirtualInterface(iface);
    };

    // Qt reports Wi-Fi as Wifi on Linux and Windows and as Ieee80211 on macOS.
    // The name check covers Windows drivers that report the adapter as Ethernet.
    const auto isWifi = [](const QNetworkInterface& iface) {
        const auto name = iface.humanReadableName();
        return iface.type() == QNetworkInterface::Wifi || iface.type() == QNetworkInterface::Ieee80211
            || name.contains("Wi-Fi", Qt::CaseInsensitive) || name.contains("Wireless", Qt::CaseInsensitive);
    };

    const auto select = [&](const QNetworkInterface& iface, const char* kind) {
        const auto name = iface.humanReadableName();
        qCDebug(sysInfoNetwork) << "Found" << kind << "interface:" << name << "index:" << iface.index();
        m_currentInterface = iface;
        m_ifIndex = iface.index();
        return name;
    };

    const auto ethernetIface = std::ranges::find_if(interfaces, [&](const QNetworkInterface& iface) {
        return isUsable(iface) && iface.type() == QNetworkInterface::Ethernet && !isWifi(iface);
    });
    if (ethernetIface != interfaces.end())
        return select(*ethernetIface, "Ethernet");

    const auto wifiIface = std::ranges::find_if(interfaces, [&](const QNetworkInterface& iface) {
        return isUsable(iface) && isWifi(iface);
    });
    if (wifiIface != interfaces.end())
        return select(*wifiIface, "Wi-Fi");

    return { };
}

// Picks the interface to monitor. Called again while none is selected, so a
// widget started before the network came up recovers. Warns only once per
// outage instead of on every tick.
void NetworkInterface::selectInterface()
{
    m_interfaceIndex = findMainInterface();
    if (m_interfaceIndex.isEmpty()) {
        if (!m_warnedNoInterface)
            qCWarning(sysInfoNetwork) << "No suitable network interface found, will keep looking";
        m_warnedNoInterface = true;
        return;
    }
    m_warnedNoInterface = false;
    m_name = m_interfaceIndex;
    m_lastUpdateTime = 0;
    qCDebug(sysInfoNetwork) << "Monitoring interface:" << m_name;
}

void NetworkInterface::updateStats()
{
    const auto stats = ScreenPlaySysInfo::readNetworkStats(m_ifIndex);
    if (stats.valid) {
        const quint64 newBytesReceived = stats.bytesReceived;
        const quint64 newBytesSent = stats.bytesSent;
        const bool interfaceUp = stats.isUp;

        const auto currentTime = QDateTime::currentMSecsSinceEpoch();
        const auto timeDiff = currentTime - m_lastUpdateTime;

        // Update speeds. A counter that moved backwards means it wrapped or the
        // interface was reset - macOS in particular truncates its byte counters
        // to 32 bits, so a busy link wraps every 4 GB. Report zero for that one
        // sample instead of turning the underflow into an absurd spike.
        if (timeDiff > 0 && m_lastUpdateTime > 0) {
            const bool countersAdvanced = qint64(newBytesReceived) >= m_lastBytesReceived
                && qint64(newBytesSent) >= m_lastBytesSent;
            if (countersAdvanced) {
                m_downloadSpeed = double(qint64(newBytesReceived) - m_lastBytesReceived) * 1000.0 / timeDiff;
                m_uploadSpeed = double(qint64(newBytesSent) - m_lastBytesSent) * 1000.0 / timeDiff;
            } else {
                qCDebug(sysInfoNetwork) << "Byte counters went backwards, skipping this speed sample";
                m_downloadSpeed = 0.0;
                m_uploadSpeed = 0.0;
            }
        }

        // Update totals
        m_bytesReceived = newBytesReceived;
        m_bytesSent = newBytesSent;
        m_lastBytesReceived = newBytesReceived;
        m_lastBytesSent = newBytesSent;
        m_lastUpdateTime = currentTime;
        m_isActive = interfaceUp;

        emit statsChanged();
    }

    if (m_interfaceIndex.isEmpty()) {
        selectInterface();
        return;
    }

    if (!QNetworkInterface::interfaceFromName(m_currentInterface.name()).isValid()) {
        qCWarning(sysInfoNetwork) << "Interface became invalid:" << m_interfaceIndex;
        m_interfaceIndex.clear();
        m_ifIndex = 0;
        m_downloadSpeed = 0.0;
        m_uploadSpeed = 0.0;
        m_isActive = false;
        emit statsChanged();
        selectInterface();
    }
}
