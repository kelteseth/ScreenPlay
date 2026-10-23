// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QSettings>
#include <QSignalSpy>
#include <QSslCertificate>
#include <QSslKey>
#include <QSslServer>
#include <QSslSocket>
#include <QTemporaryDir>
#include <QUdpSocket>
#include <QtTest>

#include "../src/bambulabapi.h"
#include "ScreenPlayIntegrations/accountstore.h"
#include "ScreenPlayIntegrations/bambulab.h"
#include "ScreenPlayIntegrations/bambulabaccountlogin.h"

namespace {
constexpr auto serial = "01P00A123456789";
constexpr auto accessCode = "12345678";

QByteArray encodeLength(qsizetype length)
{
    QByteArray bytes;
    do {
        char byte = static_cast<char>(length % 128);
        length /= 128;
        if (length > 0)
            byte = static_cast<char>(byte | 0x80);
        bytes.append(byte);
    } while (length > 0);
    return bytes;
}

QByteArray encodeString(const QByteArray& text)
{
    QByteArray bytes;
    bytes.append(static_cast<char>(text.size() >> 8));
    bytes.append(static_cast<char>(text.size() & 0xff));
    return bytes + text;
}

QByteArray readString(const QByteArray& data, qsizetype& offset)
{
    const int length = (static_cast<quint8>(data.at(offset)) << 8) | static_cast<quint8>(data.at(offset + 1));
    offset += 2 + length;
    return data.mid(offset - length, length);
}

QJsonObject fullReport()
{
    return {
        { "gcode_state", "RUNNING" },
        { "stg_cur", 0 },
        { "subtask_name", "Benchy" },
        { "mc_percent", 42 },
        { "mc_remaining_time", 37 },
        { "layer_num", 61 },
        { "total_layer_num", 240 },
        { "nozzle_temper", 219.6 },
        { "nozzle_target_temper", 220 },
        { "bed_temper", 54.9 },
        { "bed_target_temper", 55 },
        // P1 printers report the fan as a string.
        { "cooling_fan_speed", "15" },
        { "spd_lvl", 3 },
        { "print_error", 0 },
        { "hms", QJsonArray() },
        { "lights_report", QJsonArray { QJsonObject { { "node", "chamber_light" }, { "mode", "on" } } } },
        { "ams",
            QJsonObject {
                { "tray_now", "1" },
                { "ams",
                    QJsonArray { QJsonObject {
                        { "id", "0" },
                        { "tray",
                            QJsonArray {
                                QJsonObject { { "id", "0" }, { "tray_type", "PLA" }, { "tray_sub_brands", "PLA Basic" }, { "tray_color", "FF6A13FF" }, { "remain", 80 } },
                                QJsonObject { { "id", "1" }, { "tray_type", "PETG" }, { "tray_color", "000000FF" }, { "remain", -1 } },
                                QJsonObject { { "id", "2" } },
                            } },
                    } } },
            } },
        { "vt_tray", QJsonObject { { "id", "254" }, { "tray_type", "TPU" }, { "tray_color", "FFFFFFFF" } } },
    };
}
}

// A Bambu Lab printer's MQTT broker, as far as ScreenPlay uses it: TLS with a
// self-signed certificate, the "bblp" login, subscribe, and a report on every
// request.
class FakePrinter : public QObject {
    Q_OBJECT

public:
    FakePrinter()
    {
        QFile certificate(":/fake_printer.crt");
        QFile key(":/fake_printer.key");
        if (!certificate.open(QIODevice::ReadOnly) || !key.open(QIODevice::ReadOnly))
            qFatal("The fake printer's certificate is missing from the resources");
        QSslConfiguration configuration = QSslConfiguration::defaultConfiguration();
        configuration.setLocalCertificate(QSslCertificate(certificate.readAll()));
        configuration.setPrivateKey(QSslKey(key.readAll(), QSsl::Rsa));
        configuration.setPeerVerifyMode(QSslSocket::VerifyNone);
        m_server.setSslConfiguration(configuration);
        connect(&m_server, &QSslServer::pendingConnectionAvailable, this, [this]() {
            m_client = static_cast<QSslSocket*>(m_server.nextPendingConnection());
            m_buffer.clear();
            connect(m_client, &QSslSocket::readyRead, this, &FakePrinter::onReadyRead);
        });
        m_server.listen(QHostAddress::LocalHost);
    }

    QString address() const { return QString("127.0.0.1:%1").arg(m_server.serverPort()); }
    bool clientConnected() const { return m_client && m_client->state() == QAbstractSocket::ConnectedState; }

    void publish(const QJsonObject& message)
    {
        const QByteArray body = encodeString(BambuLabApi::reportTopic(serial).toUtf8()) + QJsonDocument(message).toJson(QJsonDocument::Compact);
        m_client->write(QByteArray(1, '\x30') + encodeLength(body.size()) + body);
    }

    void dropConnection() { m_client->abort(); }

    QList<QJsonObject> requests;
    QStringList subscriptions;
    QJsonObject report = fullReport();

signals:
    void requestReceived();

private:
    void onReadyRead()
    {
        m_buffer += m_client->readAll();
        while (m_buffer.size() >= 2) {
            qsizetype length = 0;
            int multiplier = 1;
            qsizetype offset = 1;
            while (true) {
                if (offset >= m_buffer.size())
                    return;
                const quint8 byte = static_cast<quint8>(m_buffer.at(offset++));
                length += (byte & 0x7f) * multiplier;
                multiplier *= 128;
                if (!(byte & 0x80))
                    break;
            }
            if (m_buffer.size() < offset + length)
                return;
            const quint8 type = static_cast<quint8>(m_buffer.at(0)) >> 4;
            const QByteArray body = m_buffer.mid(offset, length);
            m_buffer.remove(0, offset + length);
            onPacket(type, body);
        }
    }

    void onPacket(quint8 type, const QByteArray& body)
    {
        if (type == 1) {
            qsizetype offset = 0;
            readString(body, offset);
            offset += 1;
            const quint8 flags = static_cast<quint8>(body.at(offset));
            offset += 3;
            readString(body, offset);
            const QByteArray username = flags & 0x80 ? readString(body, offset) : QByteArray();
            const QByteArray password = flags & 0x40 ? readString(body, offset) : QByteArray();
            const bool accepted = username == BambuLabApi::username && password == accessCode;
            m_client->write(QByteArray("\x20\x02\x00", 3) + QByteArray(1, accepted ? '\x00' : '\x05'));
        } else if (type == 8) {
            qsizetype offset = 2;
            subscriptions.append(QString::fromUtf8(readString(body, offset)));
            m_client->write(QByteArray("\x90\x03", 2) + body.left(2) + QByteArray(1, '\x00'));
        } else if (type == 3) {
            qsizetype offset = 0;
            const QString topic = QString::fromUtf8(readString(body, offset));
            const QJsonObject request = QJsonDocument::fromJson(body.mid(offset)).object();
            if (topic != BambuLabApi::requestTopic(serial))
                return;
            requests.append(request);
            if (request.contains("info"))
                publish({ { "info", QJsonObject { { "command", "get_version" }, { "module", QJsonArray { QJsonObject { { "name", "ota" }, { "product_name", "Bambu Lab P1S" } } } } } } });
            else if (request.value("pushing").toObject().value("command") == "pushall")
                publish({ { "print", report } });
            emit requestReceived();
        } else if (type == 12) {
            m_client->write(QByteArray("\xd0\x00", 2));
        }
    }

    QSslServer m_server;
    QPointer<QSslSocket> m_client;
    QByteArray m_buffer;
};

class BambuLabTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanupTestCase();
    void parsesDiscovery();
    void mergesDeltas();
    void discoveryStopsSearchingOnceAPrinterAnswers();
    void addingAPrinterChecksTheAccessCode();
    void connectsAndReceivesStatus();
    void appliesDeltas();
    void reconnectsAfterTheConnectionDropped();
    void refusedAccessCodeNeedsSetup();
    void removingTheAccountDisconnects();

private:
    QString addAccount(FakePrinter& printer, const QString& code = accessCode);
    void removeAllAccounts();

    QTemporaryDir m_settingsDir;
};

void BambuLabTest::initTestCase()
{
    QVERIFY(m_settingsDir.isValid());
    qputenv(AccountStore::scopeVariable, "Test-tst_bambulab");
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_settingsDir.path());
}

void BambuLabTest::init()
{
    removeAllAccounts();
}

void BambuLabTest::cleanupTestCase()
{
    removeAllAccounts();
}

void BambuLabTest::removeAllAccounts()
{
    const QVariantList accounts = AccountStore::instance()->accounts();
    for (const QVariant& account : accounts)
        AccountStore::instance()->remove(account.toMap().value("id").toString());
}

QString BambuLabTest::addAccount(FakePrinter& printer, const QString& code)
{
    BambuLabAccountLogin login;
    QSignalSpy added(&login, &BambuLabAccountLogin::accountAdded);
    login.add(printer.address(), QString(serial).toLower(), code);
    if (!QTest::qWaitFor([&]() { return added.size() == 1; }, 10000))
        return { };
    return added.at(0).at(0).toString();
}

void BambuLabTest::parsesDiscovery()
{
    const QByteArray notify = "NOTIFY * HTTP/1.1\r\n"
                              "HOST: 239.255.255.250:1900\r\n"
                              "Server: UPnP/1.0\r\n"
                              "Location: 192.168.1.50\r\n"
                              "NT: urn:bambulab-com:device:3dprinter:1\r\n"
                              "USN: 01P00A123456789\r\n"
                              "DevModel.bambu.com: C12\r\n"
                              "DevName.bambu.com: Workshop P1S\r\n"
                              "DevConnect.bambu.com: lan\r\n\r\n";
    const std::optional<BambuLabApi::DiscoveredPrinter> printer = BambuLabApi::parseDiscovery(notify);
    QVERIFY(printer);
    QCOMPARE(printer->serial, "01P00A123456789");
    QCOMPARE(printer->host, "192.168.1.50");
    QCOMPARE(printer->name, "Workshop P1S");
    QCOMPARE(printer->model, "P1S");

    QVERIFY(!BambuLabApi::parseDiscovery(QByteArray(notify).replace("bambulab-com", "upnp-org")));
}

void BambuLabTest::mergesDeltas()
{
    QJsonObject state = fullReport();
    BambuLabApi::merge(state, { { "nozzle_temper", 180.0 }, { "ams", QJsonObject { { "tray_now", "255" } } } });
    QCOMPARE(state.value("nozzle_temper").toDouble(), 180.0);
    QCOMPARE(state.value("mc_percent").toInt(), 42);
    QCOMPARE(state.value("ams").toObject().value("tray_now").toString(), "255");
    QCOMPARE(state.value("ams").toObject().value("ams").toArray().size(), 1);
}

void BambuLabTest::discoveryStopsSearchingOnceAPrinterAnswers()
{
    // Real printers broadcast, which reaches every listener. This test sends
    // to localhost instead, which Windows hands only to the most specific
    // bind, and Bambu Studio binds 127.0.0.1 itself.
    {
        QUdpSocket probe;
        if (!probe.bind(QHostAddress::LocalHost, BambuLabApi::discoveryPort, QUdpSocket::DontShareAddress))
            QSKIP("Another program, like Bambu Studio, listens on the discovery port");
    }
    BambuLabAccountLogin login;
    QVERIFY(!login.searching());
    login.startDiscovery();
    QVERIFY(login.searching());

    QUdpSocket printer;
    const QByteArray notify = "NOTIFY * HTTP/1.1\r\n"
                              "Location: 192.168.1.77\r\n"
                              "NT: urn:bambulab-com:device:3dprinter:1\r\n"
                              "USN: 01P00A000000077\r\n"
                              "DevModel.bambu.com: N7\r\n\r\n";
    printer.writeDatagram(notify, QHostAddress::LocalHost, BambuLabApi::discoveryPort);
    // A real printer on the network running the test may show up as well.
    const auto fake = [&login]() {
        const QVariantList printers = login.discoveredPrinters();
        const auto it = std::ranges::find_if(printers, [](const QVariant& found) { return found.toMap().value("serial") == "01P00A000000077"; });
        return it == printers.end() ? QVariantMap() : it->toMap();
    };
    QTRY_VERIFY(!fake().isEmpty());
    QVERIFY(!login.searching());
    QCOMPARE(fake().value("model").toString(), "P2S");
    QCOMPARE(fake().value("host").toString(), "192.168.1.77");

    login.stopDiscovery();
    QVERIFY(!login.searching());
}

void BambuLabTest::addingAPrinterChecksTheAccessCode()
{
    FakePrinter printer;
    BambuLabAccountLogin login;
    login.add(printer.address(), serial, "87654321");
    QTRY_COMPARE_WITH_TIMEOUT(login.state(), BambuLabAccountLogin::State::Failed, 10000);
    QCOMPARE(login.errorString(), "The printer did not accept the access code");
    QVERIFY(AccountStore::instance()->accounts().isEmpty());

    login.add(printer.address(), "", accessCode);
    QCOMPARE(login.errorString(), "Enter the printer's serial number");

    const QString id = addAccount(printer);
    QVERIFY(!id.isEmpty());
    const QVariantMap account = AccountStore::instance()->account(id);
    QCOMPARE(account.value("service").toString(), "bambulab");
    QCOMPARE(account.value("name").toString(), "Bambu Lab P1S");
    QCOMPARE(account.value("details").toMap().value("serial").toString(), serial);
    QCOMPARE(account.value("details").toMap().value("model").toString(), "P1S");

    QCOMPARE(addAccount(printer), id);
    QCOMPARE(AccountStore::instance()->accounts().size(), 1);
}

void BambuLabTest::connectsAndReceivesStatus()
{
    FakePrinter printer;
    QVERIFY(!addAccount(printer).isEmpty());
    printer.requests.clear();
    BambuLab bambuLab;
    QCOMPARE(bambuLab.printerName(), "Bambu Lab P1S");
    QCOMPARE(bambuLab.printerModel(), "P1S");
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.connectionState(), BambuLab::ConnectionState::Connected, 10000);
    QCOMPARE(printer.subscriptions.last(), BambuLabApi::reportTopic(serial));
    QTRY_COMPARE(bambuLab.status().value("state").toString(), "printing");
    QCOMPARE(printer.requests.size(), 1);

    const QVariantMap status = bambuLab.status();
    QCOMPARE(status.value("jobName").toString(), "Benchy");
    QCOMPARE(status.value("progress").toInt(), 42);
    QCOMPARE(status.value("remainingMinutes").toInt(), 37);
    QCOMPARE(status.value("layer").toInt(), 61);
    QCOMPARE(status.value("totalLayers").toInt(), 240);
    QCOMPARE(status.value("nozzleTemperature").toDouble(), 219.6);
    QCOMPARE(status.value("bedTarget").toDouble(), 55.0);
    QVERIFY(!status.contains("chamberTemperature"));
    QCOMPARE(status.value("fanSpeed").toInt(), 100);
    QCOMPARE(status.value("speedLevel").toInt(), 3);
    QCOMPARE(status.value("lightOn").toBool(), true);
    QCOMPARE(status.value("stage").toString(), "");

    const QVariantList trays = status.value("trays").toList();
    QCOMPARE(trays.size(), 4);
    QCOMPARE(trays.at(0).toMap().value("color").toString(), "#ff6a13");
    QCOMPARE(trays.at(0).toMap().value("remain").toInt(), 80);
    QCOMPARE(trays.at(0).toMap().value("active").toBool(), false);
    QCOMPARE(trays.at(1).toMap().value("active").toBool(), true);
    QCOMPARE(trays.at(1).toMap().value("remain").toInt(), -1);
    QCOMPARE(trays.at(2).toMap().value("empty").toBool(), true);
    QCOMPARE(trays.at(3).toMap().value("unit").toInt(), -1);
    QCOMPARE(trays.at(3).toMap().value("type").toString(), "TPU");
}

void BambuLabTest::appliesDeltas()
{
    FakePrinter printer;
    QVERIFY(!addAccount(printer).isEmpty());
    BambuLab bambuLab;
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.status().value("state").toString(), "printing", 10000);

    printer.publish({ { "print", QJsonObject { { "gcode_state", "PAUSE" }, { "stg_cur", 16 }, { "mc_percent", 43 } } } });
    QTRY_COMPARE(bambuLab.status().value("state").toString(), "paused");
    QCOMPARE(bambuLab.status().value("stage").toString(), "Paused by the user");
    QCOMPARE(bambuLab.status().value("progress").toInt(), 43);
    QCOMPARE(bambuLab.status().value("jobName").toString(), "Benchy");
    QCOMPARE(bambuLab.status().value("trays").toList().size(), 4);
}

void BambuLabTest::reconnectsAfterTheConnectionDropped()
{
    FakePrinter printer;
    QVERIFY(!addAccount(printer).isEmpty());
    BambuLab bambuLab;
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.status().value("state").toString(), "printing", 10000);
    printer.requests.clear();

    printer.dropConnection();
    QTRY_COMPARE(bambuLab.connectionState(), BambuLab::ConnectionState::Connecting);
    QVERIFY(bambuLab.status().isEmpty());
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.connectionState(), BambuLab::ConnectionState::Connected, 10000);
    QTRY_COMPARE(bambuLab.status().value("state").toString(), "printing");
    QCOMPARE(printer.requests.size(), 1);
}

void BambuLabTest::refusedAccessCodeNeedsSetup()
{
    FakePrinter printer;
    const QString id = addAccount(printer);
    QVERIFY(!id.isEmpty());
    AccountStore::instance()->writeSecret(id, { { "accessCode", "00000000" } });
    BambuLab bambuLab;
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.connectionState(), BambuLab::ConnectionState::Disconnected, 10000);
    QVERIFY(bambuLab.errorString().contains("did not accept the access code"));
}

void BambuLabTest::removingTheAccountDisconnects()
{
    FakePrinter printer;
    const QString id = addAccount(printer);
    QVERIFY(!id.isEmpty());
    BambuLab bambuLab;
    QTRY_COMPARE_WITH_TIMEOUT(bambuLab.connectionState(), BambuLab::ConnectionState::Connected, 10000);

    AccountStore::instance()->remove(id);
    QCOMPARE(bambuLab.connectionState(), BambuLab::ConnectionState::NoAccount);
    QVERIFY(bambuLab.status().isEmpty());
    QTRY_VERIFY(!printer.clientConnected());
}

QTEST_GUILESS_MAIN(BambuLabTest)
#include "tst_bambulab.moc"
