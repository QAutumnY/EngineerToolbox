#include "tools/MqttClientTool.h"

#include <QAbstractSocket>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QSpinBox>
#include <QStringDecoder>
#include <QTcpSocket>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

#include <limits>

namespace EngineerToolbox {
namespace {

constexpr qsizetype kMaximumPacketBytes = 16 * 1024 * 1024;
constexpr qsizetype kMaximumDisplayedPayloadBytes = 4 * 1024;
constexpr qsizetype kMaximumDisplayedTopicCharacters = 512;
constexpr qsizetype kMaximumUserTopicBytes = 4 * 1024;
constexpr int kMaximumPendingSubscriptions = 1024;
constexpr int kMaximumLogBlocks = 1000;
constexpr qsizetype kMaximumRemainingLength = 268435455;
constexpr qint64 kSocketReadBufferBytes = 512 * 1024;
constexpr qint64 kSocketReadChunkBytes = 64 * 1024;

void appendUInt16(QByteArray &target, quint16 value)
{
    target.append(static_cast<char>((value >> 8) & 0xff));
    target.append(static_cast<char>(value & 0xff));
}

quint16 readUInt16(const QByteArray &source, qsizetype offset)
{
    return static_cast<quint16>((static_cast<quint8>(source.at(offset)) << 8)
                                | static_cast<quint8>(source.at(offset + 1)));
}

QString connackDescription(quint8 returnCode)
{
    switch (returnCode) {
    case 1:
        return MqttClientTool::tr("Broker 不支持 MQTT 3.1.1");
    case 2:
        return MqttClientTool::tr("客户端标识被拒绝");
    case 3:
        return MqttClientTool::tr("Broker 当前不可用");
    case 4:
        return MqttClientTool::tr("用户名或密码格式错误");
    case 5:
        return MqttClientTool::tr("未授权");
    default:
        return MqttClientTool::tr("未知返回码 %1").arg(returnCode);
    }
}

QString displayTopic(const QString &topic)
{
    if (topic.size() <= kMaximumDisplayedTopicCharacters) {
        return topic;
    }
    return topic.first(kMaximumDisplayedTopicCharacters)
           + MqttClientTool::tr("…[主题过长，显示已截断]");
}

} // namespace

MqttClientTool::MqttClientTool(QWidget *parent)
    : QWidget(parent)
    , m_socket(new QTcpSocket(this))
    , m_connectionTimeout(new QTimer(this))
    , m_keepAliveTimer(new QTimer(this))
    , m_hostEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_portSpin(new QSpinBox(this))
    , m_clientIdEdit(new QLineEdit(this))
    , m_userEdit(new QLineEdit(this))
    , m_passwordEdit(new QLineEdit(this))
    , m_keepAliveSpin(new QSpinBox(this))
    , m_connectButton(new QPushButton(tr("连接"), this))
    , m_statusLabel(new QLabel(tr("未连接"), this))
    , m_subscribeTopicEdit(new QLineEdit(QStringLiteral("test/#"), this))
    , m_subscribeButton(new QPushButton(tr("订阅"), this))
    , m_publishTopicEdit(new QLineEdit(QStringLiteral("test/message"), this))
    , m_publishPayloadEdit(new QPlainTextEdit(this))
    , m_publishButton(new QPushButton(tr("发布 QoS 0"), this))
    , m_log(new QPlainTextEdit(this))
{
    m_socket->setReadBufferSize(kSocketReadBufferBytes);

    setObjectName(QStringLiteral("mqttClientTool"));
    m_hostEdit->setObjectName(QStringLiteral("mqttHostEdit"));
    m_portSpin->setObjectName(QStringLiteral("mqttPortSpin"));
    m_clientIdEdit->setObjectName(QStringLiteral("mqttClientIdEdit"));
    m_userEdit->setObjectName(QStringLiteral("mqttUserEdit"));
    m_passwordEdit->setObjectName(QStringLiteral("mqttPasswordEdit"));
    m_keepAliveSpin->setObjectName(QStringLiteral("mqttKeepAliveSpin"));
    m_connectButton->setObjectName(QStringLiteral("mqttConnectButton"));
    m_statusLabel->setObjectName(QStringLiteral("mqttStatusLabel"));
    m_subscribeTopicEdit->setObjectName(QStringLiteral("mqttSubscribeTopicEdit"));
    m_subscribeButton->setObjectName(QStringLiteral("mqttSubscribeButton"));
    m_publishTopicEdit->setObjectName(QStringLiteral("mqttPublishTopicEdit"));
    m_publishPayloadEdit->setObjectName(QStringLiteral("mqttPublishPayloadEdit"));
    m_publishButton->setObjectName(QStringLiteral("mqttPublishButton"));
    m_log->setObjectName(QStringLiteral("mqttLog"));

    m_hostEdit->setClearButtonEnabled(true);
    m_hostEdit->setPlaceholderText(tr("Broker 主机名或 IP"));
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(1883);
    m_clientIdEdit->setText(
        QStringLiteral("EngineerToolbox-%1")
            .arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0')));
    m_clientIdEdit->setClearButtonEnabled(true);
    m_userEdit->setClearButtonEnabled(true);
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_passwordEdit->setClearButtonEnabled(true);
    m_keepAliveSpin->setRange(5, 600);
    m_keepAliveSpin->setValue(60);
    m_keepAliveSpin->setSuffix(tr(" 秒"));
    m_connectButton->setProperty("primary", true);

    m_subscribeTopicEdit->setClearButtonEnabled(true);
    m_subscribeTopicEdit->setPlaceholderText(tr("主题过滤器，例如 sensors/+/value"));
    m_publishTopicEdit->setClearButtonEnabled(true);
    m_publishTopicEdit->setPlaceholderText(tr("发布主题，不允许 + 或 #"));
    m_publishPayloadEdit->setPlaceholderText(tr("UTF-8 消息内容"));
    m_log->setReadOnly(true);
    m_log->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_log->document()->setMaximumBlockCount(kMaximumLogBlocks);

    auto *connectionForm = new QFormLayout;
    connectionForm->addRow(tr("Broker："), m_hostEdit);
    connectionForm->addRow(tr("端口："), m_portSpin);
    connectionForm->addRow(tr("客户端 ID："), m_clientIdEdit);
    connectionForm->addRow(tr("用户名："), m_userEdit);
    connectionForm->addRow(tr("密码："), m_passwordEdit);
    connectionForm->addRow(tr("Keep Alive："), m_keepAliveSpin);

    auto *connectionGroup = new QGroupBox(tr("MQTT 3.1.1 连接"), this);
    connectionGroup->setLayout(connectionForm);

    auto *connectionActions = new QHBoxLayout;
    connectionActions->addWidget(m_connectButton);
    connectionActions->addWidget(new QLabel(tr("状态："), this));
    connectionActions->addWidget(m_statusLabel, 1);

    auto *subscribeLayout = new QHBoxLayout;
    subscribeLayout->addWidget(m_subscribeTopicEdit, 1);
    subscribeLayout->addWidget(m_subscribeButton);
    auto *subscribeGroup = new QGroupBox(tr("订阅主题（QoS 0）"), this);
    subscribeGroup->setLayout(subscribeLayout);

    auto *publishLayout = new QVBoxLayout;
    auto *publishTopicRow = new QHBoxLayout;
    publishTopicRow->addWidget(new QLabel(tr("主题："), this));
    publishTopicRow->addWidget(m_publishTopicEdit, 1);
    publishTopicRow->addWidget(m_publishButton);
    publishLayout->addLayout(publishTopicRow);
    publishLayout->addWidget(m_publishPayloadEdit);
    auto *publishGroup = new QGroupBox(tr("发布消息"), this);
    publishGroup->setLayout(publishLayout);

    auto *operations = new QHBoxLayout;
    operations->addWidget(subscribeGroup, 1);
    operations->addWidget(publishGroup, 2);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    layout->addWidget(connectionGroup);
    layout->addLayout(connectionActions);
    layout->addLayout(operations);
    layout->addWidget(m_log, 1);

    m_connectionTimeout->setSingleShot(true);
    m_connectionTimeout->setInterval(10000);
    m_keepAliveTimer->setInterval(1000);

    connect(m_connectButton, &QPushButton::clicked,
            this, &MqttClientTool::toggleConnection);
    connect(m_hostEdit, &QLineEdit::returnPressed,
            this, &MqttClientTool::toggleConnection);
    connect(m_subscribeButton, &QPushButton::clicked,
            this, &MqttClientTool::subscribe);
    connect(m_subscribeTopicEdit, &QLineEdit::returnPressed,
            this, &MqttClientTool::subscribe);
    connect(m_publishButton, &QPushButton::clicked,
            this, &MqttClientTool::publish);
    connect(m_socket, &QTcpSocket::connected,
            this, &MqttClientTool::handleTcpConnected);
    connect(m_socket, &QTcpSocket::disconnected,
            this, &MqttClientTool::handleTcpDisconnected);
    connect(m_socket, &QTcpSocket::stateChanged, this,
            [this](QAbstractSocket::SocketState state) {
                if (state == QAbstractSocket::UnconnectedState
                    && m_state != State::Disconnected) {
                    handleTcpDisconnected();
                }
            });
    connect(m_socket, &QTcpSocket::readyRead,
            this, &MqttClientTool::handleReadyRead);
    connect(m_socket, &QTcpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError error) {
                Q_UNUSED(error)
                if (!m_userRequestedDisconnect) {
                    appendLog(tr("网络错误：%1").arg(m_socket->errorString()));
                    m_statusLabel->setText(tr("错误：%1").arg(m_socket->errorString()));
                }
            });
    connect(m_connectionTimeout, &QTimer::timeout, this, [this] {
        if (m_state == State::TcpConnecting || m_state == State::AwaitingConnack) {
            appendLog(tr("连接或 MQTT 握手超时。"));
            m_statusLabel->setText(tr("连接超时"));
            m_socket->abort();
        }
    });
    connect(m_keepAliveTimer, &QTimer::timeout,
            this, &MqttClientTool::checkKeepAlive);

    updateUi();
}

MqttClientTool::~MqttClientTool()
{
    m_connectionTimeout->stop();
    m_keepAliveTimer->stop();
    m_userRequestedDisconnect = true;
    m_socket->abort();
}

void MqttClientTool::toggleConnection()
{
    if (m_state == State::Disconnected) {
        connectToBroker();
    } else {
        disconnectFromBroker();
    }
}

void MqttClientTool::connectToBroker()
{
    const QString host = m_hostEdit->text().trimmed();
    const QString clientId = m_clientIdEdit->text();
    if (host.isEmpty()) {
        m_statusLabel->setText(tr("请输入 Broker 地址"));
        m_hostEdit->setFocus();
        return;
    }
    if (!isValidUtf8Field(clientId, true)) {
        m_statusLabel->setText(tr("客户端 ID 不能为空、不能包含空字符且不能超过 65535 字节"));
        m_clientIdEdit->setFocus();
        return;
    }
    if (!isValidUtf8Field(m_userEdit->text(), false)
        || !isValidUtf8Field(m_passwordEdit->text(), false)) {
        m_statusLabel->setText(tr("用户名或密码过长，或包含空字符"));
        return;
    }

    m_hostEdit->setText(host);
    m_userRequestedDisconnect = false;
    m_receiveBuffer.clear();
    m_pendingSubscriptions.clear();
    m_pingOutstanding = false;
    m_state = State::TcpConnecting;
    m_statusLabel->setText(tr("正在连接 TCP…"));
    appendLog(tr("连接 %1:%2…").arg(host).arg(m_portSpin->value()));
    updateUi();
    m_connectionTimeout->start();
    m_socket->connectToHost(host, static_cast<quint16>(m_portSpin->value()));
}

void MqttClientTool::disconnectFromBroker()
{
    m_userRequestedDisconnect = true;
    m_connectionTimeout->stop();
    m_keepAliveTimer->stop();
    m_statusLabel->setText(tr("正在断开…"));

    if (m_state == State::Connected) {
        m_state = State::Disconnecting;
        (void)writePacket(QByteArray::fromHex("e000"));
        m_socket->flush();
        m_socket->disconnectFromHost();
    } else {
        m_socket->abort();
    }
    updateUi();
}

void MqttClientTool::handleTcpConnected()
{
    m_state = State::AwaitingConnack;
    m_statusLabel->setText(tr("正在进行 MQTT 握手…"));
    appendLog(tr("TCP 已连接，发送 MQTT CONNECT。"));
    updateUi();
    m_connectionTimeout->start();
    if (!sendConnectPacket()) {
        protocolError(tr("无法构造或发送 CONNECT 报文"));
    }
}

void MqttClientTool::handleTcpDisconnected()
{
    const bool hadActiveSession = m_state != State::Disconnected;
    m_connectionTimeout->stop();
    m_keepAliveTimer->stop();
    m_receiveBuffer.clear();
    m_pendingSubscriptions.clear();
    m_pingOutstanding = false;
    m_state = State::Disconnected;
    m_statusLabel->setText(tr("未连接"));
    if (hadActiveSession) {
        appendLog(m_userRequestedDisconnect ? tr("已断开连接。") : tr("连接已断开。"));
    }
    updateUi();
}

void MqttClientTool::handleReadyRead()
{
    if (m_state == State::Disconnecting) {
        while (!m_socket->read(kSocketReadChunkBytes).isEmpty()) {
        }
        return;
    }

    while (m_socket->bytesAvailable() > 0) {
        const QByteArray chunk = m_socket->read(kSocketReadChunkBytes);
        if (chunk.isEmpty()) {
            break;
        }
        if (chunk.size() > kMaximumPacketBytes + 5 - m_receiveBuffer.size()) {
            protocolError(tr("接收缓冲区超过 16 MiB 安全限制"));
            return;
        }
        m_receiveBuffer.append(chunk);
    }

    while (!m_receiveBuffer.isEmpty()) {
        if (m_receiveBuffer.size() < 2) {
            return;
        }

        const quint8 fixedHeader = static_cast<quint8>(m_receiveBuffer.at(0));
        qsizetype remainingLength = 0;
        qsizetype multiplier = 1;
        qsizetype cursor = 1;
        bool lengthComplete = false;
        bool nonCanonicalLength = false;

        for (int encodedBytes = 0; encodedBytes < 4; ++encodedBytes) {
            if (cursor >= m_receiveBuffer.size()) {
                return;
            }
            const quint8 encoded = static_cast<quint8>(m_receiveBuffer.at(cursor++));
            remainingLength += static_cast<qsizetype>(encoded & 0x7f) * multiplier;
            if ((encoded & 0x80) == 0) {
                nonCanonicalLength = encodedBytes > 0 && encoded == 0;
                lengthComplete = true;
                break;
            }
            multiplier *= 128;
        }

        if (!lengthComplete) {
            protocolError(tr("MQTT 剩余长度字段超过 4 字节"));
            return;
        }
        if (nonCanonicalLength) {
            protocolError(tr("MQTT 剩余长度使用了非规范编码"));
            return;
        }
        if (remainingLength > kMaximumPacketBytes) {
            protocolError(tr("MQTT 报文超过 16 MiB 安全限制"));
            return;
        }

        const qsizetype totalLength = cursor + remainingLength;
        if (m_receiveBuffer.size() < totalLength) {
            return;
        }

        const QByteArray body = m_receiveBuffer.mid(cursor, remainingLength);
        m_receiveBuffer.remove(0, totalLength);
        processPacket(fixedHeader, body);
        if (m_socket->state() == QAbstractSocket::UnconnectedState) {
            return;
        }
    }
}

void MqttClientTool::processPacket(quint8 fixedHeader, const QByteArray &body)
{
    const quint8 type = fixedHeader >> 4;
    const quint8 flags = fixedHeader & 0x0f;
    if (type == 0 || type == 15) {
        protocolError(tr("收到无效的 MQTT 控制报文类型"));
        return;
    }

    static constexpr quint8 expectedFlags[15] = {
        0, 0, 0, 0xff, 0, 0, 2, 0, 2, 0, 2, 0, 0, 0, 0
    };
    if (type != 3 && flags != expectedFlags[type]) {
        protocolError(tr("MQTT 报文类型 %1 的固定头标志无效").arg(type));
        return;
    }
    if ((m_state == State::AwaitingConnack && type != 2)
        || (m_state != State::AwaitingConnack && m_state != State::Connected)) {
        protocolError(tr("在当前连接状态收到不允许的 MQTT 报文"));
        return;
    }

    switch (type) {
    case 2:
        handleConnack(body);
        break;
    case 3:
        handlePublish(fixedHeader, body);
        break;
    case 9:
        handleSuback(body);
        break;
    case 13:
        if (!body.isEmpty()) {
            protocolError(tr("PINGRESP 正文长度应为 0"));
            return;
        }
        m_pingOutstanding = false;
        appendLog(tr("收到 PINGRESP。"));
        break;
    default:
        protocolError(tr("收到当前客户端不支持的服务端报文类型 %1").arg(type));
        break;
    }
}

void MqttClientTool::handleConnack(const QByteArray &body)
{
    if (m_state != State::AwaitingConnack || body.size() != 2) {
        protocolError(tr("CONNACK 状态或长度无效"));
        return;
    }

    const quint8 acknowledgeFlags = static_cast<quint8>(body.at(0));
    const quint8 returnCode = static_cast<quint8>(body.at(1));
    if ((acknowledgeFlags & 0xfe) != 0 || returnCode > 5
        || (returnCode != 0 && acknowledgeFlags != 0)) {
        protocolError(tr("CONNACK 内容无效"));
        return;
    }
    if ((acknowledgeFlags & 0x01) != 0) {
        protocolError(tr("Clean Session 连接的 CONNACK 不得设置 Session Present"));
        return;
    }
    if (returnCode != 0) {
        appendLog(tr("MQTT 连接被拒绝：%1。").arg(connackDescription(returnCode)));
        m_statusLabel->setText(tr("连接被拒绝：%1").arg(connackDescription(returnCode)));
        m_socket->abort();
        return;
    }

    m_connectionTimeout->stop();
    m_state = State::Connected;
    m_pingOutstanding = false;
    m_statusLabel->setText(tr("已连接 %1:%2")
                               .arg(m_hostEdit->text())
                               .arg(m_portSpin->value()));
    appendLog(tr("MQTT 连接成功（Session Present：%1）。")
                  .arg((acknowledgeFlags & 0x01) ? tr("是") : tr("否")));
    m_keepAliveTimer->start();
    updateUi();
}

void MqttClientTool::handleSuback(const QByteArray &body)
{
    if (body.size() < 3) {
        protocolError(tr("SUBACK 长度无效"));
        return;
    }

    const quint16 packetId = readUInt16(body, 0);
    if (packetId == 0) {
        protocolError(tr("SUBACK 报文标识不能为 0"));
        return;
    }
    for (qsizetype index = 2; index < body.size(); ++index) {
        const quint8 result = static_cast<quint8>(body.at(index));
        if (result != 0 && result != 1 && result != 2 && result != 0x80) {
            protocolError(tr("SUBACK 返回码无效"));
            return;
        }
    }

    const QString topic = m_pendingSubscriptions.take(packetId);
    const quint8 result = static_cast<quint8>(body.at(2));
    if (topic.isEmpty()) {
        appendLog(tr("收到未知报文标识 %1 的 SUBACK。").arg(packetId));
    } else if (result == 0x80) {
        appendLog(tr("订阅被 Broker 拒绝：%1").arg(topic));
    } else {
        appendLog(tr("订阅成功：%1（授予 QoS %2）").arg(topic).arg(result));
    }
}

void MqttClientTool::handlePublish(quint8 fixedHeader, const QByteArray &body)
{
    const quint8 qos = (fixedHeader >> 1) & 0x03;
    if (qos == 3) {
        protocolError(tr("PUBLISH 的 QoS 值无效"));
        return;
    }
    if (qos == 2) {
        protocolError(tr("当前最小客户端不支持接收 QoS 2 消息"));
        return;
    }
    if (body.size() < 2) {
        protocolError(tr("PUBLISH 缺少主题长度"));
        return;
    }

    const quint16 topicLength = readUInt16(body, 0);
    qsizetype cursor = 2;
    if (topicLength == 0 || cursor + topicLength > body.size()) {
        protocolError(tr("PUBLISH 主题长度无效"));
        return;
    }

    const QByteArray topicBytes = body.mid(cursor, topicLength);
    cursor += topicLength;
    QStringDecoder topicDecoder(QStringDecoder::Utf8);
    const QString topic = topicDecoder.decode(topicBytes);
    if (topicDecoder.hasError() || !isValidPublishTopic(topic)) {
        protocolError(tr("PUBLISH 主题不是有效的 MQTT UTF-8 主题"));
        return;
    }

    quint16 packetId = 0;
    if (qos == 1) {
        if (cursor + 2 > body.size()) {
            protocolError(tr("QoS 1 PUBLISH 缺少报文标识"));
            return;
        }
        packetId = readUInt16(body, cursor);
        cursor += 2;
        if (packetId == 0) {
            protocolError(tr("PUBLISH 报文标识不能为 0"));
            return;
        }
    }

    const QByteArray payload = body.mid(cursor);
    const QByteArray visiblePayload = payload.first(
        qMin(payload.size(), kMaximumDisplayedPayloadBytes));
    QStringDecoder payloadDecoder(QStringDecoder::Utf8);
    QString payloadText = payloadDecoder.decode(visiblePayload);
    if (payloadDecoder.hasError() || visiblePayload.contains('\0')) {
        payloadText = tr("[二进制] %1").arg(QString::fromLatin1(visiblePayload.toHex(' ')));
    }
    if (payload.size() > kMaximumDisplayedPayloadBytes) {
        payloadText.append(tr("\n[消息共 %1 字节，显示已截断]").arg(payload.size()));
    }

    const bool retained = (fixedHeader & 0x01) != 0;
    const bool duplicate = (fixedHeader & 0x08) != 0;
    appendLog(tr("收到主题 %1（QoS %2%3%4）：\n%5")
                  .arg(displayTopic(topic))
                  .arg(qos)
                  .arg(retained ? tr("，保留") : QString())
                  .arg(duplicate ? tr("，重复") : QString())
                  .arg(payloadText));

    if (qos == 1) {
        QByteArray ackBody;
        appendUInt16(ackBody, packetId);
        if (!writePacket(makePacket(0x40, ackBody))) {
            protocolError(tr("发送 PUBACK 失败"));
        }
    }
}

void MqttClientTool::subscribe()
{
    if (m_state != State::Connected) {
        appendLog(tr("订阅失败：MQTT 尚未连接。"));
        return;
    }

    const QString topic = m_subscribeTopicEdit->text().trimmed();
    if (!isValidTopicFilter(topic) || topic.toUtf8().size() > kMaximumUserTopicBytes) {
        m_statusLabel->setText(tr("主题过滤器无效或超过 4 KiB"));
        m_subscribeTopicEdit->setFocus();
        return;
    }
    if (m_pendingSubscriptions.size() >= kMaximumPendingSubscriptions) {
        m_statusLabel->setText(tr("待确认订阅已达到 1024 条安全上限"));
        return;
    }

    const quint16 packetId = nextPacketIdentifier();
    if (packetId == 0) {
        m_statusLabel->setText(tr("待确认订阅过多，请稍后重试"));
        return;
    }
    QByteArray body;
    appendUInt16(body, packetId);
    if (!appendUtf8String(body, topic)) {
        m_statusLabel->setText(tr("主题过滤器超过 65535 字节"));
        return;
    }
    body.append(char(0)); // Requested QoS 0

    if (writePacket(makePacket(0x82, body))) {
        m_pendingSubscriptions.insert(packetId, topic);
        m_subscribeTopicEdit->setText(topic);
        appendLog(tr("发送订阅：%1（报文标识 %2）").arg(topic).arg(packetId));
    }
}

void MqttClientTool::publish()
{
    if (m_state != State::Connected) {
        appendLog(tr("发布失败：MQTT 尚未连接。"));
        return;
    }

    const QString topic = m_publishTopicEdit->text().trimmed();
    if (!isValidPublishTopic(topic) || topic.toUtf8().size() > kMaximumUserTopicBytes) {
        m_statusLabel->setText(tr("发布主题无效、包含通配符或超过 4 KiB"));
        m_publishTopicEdit->setFocus();
        return;
    }

    QByteArray body;
    if (!appendUtf8String(body, topic)) {
        m_statusLabel->setText(tr("发布主题超过 65535 字节"));
        return;
    }
    const QByteArray payload = m_publishPayloadEdit->toPlainText().toUtf8();
    body.append(payload);
    if (body.size() > kMaximumPacketBytes) {
        m_statusLabel->setText(tr("消息超过 16 MiB 安全限制"));
        return;
    }

    if (writePacket(makePacket(0x30, body))) {
        m_publishTopicEdit->setText(topic);
        appendLog(tr("已发布 QoS 0 消息到 %1（%2 字节）。")
                      .arg(topic)
                      .arg(payload.size()));
    }
}

void MqttClientTool::checkKeepAlive()
{
    if (m_state != State::Connected) {
        return;
    }

    const qint64 keepAliveMilliseconds = static_cast<qint64>(m_keepAliveSpin->value()) * 1000;
    if (m_pingOutstanding) {
        if (m_pingSent.isValid() && m_pingSent.elapsed() >= keepAliveMilliseconds) {
            appendLog(tr("等待 PINGRESP 超时，断开连接。"));
            m_statusLabel->setText(tr("Keep Alive 超时"));
            m_socket->abort();
        }
        return;
    }

    if (!m_lastSend.isValid() || m_lastSend.elapsed() >= keepAliveMilliseconds) {
        if (writePacket(QByteArray::fromHex("c000"))) {
            m_pingOutstanding = true;
            m_pingSent.restart();
            appendLog(tr("发送 PINGREQ。"));
        }
    }
}

void MqttClientTool::protocolError(const QString &message)
{
    appendLog(tr("协议错误：%1，连接将关闭。").arg(message));
    m_statusLabel->setText(tr("协议错误"));
    m_userRequestedDisconnect = false;
    m_socket->abort();
}

void MqttClientTool::appendLog(const QString &message)
{
    m_log->appendPlainText(QStringLiteral("[%1] %2")
                               .arg(QDateTime::currentDateTime().toString(
                                        QStringLiteral("HH:mm:ss.zzz")),
                                    message));
}

void MqttClientTool::updateUi()
{
    const bool disconnected = m_state == State::Disconnected;
    const bool connected = m_state == State::Connected;
    m_hostEdit->setEnabled(disconnected);
    m_portSpin->setEnabled(disconnected);
    m_clientIdEdit->setEnabled(disconnected);
    m_userEdit->setEnabled(disconnected);
    m_passwordEdit->setEnabled(disconnected);
    m_keepAliveSpin->setEnabled(disconnected);
    m_connectButton->setText(disconnected ? tr("连接") : tr("断开 / 取消"));
    m_connectButton->setEnabled(m_state != State::Disconnecting);
    m_subscribeTopicEdit->setEnabled(connected);
    m_subscribeButton->setEnabled(connected);
    m_publishTopicEdit->setEnabled(connected);
    m_publishPayloadEdit->setEnabled(connected);
    m_publishButton->setEnabled(connected);
}

bool MqttClientTool::sendConnectPacket()
{
    QByteArray variableHeader;
    if (!appendUtf8String(variableHeader, QStringLiteral("MQTT"))) {
        return false;
    }
    variableHeader.append(char(4)); // MQTT 3.1.1 protocol level

    const QString user = m_userEdit->text();
    const QString password = m_passwordEdit->text();
    const bool hasPassword = !password.isEmpty();
    const bool hasUserName = !user.isEmpty() || hasPassword;
    quint8 connectFlags = 0x02; // Clean Session
    if (hasUserName) {
        connectFlags |= 0x80;
    }
    if (hasPassword) {
        connectFlags |= 0x40;
    }
    variableHeader.append(static_cast<char>(connectFlags));
    appendUInt16(variableHeader, static_cast<quint16>(m_keepAliveSpin->value()));

    QByteArray payload;
    if (!appendUtf8String(payload, m_clientIdEdit->text())) {
        return false;
    }
    if (hasUserName && !appendUtf8String(payload, user)) {
        return false;
    }
    if (hasPassword && !appendUtf8String(payload, password)) {
        return false;
    }

    variableHeader.append(payload);
    return writePacket(makePacket(0x10, variableHeader));
}

bool MqttClientTool::writePacket(const QByteArray &packet)
{
    if (packet.isEmpty() || m_socket->state() != QAbstractSocket::ConnectedState) {
        return false;
    }

    const qint64 queued = m_socket->write(packet);
    if (queued != packet.size()) {
        appendLog(queued < 0
                      ? tr("发送失败：%1").arg(m_socket->errorString())
                      : tr("发送缓冲区仅接收 %1/%2 字节").arg(queued).arg(packet.size()));
        m_socket->abort();
        return false;
    }
    m_lastSend.restart();
    return true;
}

quint16 MqttClientTool::nextPacketIdentifier()
{
    for (int attempt = 0; attempt < std::numeric_limits<quint16>::max(); ++attempt) {
        ++m_lastPacketIdentifier;
        if (m_lastPacketIdentifier == 0) {
            ++m_lastPacketIdentifier;
        }
        if (!m_pendingSubscriptions.contains(m_lastPacketIdentifier)) {
            return m_lastPacketIdentifier;
        }
    }
    return 0;
}

QByteArray MqttClientTool::makePacket(quint8 fixedHeader, const QByteArray &body)
{
    if (body.size() > kMaximumRemainingLength) {
        return {};
    }

    QByteArray packet;
    packet.reserve(body.size() + 5);
    packet.append(static_cast<char>(fixedHeader));

    qsizetype remaining = body.size();
    do {
        quint8 encoded = static_cast<quint8>(remaining % 128);
        remaining /= 128;
        if (remaining > 0) {
            encoded |= 0x80;
        }
        packet.append(static_cast<char>(encoded));
    } while (remaining > 0);
    packet.append(body);
    return packet;
}

bool MqttClientTool::appendUtf8String(QByteArray &target, const QString &value)
{
    if (!isValidUtf8Field(value, false)) {
        return false;
    }
    const QByteArray bytes = value.toUtf8();
    appendUInt16(target, static_cast<quint16>(bytes.size()));
    target.append(bytes);
    return true;
}

bool MqttClientTool::isValidUtf8Field(const QString &value, bool requireNonEmpty)
{
    if ((requireNonEmpty && value.isEmpty()) || value.contains(QChar::Null)) {
        return false;
    }
    return value.toUtf8().size() <= std::numeric_limits<quint16>::max();
}

bool MqttClientTool::isValidTopicFilter(const QString &topic)
{
    if (!isValidUtf8Field(topic, true)) {
        return false;
    }

    const QStringList levels = topic.split(QLatin1Char('/'), Qt::KeepEmptyParts);
    for (int index = 0; index < levels.size(); ++index) {
        const QString &level = levels.at(index);
        if (level.contains(QLatin1Char('+')) && level != QStringLiteral("+")) {
            return false;
        }
        if (level.contains(QLatin1Char('#'))
            && (level != QStringLiteral("#") || index != levels.size() - 1)) {
            return false;
        }
    }
    return true;
}

bool MqttClientTool::isValidPublishTopic(const QString &topic)
{
    return isValidUtf8Field(topic, true)
           && !topic.contains(QLatin1Char('+'))
           && !topic.contains(QLatin1Char('#'));
}

} // namespace EngineerToolbox
