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
    m_interfaceIndex = findMainInterface();
    if (!m_interfaceIndex.isEmpty()) {
        m_name = m_interfaceIndex;
        qCDebug(sysInfoNetwork) << "Monitoring interface:" << m_name;
    }

    connect(&m_updateTimer, &QTimer::timeout, this, &NetworkInterface::updateStats);
    m_updateTimer.start(1000);
    m_lastUpdateTime = QDateTime::currentMSecsSinceEpoch();

    updateStats();
}

NetworkInterface::~NetworkInterface() = default;

QString NetworkInterface::findMainInterface()
{
    const auto interfaces = QNetworkInterface::allInterfaces();

    // Helper lambda to check if interface name contains any virtual/tunnel keywords
    const auto isVirtualInterface = [](const QString& name) {
        const auto virtualKeywords = { "TAP", "Tunnel", "VPN", "Virtual", "Tailscale" };
        return std::any_of(virtualKeywords.begin(), virtualKeywords.end(),
            [&name](const char* keyword) {
                return name.contains(QString(keyword), Qt::CaseInsensitive);
            });
    };

    // Helper lambda to check if interface has IPv4
    const auto hasIPv4 = [](const QNetworkInterface& iface) {
        const auto& addresses = iface.addressEntries();
        return std::any_of(addresses.begin(), addresses.end(),
            [](const QNetworkAddressEntry& addr) {
                return addr.ip().protocol() == QAbstractSocket::IPv4Protocol;
            });
    };

    // First try to find a physical Ethernet interface
    auto ethernetIface = std::find_if(interfaces.begin(), interfaces.end(),
        [&](const QNetworkInterface& iface) {
            const auto flags = iface.flags();
            const auto name = iface.humanReadableName();

            return flags.testFlag(QNetworkInterface::IsUp) && !flags.testFlag(QNetworkInterface::IsLoopBack) && !flags.testFlag(QNetworkInterface::IsPointToPoint) && iface.type() == QNetworkInterface::Ethernet && hasIPv4(iface) && !isVirtualInterface(name);
        });

    if (ethernetIface != interfaces.end()) {
        const auto name = ethernetIface->humanReadableName();
        qCDebug(sysInfoNetwork) << "Found physical Ethernet interface:" << name;
        m_currentInterface = *ethernetIface;
        m_ifIndex = ethernetIface->index();
        qCDebug(sysInfoNetwork) << "Interface index:" << m_ifIndex;
        return name;
    }

    // If no Ethernet, try Wi-Fi
    auto wifiIface = std::find_if(interfaces.begin(), interfaces.end(),
        [&](const QNetworkInterface& iface) {
            const auto flags = iface.flags();
            const auto name = iface.humanReadableName();

            return flags.testFlag(QNetworkInterface::IsUp) && !flags.testFlag(QNetworkInterface::IsLoopBack) && !flags.testFlag(QNetworkInterface::IsPointToPoint) && hasIPv4(iface) && !isVirtualInterface(name) && (name.contains("Wi-Fi", Qt::CaseInsensitive) || name.contains("Wireless", Qt::CaseInsensitive));
        });

    if (wifiIface != interfaces.end()) {
        const auto name = wifiIface->humanReadableName();
        qCDebug(sysInfoNetwork) << "Found Wi-Fi interface:" << name;
        m_currentInterface = *wifiIface;
        m_ifIndex = wifiIface->index();
        qCDebug(sysInfoNetwork) << "Interface index:" << m_ifIndex;
        return name;
    }

    qCWarning(sysInfoNetwork) << "No suitable network interface found";
    return {};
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

    // Also check interface validity
    auto qtinterface = QNetworkInterface::interfaceFromName(m_currentInterface.name());
    if (!qtinterface.isValid()) {
        qCWarning(sysInfoNetwork) << "Interface became invalid:" << m_interfaceIndex;
        m_interfaceIndex.clear();
        m_ifIndex = 0;
    }
}
