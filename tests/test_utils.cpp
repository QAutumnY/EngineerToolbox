#include "core/PluginManager.h"
#include "core/ToolRegistry.h"
#include "tools/Base64Tool.h"
#include "tools/HttpClientTool.h"
#include "tools/LogViewerTool.h"
#include "tools/ModbusTool.h"
#include "tools/MqttClientTool.h"
#include "tools/PingTool.h"
#include "utils/Checksum.h"
#include "utils/DataCodec.h"
#include "utils/JsonFormatter.h"
#include "tools/JsonFormatterTool.h"
#include "tools/RegexTool.h"
#include "tools/SqliteBrowserTool.h"
#include "tools/TcpClientTool.h"
#include "tools/TcpServerTool.h"
#include "tools/UdpTool.h"
#include "tools/UuidTool.h"
#include "widgets/TerminalWidget.h"

#include <QHostAddress>
#include <QCoreApplication>
#include <QDir>
#include <QComboBox>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QModbusTcpServer>
#include <QPushButton>
#include <QSignalSpy>
#include <QSpinBox>
#include <QSet>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTableWidget>
#include <QtTest>

using namespace EngineerToolbox;

class UtilsTest final : public QObject
{
    Q_OBJECT

private slots:
    void hexDecodeAndEncode();
    void hexRejectsInvalidInput();
    void utf8RoundTripAndValidation();
    void decimalBytesRoundTrip();
    void decimalBytesRejectInvalidInput();
    void checksumStandardVector();
    void modbusFrameVector();
    void checksumFormatting();
    void base64RoundTripAndValidation();
    void regexMatchAndValidation();
    void uuidGenerationAndFormatting();
    void terminalDecodesSplitUtf8();
    void terminalDatagramsKeepUtf8Boundaries();
    void terminalCapsLargeEntries();
    void terminalEvictsOldEntriesIncrementally();
    void terminalCapsRenderedBlocks();
    void tcpClientLoopback();
    void tcpServerLoopback();
    void tcpServerKeepsSelectedClient();
    void httpClientLoopback();
    void mqttClientLoopback();
    void sqliteRoundTrip();
    void logViewerLoadsAndFilters();
    void modbusTcpReadWriteLoopback();
    void pingLocalhost();
    void jsonFormatMinifyAndValidate();
    void jsonSupportsTopLevelScalars();
    void jsonReportsSyntaxLocation();
    void jsonToolInvalidatesStaleOutput();
    void udpLoopback();
    void runtimePluginsLoadAndCreateWidgets();
    void runtimePluginFailuresAreIsolated();
};

void UtilsTest::hexDecodeAndEncode()
{
    const DataCodec::ByteResult decoded = DataCodec::fromHex(
        QStringLiteral("0x01 02:ab-CD"));
    QVERIFY2(decoded.isValid(), qPrintable(decoded.error));
    QCOMPARE(decoded.value.toHex(), QByteArray("0102abcd"));
    QCOMPARE(DataCodec::toHex(decoded.value), QStringLiteral("01 02 AB CD"));
    QCOMPARE(DataCodec::toHex(decoded.value, QChar()), QStringLiteral("0102ABCD"));
}

void UtilsTest::hexRejectsInvalidInput()
{
    const DataCodec::ByteResult oddLength = DataCodec::fromHex(QStringLiteral("ABC"));
    QVERIFY(!oddLength.isValid());
    QVERIFY(oddLength.error.contains(QStringLiteral("偶数位")));

    const DataCodec::ByteResult invalidCharacter = DataCodec::fromHex(QStringLiteral("01 G2"));
    QVERIFY(!invalidCharacter.isValid());
    QVERIFY(invalidCharacter.error.contains(QStringLiteral("非法")));

    const DataCodec::ByteResult embeddedPrefix = DataCodec::fromHex(QStringLiteral("0x010x02"));
    QVERIFY(!embeddedPrefix.isValid());
    QVERIFY(embeddedPrefix.error.contains(QStringLiteral("非法")));

    const DataCodec::ByteResult repeatedPrefix = DataCodec::fromHex(QStringLiteral("0x0x01"));
    QVERIFY(!repeatedPrefix.isValid());
}

void UtilsTest::utf8RoundTripAndValidation()
{
    const QString source = QStringLiteral("工程师工具箱 / EngineerBox");
    const QByteArray bytes = DataCodec::fromUtf8(source);
    const DataCodec::TextResult decoded = DataCodec::toUtf8(bytes);
    QVERIFY2(decoded.isValid(), qPrintable(decoded.error));
    QCOMPARE(decoded.value, source);

    const QByteArray truncatedUtf8 = QByteArray::fromHex("E4B8");
    const DataCodec::TextResult invalid = DataCodec::toUtf8(truncatedUtf8);
    QVERIFY(!invalid.isValid());
    QVERIFY(invalid.error.contains(QStringLiteral("UTF-8")));
}

void UtilsTest::decimalBytesRoundTrip()
{
    const DataCodec::ByteResult decoded = DataCodec::fromDecimalBytes(
        QStringLiteral("0, 16 127; 255"));
    QVERIFY2(decoded.isValid(), qPrintable(decoded.error));
    QCOMPARE(decoded.value.toHex(), QByteArray("00107fff"));
    QCOMPARE(DataCodec::toDecimalBytes(decoded.value), QStringLiteral("0 16 127 255"));
}

void UtilsTest::decimalBytesRejectInvalidInput()
{
    const DataCodec::ByteResult tooLarge = DataCodec::fromDecimalBytes(QStringLiteral("1 256"));
    QVERIFY(!tooLarge.isValid());
    QVERIFY(tooLarge.error.contains(QStringLiteral("0～255")));

    const DataCodec::ByteResult notANumber = DataCodec::fromDecimalBytes(QStringLiteral("1 two"));
    QVERIFY(!notANumber.isValid());
    QVERIFY(notANumber.error.contains(QStringLiteral("不是整数")));
}

void UtilsTest::checksumStandardVector()
{
    const QByteArray data("123456789");
    QCOMPARE(Checksum::crc16Modbus(data), quint16(0x4B37));
    QCOMPARE(Checksum::crc16Ccitt(data), quint16(0x29B1));
    QCOMPARE(Checksum::crc32(data), quint32(0xCBF43926));
    QCOMPARE(Checksum::xor8(data), quint8(0x31));
    QCOMPARE(Checksum::sum8(data), quint8(0xDD));
}

void UtilsTest::modbusFrameVector()
{
    const DataCodec::ByteResult frame = DataCodec::fromHex(QStringLiteral("01 03 00 10 00 02"));
    QVERIFY2(frame.isValid(), qPrintable(frame.error));
    // 数值为 0xCEC5；Modbus RTU 在线路中按低字节 C5、高字节 CE 发送。
    QCOMPARE(Checksum::crc16Modbus(frame.value), quint16(0xCEC5));
}

void UtilsTest::checksumFormatting()
{
    QCOMPARE(Checksum::toHexString(Checksum::Algorithm::Xor8, 0x01), QStringLiteral("01"));
    QCOMPARE(Checksum::toHexString(Checksum::Algorithm::ModbusCrc16, 0x01),
             QStringLiteral("0001"));
    QCOMPARE(Checksum::toHexString(Checksum::Algorithm::Crc32, 0x01),
             QStringLiteral("00000001"));
    QCOMPARE(Checksum::calculate(Checksum::Algorithm::Crc16Ccitt, QByteArray("123456789")),
             quint32(0x29B1));
}

void UtilsTest::base64RoundTripAndValidation()
{
    Base64Tool tool;
    tool.setOperation(Base64Tool::Operation::Encode);
    tool.setDataFormat(Base64Tool::DataFormat::Utf8);
    tool.setInputText(QStringLiteral("工程师工具箱"));
    QVERIFY(tool.transform());
    const QString encoded = tool.outputText();
    QVERIFY(!encoded.isEmpty());

    tool.setOperation(Base64Tool::Operation::Decode);
    tool.setDataFormat(Base64Tool::DataFormat::Utf8);
    tool.setInputText(encoded);
    QVERIFY(tool.transform());
    QCOMPARE(tool.outputText(), QStringLiteral("工程师工具箱"));

    tool.setInputText(QStringLiteral("abcd="));
    QString error;
    QVERIFY(!tool.transform(&error));
    QVERIFY(!error.isEmpty());

    tool.setOperation(Base64Tool::Operation::Encode);
    tool.setDataFormat(Base64Tool::DataFormat::Utf8);
    tool.setInputText(QStringLiteral(" "));
    QVERIFY(tool.transform());
    QCOMPARE(tool.outputText(), QStringLiteral("IA=="));
}

void UtilsTest::regexMatchAndValidation()
{
    RegexTool tool;
    tool.setPattern(QStringLiteral("device-(\\d+)"));
    tool.setInputText(QStringLiteral("device-17\ndevice-42"));
    QVERIFY(tool.runMatch());
    QCOMPARE(tool.resultCount(), 2);

    tool.setPattern(QStringLiteral("(["));
    QString error;
    QVERIFY(!tool.runMatch(&error));
    QVERIFY(!error.isEmpty());
}

void UtilsTest::uuidGenerationAndFormatting()
{
    UuidTool tool;
    tool.setGenerationCount(3);
    tool.setUppercaseEnabled(true);
    tool.setBracesEnabled(false);
    tool.setHyphensEnabled(true);
    QVERIFY(tool.generate());
    const QStringList values = tool.outputText().split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QCOMPARE(values.size(), 3);
    QSet<QString> unique(values.cbegin(), values.cend());
    QCOMPARE(unique.size(), 3);
    for (const QString &value : values) {
        QCOMPARE(value, value.toUpper());
        QVERIFY(!value.startsWith(QLatin1Char('{')));
        QCOMPARE(value.count(QLatin1Char('-')), 4);
    }
}

void UtilsTest::terminalDecodesSplitUtf8()
{
    TerminalWidget terminal;
    terminal.appendReceived(QByteArray::fromHex("E4B8"));
    terminal.appendReceived(QByteArray::fromHex("AD"));

    const QString log = terminal.plainTextLog();
    QVERIFY(log.contains(QStringLiteral("中")));
    QVERIFY(!log.contains(QChar::ReplacementCharacter));
}

void UtilsTest::terminalDatagramsKeepUtf8Boundaries()
{
    TerminalWidget terminal;
    terminal.appendReceivedDatagram(QByteArray::fromHex("E4B8"));
    terminal.appendReceivedDatagram(QByteArray::fromHex("AD"));

    const QString log = terminal.plainTextLog();
    QVERIFY(!log.contains(QStringLiteral("中")));
    QVERIFY(log.contains(QChar::ReplacementCharacter));
}

void UtilsTest::terminalCapsLargeEntries()
{
    TerminalWidget terminal;
    terminal.appendReceived(QByteArray(300 * 1024, 'A'));
    const QString log = terminal.plainTextLog();
    QVERIFY(log.contains(QStringLiteral("仅保留前")));
    QVERIFY(log.size() < 280 * 1024);
}

void UtilsTest::terminalEvictsOldEntriesIncrementally()
{
    TerminalWidget terminal;
    for (int index = 0; index < 5005; ++index) {
        terminal.appendSystemMessage(QStringLiteral("terminal-entry-%1").arg(index, 4, 10, QLatin1Char('0')));
    }

    const QString log = terminal.plainTextLog();
    QVERIFY(!log.contains(QStringLiteral("terminal-entry-0000")));
    QVERIFY(log.contains(QStringLiteral("terminal-entry-0005")));
    QVERIFY(log.contains(QStringLiteral("terminal-entry-5004")));
}

void UtilsTest::terminalCapsRenderedBlocks()
{
    TerminalWidget terminal;
    auto *logView = terminal.findChild<QPlainTextEdit *>(QStringLiteral("terminalLogView"));
    QVERIFY(logView);

    for (int index = 0; index < 45; ++index) {
        QByteArray newlineFlood = QStringLiteral("flood-entry-%1\n")
                                       .arg(index, 2, 10, QLatin1Char('0'))
                                       .toUtf8();
        newlineFlood.append(QByteArray(64 * 1024 - newlineFlood.size(), '\n'));
        terminal.appendReceived(newlineFlood);
    }

    QVERIFY(logView->document()->blockCount() <= 20000);
    const QString log = terminal.plainTextLog();
    QVERIFY(log.contains(QStringLiteral("换行过多")));
    QVERIFY(!log.contains(QStringLiteral("flood-entry-00")));
    QVERIFY(log.contains(QStringLiteral("flood-entry-44")));
}

void UtilsTest::tcpClientLoopback()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));

    TcpClientTool client;
    auto *hostEdit = client.findChild<QLineEdit *>(QStringLiteral("tcpHostEdit"));
    auto *portSpin = client.findChild<QSpinBox *>(QStringLiteral("tcpPortSpin"));
    auto *connectButton = client.findChild<QPushButton *>(QStringLiteral("tcpConnectButton"));
    QVERIFY(hostEdit);
    QVERIFY(portSpin);
    QVERIFY(connectButton);

    hostEdit->setText(QStringLiteral("127.0.0.1"));
    portSpin->setValue(static_cast<int>(server.serverPort()));

    QSignalSpy connectionSpy(&server, &QTcpServer::newConnection);
    connectButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(connectionSpy.count() > 0, 3000);
    QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 3000);

    QTcpSocket *peer = server.nextPendingConnection();
    QVERIFY(peer);

    client.terminalWidget()->sendRequested(QByteArray("ping"));
    QTRY_VERIFY_WITH_TIMEOUT(peer->bytesAvailable() >= 4, 2000);
    QCOMPARE(peer->readAll(), QByteArray("ping"));
    QVERIFY(client.terminalWidget()->plainTextLog().contains(QStringLiteral("[TX] ping")));

    QCOMPARE(peer->write(QByteArray("pong")), qint64(4));
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(
        client.terminalWidget()->plainTextLog().contains(QStringLiteral("[RX] pong")),
        2000);
}

void UtilsTest::tcpServerLoopback()
{
    TcpServerTool server;
    QVERIFY(server.startListening(0, QHostAddress::LocalHost));
    QVERIFY(server.serverPort() > 0);

    QTcpSocket client;
    client.connectToHost(QHostAddress::LocalHost, server.serverPort());
    QVERIFY(client.waitForConnected(2000));
    QTRY_COMPARE_WITH_TIMEOUT(server.clientCount(), 1, 2000);

    QCOMPARE(client.write(QByteArray("from-client")), qint64(11));
    QVERIFY(client.waitForBytesWritten(1000));
    QTRY_VERIFY_WITH_TIMEOUT(
        server.terminalWidget()->plainTextLog().contains(QStringLiteral("from-client")),
        2000);

    server.terminalWidget()->sendRequested(QByteArray("from-server"));
    QTRY_VERIFY_WITH_TIMEOUT(client.bytesAvailable() >= 11, 2000);
    QCOMPARE(client.readAll(), QByteArray("from-server"));

    server.stopListening();
    QVERIFY(!server.isListening());
}

void UtilsTest::tcpServerKeepsSelectedClient()
{
    TcpServerTool server;
    QVERIFY(server.startListening(0, QHostAddress::LocalHost));

    QTcpSocket first;
    QTcpSocket selected;
    QTcpSocket third;
    first.connectToHost(QHostAddress::LocalHost, server.serverPort());
    QVERIFY(first.waitForConnected(2000));
    selected.connectToHost(QHostAddress::LocalHost, server.serverPort());
    QVERIFY(selected.waitForConnected(2000));
    third.connectToHost(QHostAddress::LocalHost, server.serverPort());
    QVERIFY(third.waitForConnected(2000));
    QTRY_COMPARE_WITH_TIMEOUT(server.clientCount(), 3, 2000);

    auto *clientCombo = server.findChild<QComboBox *>(QStringLiteral("tcpServerClientCombo"));
    QVERIFY(clientCombo);
    QCOMPARE(clientCombo->count(), 4);
    clientCombo->setCurrentIndex(2);
    const QVariant selectedIdentity = clientCombo->currentData();
    QVERIFY(selectedIdentity.isValid());

    first.abort();
    QTRY_COMPARE_WITH_TIMEOUT(server.clientCount(), 2, 2000);
    QCOMPARE(clientCombo->currentData(), selectedIdentity);

    server.terminalWidget()->sendRequested(QByteArray("only-selected"));
    QTRY_VERIFY_WITH_TIMEOUT(selected.bytesAvailable() >= 13, 2000);
    QCOMPARE(selected.readAll(), QByteArray("only-selected"));
    QTest::qWait(100);
    QCOMPARE(third.bytesAvailable(), qint64(0));

    selected.abort();
    QTRY_COMPARE_WITH_TIMEOUT(server.clientCount(), 1, 2000);
    QCOMPARE(clientCombo->currentIndex(), -1);

    QTcpSocket newcomer;
    newcomer.connectToHost(QHostAddress::LocalHost, server.serverPort());
    QVERIFY(newcomer.waitForConnected(2000));
    QTRY_COMPARE_WITH_TIMEOUT(server.clientCount(), 2, 2000);
    QCOMPARE(clientCombo->currentIndex(), -1);
    server.terminalWidget()->sendRequested(QByteArray("must-not-broadcast"));
    QTest::qWait(100);
    QCOMPARE(third.bytesAvailable(), qint64(0));
    QCOMPARE(newcomer.bytesAvailable(), qint64(0));
}

void UtilsTest::httpClientLoopback()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));

    HttpClientTool client;
    auto *urlEdit = client.findChild<QLineEdit *>(QStringLiteral("httpUrlEdit"));
    auto *sendButton = client.findChild<QPushButton *>(QStringLiteral("httpSendButton"));
    auto *responseBody = client.findChild<QPlainTextEdit *>(QStringLiteral("httpResponseBody"));
    auto *statusLabel = client.findChild<QLabel *>(QStringLiteral("httpStatusLabel"));
    QVERIFY(urlEdit);
    QVERIFY(sendButton);
    QVERIFY(responseBody);
    QVERIFY(statusLabel);

    urlEdit->setText(QStringLiteral("http://127.0.0.1:%1/health")
                         .arg(server.serverPort()));
    QSignalSpy connectionSpy(&server, &QTcpServer::newConnection);
    sendButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(connectionSpy.count() > 0, 3000);

    QTcpSocket *peer = server.nextPendingConnection();
    QVERIFY(peer);
    QTRY_VERIFY_WITH_TIMEOUT(peer->peek(peer->bytesAvailable()).contains("\r\n\r\n"), 2000);
    const QByteArray request = peer->readAll();
    QVERIFY(request.startsWith("GET /health HTTP/1.1\r\n"));

    const QByteArray body("engineer-toolbox");
    const QByteArray response = QByteArray("HTTP/1.1 200 OK\r\n")
        + "Content-Type: text/plain; charset=utf-8\r\n"
        + "Content-Length: " + QByteArray::number(body.size()) + "\r\n"
        + "Connection: close\r\n\r\n" + body;
    QCOMPARE(peer->write(response), qint64(response.size()));
    peer->flush();
    peer->disconnectFromHost();

    QTRY_COMPARE_WITH_TIMEOUT(responseBody->toPlainText(), QString::fromUtf8(body), 3000);
    QVERIFY(statusLabel->text().contains(QStringLiteral("HTTP 200")));

    urlEdit->setText(QStringLiteral("http://127.0.0.1:%1/oversized")
                         .arg(server.serverPort()));
    sendButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 3000);
    QTcpSocket *oversizedPeer = server.nextPendingConnection();
    QVERIFY(oversizedPeer);
    QTRY_VERIFY_WITH_TIMEOUT(
        oversizedPeer->peek(oversizedPeer->bytesAvailable()).contains("\r\n\r\n"), 2000);
    const QByteArray oversizedHeader(
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\n"
        "Content-Length: 100000000\r\nConnection: close\r\n\r\n");
    QCOMPARE(oversizedPeer->write(oversizedHeader), qint64(oversizedHeader.size()));
    oversizedPeer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(statusLabel->text().contains(QStringLiteral("64 MiB")), 3000);
}

void UtilsTest::mqttClientLoopback()
{
    QTcpServer broker;
    QVERIFY(broker.listen(QHostAddress::LocalHost, 0));

    MqttClientTool client;
    auto *hostEdit = client.findChild<QLineEdit *>(QStringLiteral("mqttHostEdit"));
    auto *portSpin = client.findChild<QSpinBox *>(QStringLiteral("mqttPortSpin"));
    auto *connectButton = client.findChild<QPushButton *>(QStringLiteral("mqttConnectButton"));
    auto *subscribeTopic = client.findChild<QLineEdit *>(QStringLiteral("mqttSubscribeTopicEdit"));
    auto *subscribeButton = client.findChild<QPushButton *>(QStringLiteral("mqttSubscribeButton"));
    auto *publishTopic = client.findChild<QLineEdit *>(QStringLiteral("mqttPublishTopicEdit"));
    auto *publishPayload = client.findChild<QPlainTextEdit *>(QStringLiteral("mqttPublishPayloadEdit"));
    auto *publishButton = client.findChild<QPushButton *>(QStringLiteral("mqttPublishButton"));
    auto *log = client.findChild<QPlainTextEdit *>(QStringLiteral("mqttLog"));
    QVERIFY(hostEdit);
    QVERIFY(portSpin);
    QVERIFY(connectButton);
    QVERIFY(subscribeTopic);
    QVERIFY(subscribeButton);
    QVERIFY(publishTopic);
    QVERIFY(publishPayload);
    QVERIFY(publishButton);
    QVERIFY(log);

    hostEdit->setText(QStringLiteral("127.0.0.1"));
    portSpin->setValue(broker.serverPort());
    QSignalSpy connectionSpy(&broker, &QTcpServer::newConnection);
    connectButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(connectionSpy.count() > 0, 3000);
    QTcpSocket *peer = broker.nextPendingConnection();
    QVERIFY(peer);
    QTRY_VERIFY_WITH_TIMEOUT(peer->peek(peer->bytesAvailable()).contains("MQTT"), 2000);
    const QByteArray connectPacket = peer->readAll();
    QCOMPARE(static_cast<quint8>(connectPacket.at(0)), quint8(0x10));
    QVERIFY(connectPacket.contains(QByteArray("MQTT")));

    QCOMPARE(peer->write(QByteArray::fromHex("20020000")), qint64(4));
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(subscribeButton->isEnabled(), 2000);

    subscribeTopic->setText(QStringLiteral("devices/+/state"));
    subscribeButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(
        peer->peek(peer->bytesAvailable()).contains(QByteArray("devices/+/state")), 2000);
    const QByteArray subscribePacket = peer->readAll();
    QCOMPARE(static_cast<quint8>(subscribePacket.at(0)), quint8(0x82));
    QVERIFY(subscribePacket.size() >= 5);
    const quint8 packetIdHigh = static_cast<quint8>(subscribePacket.at(2));
    const quint8 packetIdLow = static_cast<quint8>(subscribePacket.at(3));
    QByteArray suback = QByteArray::fromHex("9003");
    suback.append(static_cast<char>(packetIdHigh));
    suback.append(static_cast<char>(packetIdLow));
    suback.append(char(0x00));
    QCOMPARE(peer->write(suback), qint64(suback.size()));
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(log->toPlainText().contains(QStringLiteral("订阅成功")), 2000);

    publishTopic->setText(QStringLiteral("devices/test/state"));
    publishPayload->setPlainText(QStringLiteral("online"));
    publishButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(peer->peek(peer->bytesAvailable()).contains("online"), 2000);
    const QByteArray publishPacket = peer->readAll();
    QCOMPARE(static_cast<quint8>(publishPacket.at(0)), quint8(0x30));
    QVERIFY(publishPacket.contains(QByteArray("online")));

    const QByteArray incomingTopic("devices/test/state");
    const QByteArray incomingPayload("broker-message");
    QByteArray incomingBody;
    incomingBody.append(static_cast<char>((incomingTopic.size() >> 8) & 0xff));
    incomingBody.append(static_cast<char>(incomingTopic.size() & 0xff));
    incomingBody.append(incomingTopic);
    incomingBody.append(incomingPayload);
    QVERIFY(incomingBody.size() < 128);
    QByteArray incomingPacket;
    incomingPacket.append(char(0x30));
    incomingPacket.append(static_cast<char>(incomingBody.size()));
    incomingPacket.append(incomingBody);
    QCOMPARE(peer->write(incomingPacket), qint64(incomingPacket.size()));
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(log->toPlainText().contains(QStringLiteral("broker-message")),
                             2000);

    const QByteArray longTopic(600, 't');
    QByteArray longBody;
    longBody.append(static_cast<char>((longTopic.size() >> 8) & 0xff));
    longBody.append(static_cast<char>(longTopic.size() & 0xff));
    longBody.append(longTopic);
    longBody.append("small-payload");
    QByteArray longPacket;
    longPacket.append(char(0x30));
    qsizetype remainingLength = longBody.size();
    do {
        quint8 encodedByte = static_cast<quint8>(remainingLength % 128);
        remainingLength /= 128;
        if (remainingLength > 0) {
            encodedByte |= 0x80;
        }
        longPacket.append(static_cast<char>(encodedByte));
    } while (remainingLength > 0);
    longPacket.append(longBody);
    QCOMPARE(peer->write(longPacket), qint64(longPacket.size()));
    peer->flush();
    QTRY_VERIFY_WITH_TIMEOUT(log->toPlainText().contains(QStringLiteral("主题过长")), 2000);
    QVERIFY(log->toPlainText().size() < 64 * 1024);
}

void UtilsTest::sqliteRoundTrip()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString databasePath = directory.filePath(QStringLiteral("toolbox-test.sqlite"));

    SqliteBrowserTool tool;
    QVERIFY2(tool.openDatabaseFile(databasePath), qPrintable(tool.statusText()));
    QVERIFY2(tool.executeSqlText(QStringLiteral(
                 "CREATE TABLE devices(id INTEGER PRIMARY KEY, name TEXT NOT NULL);")),
             qPrintable(tool.statusText()));
    QVERIFY2(tool.executeSqlText(QStringLiteral(
                 "INSERT INTO devices(name) VALUES ('antenna'), ('receiver');")),
             qPrintable(tool.statusText()));
    QVERIFY2(tool.executeSqlText(QStringLiteral(
                 "SELECT id, name FROM devices ORDER BY id;")),
             qPrintable(tool.statusText()));
    QCOMPARE(tool.resultRowCount(), 2);

    QVERIFY2(tool.executeSqlText(QStringLiteral("SELECT zeroblob(1048576) AS payload;")),
             qPrintable(tool.statusText()));
    QCOMPARE(tool.resultRowCount(), 1);
    QVERIFY(tool.resultText(0, 0).contains(QStringLiteral("仅预览前")));
}

void UtilsTest::logViewerLoadsAndFilters()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString logPath = directory.filePath(QStringLiteral("device.log"));
    QFile file(logPath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write("INFO boot\nERROR timeout\nINFO retry\nERROR crc\n"), qint64(45));
    file.close();

    LogViewerTool tool;
    QVERIFY(tool.loadLogFilePath(logPath));
    QCOMPARE(tool.matchCount(), qsizetype(4));
    tool.setFilter(QStringLiteral("ERROR"));
    QCOMPARE(tool.matchCount(), qsizetype(2));
    QVERIFY(tool.visibleText().contains(QStringLiteral("ERROR timeout")));
    QVERIFY(tool.visibleText().contains(QStringLiteral("ERROR crc")));
    QVERIFY(!tool.visibleText().contains(QStringLiteral("INFO boot")));
}

void UtilsTest::modbusTcpReadWriteLoopback()
{
    QTcpServer portProbe;
    QVERIFY(portProbe.listen(QHostAddress::LocalHost, 0));
    const quint16 port = portProbe.serverPort();
    portProbe.close();

    QModbusTcpServer server;
    QModbusDataUnitMap map;
    map.insert(QModbusDataUnit::HoldingRegisters,
               QModbusDataUnit(QModbusDataUnit::HoldingRegisters, 0, 16));
    map.insert(QModbusDataUnit::Coils,
               QModbusDataUnit(QModbusDataUnit::Coils, 0, 16));
    QVERIFY(server.setMap(map));
    server.setServerAddress(1);
    server.setConnectionParameter(QModbusDevice::NetworkAddressParameter,
                                  QStringLiteral("127.0.0.1"));
    server.setConnectionParameter(QModbusDevice::NetworkPortParameter, port);
    QVERIFY(server.connectDevice());
    QTRY_COMPARE_WITH_TIMEOUT(server.state(), QModbusDevice::ConnectedState, 2000);
    QVERIFY(server.setData(QModbusDataUnit::HoldingRegisters, 3, 0x1234));

    ModbusTool client;
    auto *hostEdit = client.findChild<QLineEdit *>(QStringLiteral("modbusHostEdit"));
    auto *portSpin = client.findChild<QSpinBox *>(QStringLiteral("modbusNetworkPortSpin"));
    auto *connectButton = client.findChild<QPushButton *>(QStringLiteral("modbusConnectButton"));
    auto *startAddress = client.findChild<QSpinBox *>(QStringLiteral("modbusStartAddressSpin"));
    auto *countSpin = client.findChild<QSpinBox *>(QStringLiteral("modbusCountSpin"));
    auto *writeValues = client.findChild<QLineEdit *>(QStringLiteral("modbusWriteValuesEdit"));
    auto *readButton = client.findChild<QPushButton *>(QStringLiteral("modbusReadButton"));
    auto *writeButton = client.findChild<QPushButton *>(QStringLiteral("modbusWriteButton"));
    auto *resultTable = client.findChild<QTableWidget *>(QStringLiteral("modbusResultTable"));
    QVERIFY(hostEdit);
    QVERIFY(portSpin);
    QVERIFY(connectButton);
    QVERIFY(startAddress);
    QVERIFY(countSpin);
    QVERIFY(writeValues);
    QVERIFY(readButton);
    QVERIFY(writeButton);
    QVERIFY(resultTable);

    hostEdit->setText(QStringLiteral("127.0.0.1"));
    portSpin->setValue(port);
    startAddress->setValue(3);
    countSpin->setValue(1);
    connectButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(client.isConnected(), 3000);

    readButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(resultTable->rowCount() == 1 && resultTable->item(0, 1), 3000);
    QCOMPARE(resultTable->item(0, 1)->text(), QStringLiteral("4660"));

    QSignalSpy writeSpy(&server, &QModbusServer::dataWritten);
    writeValues->setText(QStringLiteral("99"));
    writeButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(writeSpy.count() > 0, 3000);
    quint16 writtenValue = 0;
    QVERIFY(server.data(QModbusDataUnit::HoldingRegisters, 3, &writtenValue));
    QCOMPARE(writtenValue, quint16(99));
}

void UtilsTest::pingLocalhost()
{
    PingTool tool;
    auto *hostEdit = tool.findChild<QLineEdit *>(QStringLiteral("pingHostEdit"));
    auto *countSpin = tool.findChild<QSpinBox *>(QStringLiteral("pingCountSpin"));
    auto *timeoutSpin = tool.findChild<QSpinBox *>(QStringLiteral("pingTimeoutSpin"));
    auto *startButton = tool.findChild<QPushButton *>(QStringLiteral("pingStartButton"));
    auto *statusLabel = tool.findChild<QLabel *>(QStringLiteral("pingStatusLabel"));
    auto *output = tool.findChild<QPlainTextEdit *>(QStringLiteral("pingOutput"));
    QVERIFY(hostEdit);
    QVERIFY(countSpin);
    QVERIFY(timeoutSpin);
    QVERIFY(startButton);
    QVERIFY(statusLabel);
    QVERIFY(output);

    hostEdit->setText(QStringLiteral("127.0.0.1"));
    countSpin->setValue(1);
    timeoutSpin->setValue(1000);
    startButton->click();
    QTRY_VERIFY_WITH_TIMEOUT(startButton->isEnabled(), 5000);
    QVERIFY2(statusLabel->text().contains(QStringLiteral("目标可达")),
             qPrintable(statusLabel->text()));
    QVERIFY(!output->toPlainText().isEmpty());
}

void UtilsTest::jsonFormatMinifyAndValidate()
{
    const QString source = QStringLiteral("{\"device\":\"天线\",\"values\":[1,true]}");

    const JsonFormatter::Result formatted = JsonFormatter::format(source);
    QVERIFY2(formatted.isValid(), qPrintable(formatted.error));
    QVERIFY(formatted.output.contains(QLatin1Char('\n')));
    QVERIFY(!formatted.output.endsWith(QLatin1Char('\n')));
    QVERIFY(formatted.output.contains(QStringLiteral("天线")));

    const JsonFormatter::Result minified = JsonFormatter::minify(formatted.output);
    QVERIFY2(minified.isValid(), qPrintable(minified.error));
    QVERIFY(!minified.output.contains(QLatin1Char('\n')));

    const JsonFormatter::Result validated = JsonFormatter::validate(minified.output);
    QVERIFY2(validated.isValid(), qPrintable(validated.error));
    QVERIFY(validated.output.isEmpty());
}

void UtilsTest::jsonSupportsTopLevelScalars()
{
    const QStringList scalars = {
        QStringLiteral("true"),
        QStringLiteral("null"),
        QStringLiteral("123.5"),
        QStringLiteral("\"工程师\"")
    };

    for (const QString &scalar : scalars) {
        const JsonFormatter::Result formatted = JsonFormatter::format(scalar);
        QVERIFY2(formatted.isValid(), qPrintable(formatted.error));
        QCOMPARE(formatted.output, scalar);

        const JsonFormatter::Result minified = JsonFormatter::minify(scalar);
        QVERIFY2(minified.isValid(), qPrintable(minified.error));
        QCOMPARE(minified.output, scalar);

        const JsonFormatter::Result validated = JsonFormatter::validate(scalar);
        QVERIFY2(validated.isValid(), qPrintable(validated.error));
    }
}

void UtilsTest::jsonReportsSyntaxLocation()
{
    const JsonFormatter::Result invalid = JsonFormatter::validate(
        QStringLiteral("{\n  \"name\": \"设备\",\n  \"online\": ]\n}"));
    QVERIFY(!invalid.isValid());
    QCOMPARE(invalid.errorLine, 3);
    QCOMPARE(invalid.errorColumn, 13);
    QVERIFY(invalid.error.contains(QStringLiteral("第 3 行")));

    const JsonFormatter::Result unicodePrefix = JsonFormatter::validate(
        QStringLiteral("{\"设备\": ]}"));
    QVERIFY(!unicodePrefix.isValid());
    QCOMPARE(unicodePrefix.errorLine, 1);
    QCOMPARE(unicodePrefix.errorColumn, 8);

    const JsonFormatter::Result garbageAtEnd = JsonFormatter::validate(
        QStringLiteral("{\"a\":1}x"));
    QVERIFY(!garbageAtEnd.isValid());
    QCOMPARE(garbageAtEnd.errorColumn, 8);

    const JsonFormatter::Result missingObjectValue = JsonFormatter::validate(
        QStringLiteral("{\"a\":}"));
    QVERIFY(!missingObjectValue.isValid());
    QCOMPARE(missingObjectValue.errorColumn, 6);

    const JsonFormatter::Result missingArrayValue = JsonFormatter::validate(
        QStringLiteral("[1,]"));
    QVERIFY(!missingArrayValue.isValid());
    QCOMPARE(missingArrayValue.errorColumn, 4);

    const JsonFormatter::Result numberAtEof = JsonFormatter::validate(
        QStringLiteral("{\"a\":1"));
    QVERIFY(!numberAtEof.isValid());
    QCOMPARE(numberAtEof.errorColumn, 7);

    const JsonFormatter::Result twoBooleans = JsonFormatter::validate(
        QStringLiteral("true,false"));
    QVERIFY(!twoBooleans.isValid());
    QVERIFY(!twoBooleans.error.isEmpty());
    QCOMPARE(twoBooleans.errorColumn, 5);

    const JsonFormatter::Result twoStrings = JsonFormatter::validate(
        QStringLiteral("\"a\",\"b\""));
    QVERIFY(!twoStrings.isValid());
    QVERIFY(!twoStrings.error.isEmpty());
    QCOMPARE(twoStrings.errorColumn, 4);

    const JsonFormatter::Result empty = JsonFormatter::validate(QString());
    QVERIFY(!empty.isValid());
    QVERIFY(empty.error.contains(QStringLiteral("请输入")));
}

void UtilsTest::jsonToolInvalidatesStaleOutput()
{
    JsonFormatterTool tool;
    tool.setInputText(QStringLiteral("{\"value\":1}"));
    QVERIFY(tool.format());
    QVERIFY(!tool.outputText().isEmpty());

    tool.setInputText(QStringLiteral("{\"value\":"));
    QVERIFY(tool.outputText().isEmpty());
    QString error;
    QVERIFY(!tool.format(&error));
    QVERIFY(!error.isEmpty());
}

void UtilsTest::udpLoopback()
{
    UdpTool receiver;
    UdpTool sender;
    QVERIFY(receiver.bindLocal(0, QHostAddress::LocalHost));
    QVERIFY(sender.bindLocal(0, QHostAddress::LocalHost));
    QVERIFY(sender.setTargetEndpoint(QStringLiteral("127.0.0.1"), receiver.localPort()));

    sender.terminalWidget()->sendRequested(QByteArray("udp-ping"));
    QTRY_VERIFY_WITH_TIMEOUT(
        receiver.terminalWidget()->plainTextLog().contains(QStringLiteral("[RX] udp-ping")),
        2000);
    const QString senderLog = sender.terminalWidget()->plainTextLog();
    QVERIFY(senderLog.contains(QStringLiteral("[TX] udp-ping")));
    QVERIFY(senderLog.contains(QStringLiteral("127.0.0.1")));
    QVERIFY(senderLog.contains(QString::number(receiver.localPort())));
}

void UtilsTest::runtimePluginsLoadAndCreateWidgets()
{
    PluginManager pluginManager;
    ToolRegistry registry;
    const QString pluginDirectory = QDir(QCoreApplication::applicationDirPath())
                                        .filePath(QStringLiteral("tool-plugins"));

    QCOMPARE(pluginManager.loadFromDirectory(pluginDirectory, &registry), 15);
    QVERIFY2(pluginManager.errors().isEmpty(),
             qPrintable(pluginManager.errors().join(QLatin1Char('\n'))));
    QCOMPARE(registry.tools().size(), 15);

    const QSet<QString> expectedIds = {
        QStringLiteral("data-converter"),
        QStringLiteral("checksum"),
        QStringLiteral("json-formatter"),
        QStringLiteral("serial-terminal"),
        QStringLiteral("tcp-client"),
        QStringLiteral("udp-terminal"),
        QStringLiteral("modbus"),
        QStringLiteral("base64"),
        QStringLiteral("regex"),
        QStringLiteral("uuid"),
        QStringLiteral("sqlite-browser"),
        QStringLiteral("ping"),
        QStringLiteral("mqtt-client"),
        QStringLiteral("http-client"),
        QStringLiteral("log-viewer")
    };
    QSet<QString> loadedIds;
    for (const ToolDescriptor &descriptor : registry.tools()) {
        loadedIds.insert(descriptor.id);
        QWidget *widget = descriptor.factory(nullptr);
        QVERIFY2(widget, qPrintable(QStringLiteral("插件未能创建页面：%1").arg(descriptor.id)));
        delete widget;
    }
    QCOMPARE(loadedIds, expectedIds);

    registry.clear();
    pluginManager.unloadAll();
    QVERIFY2(pluginManager.errors().isEmpty(),
             qPrintable(pluginManager.errors().join(QLatin1Char('\n'))));
}

void UtilsTest::runtimePluginFailuresAreIsolated()
{
    const QDir applicationDirectory(QCoreApplication::applicationDirPath());

    PluginManager missingDirectoryManager;
    ToolRegistry emptyRegistry;
    const QString missingDirectory = applicationDirectory.filePath(
        QStringLiteral("missing-tool-plugins-for-test"));
    QVERIFY(!QDir(missingDirectory).exists());
    QCOMPARE(missingDirectoryManager.loadFromDirectory(missingDirectory, &emptyRegistry), 0);
    QVERIFY(!missingDirectoryManager.errors().isEmpty());
    QVERIFY(emptyRegistry.tools().isEmpty());

    ToolRegistry duplicateRegistry;
    duplicateRegistry.registerTool({
        QStringLiteral("data-converter"),
        QStringLiteral("占位工具"),
        QStringLiteral("测试"),
        QStringLiteral("用于验证重复插件隔离"),
        {},
        [](QWidget *parent) { return new QWidget(parent); }});

    PluginManager duplicateManager;
    const QString pluginDirectory = applicationDirectory.filePath(
        QStringLiteral("tool-plugins"));
    QCOMPARE(duplicateManager.loadFromDirectory(pluginDirectory, &duplicateRegistry), 14);
    QCOMPARE(duplicateRegistry.tools().size(), 15);
    QVERIFY(duplicateManager.errors().join(QLatin1Char('\n')).contains(QStringLiteral("重复")));

    duplicateRegistry.clear();
    duplicateManager.unloadAll();
}

QTEST_MAIN(UtilsTest)

#include "test_utils.moc"
