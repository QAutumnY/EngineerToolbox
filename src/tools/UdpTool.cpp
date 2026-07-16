#include "UdpTool.h"

#include "widgets/TerminalWidget.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkDatagram>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>

namespace EngineerToolbox {

UdpTool::UdpTool(QWidget *parent)
    : QWidget(parent)
    , m_socket(this)
    , m_terminal(new TerminalWidget(this))
    , m_localAddressEdit(new QLineEdit(QStringLiteral("0.0.0.0"), this))
    , m_localPortSpin(new QSpinBox(this))
    , m_shareAddressCheck(new QCheckBox(tr("允许地址复用"), this))
    , m_bindButton(new QPushButton(tr("绑定"), this))
    , m_bindStatusLabel(new QLabel(tr("未绑定"), this))
    , m_targetAddressEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_targetPortSpin(new QSpinBox(this))
{
    setObjectName(QStringLiteral("udpTool"));

    m_localAddressEdit->setObjectName(QStringLiteral("udpLocalAddressEdit"));
    m_localAddressEdit->setPlaceholderText(tr("本地 IP，例如 0.0.0.0 或 ::"));
    m_localAddressEdit->setClearButtonEnabled(true);

    m_localPortSpin->setObjectName(QStringLiteral("udpLocalPortSpin"));
    m_localPortSpin->setRange(0, 65535);
    m_localPortSpin->setValue(5000);
    m_localPortSpin->setSpecialValueText(tr("自动"));

    m_shareAddressCheck->setObjectName(QStringLiteral("udpShareAddressCheck"));
    m_bindButton->setObjectName(QStringLiteral("udpBindButton"));
    m_bindStatusLabel->setObjectName(QStringLiteral("udpBindStatusLabel"));

    m_targetAddressEdit->setObjectName(QStringLiteral("udpTargetAddressEdit"));
    m_targetAddressEdit->setPlaceholderText(tr("目标 IP，例如 192.168.1.100"));
    m_targetAddressEdit->setClearButtonEnabled(true);

    m_targetPortSpin->setObjectName(QStringLiteral("udpTargetPortSpin"));
    m_targetPortSpin->setRange(1, 65535);
    m_targetPortSpin->setValue(5000);

    auto *localForm = new QFormLayout;
    localForm->addRow(tr("本地地址："), m_localAddressEdit);
    localForm->addRow(tr("本地端口："), m_localPortSpin);
    localForm->addRow(QString(), m_shareAddressCheck);

    auto *localGroup = new QGroupBox(tr("本地绑定"), this);
    localGroup->setLayout(localForm);

    auto *targetForm = new QFormLayout;
    targetForm->addRow(tr("目标地址："), m_targetAddressEdit);
    targetForm->addRow(tr("目标端口："), m_targetPortSpin);

    auto *targetGroup = new QGroupBox(tr("发送目标"), this);
    targetGroup->setLayout(targetForm);

    auto *settingsRow = new QHBoxLayout;
    settingsRow->addWidget(localGroup, 1);
    settingsRow->addWidget(targetGroup, 1);

    auto *bindingRow = new QHBoxLayout;
    bindingRow->addWidget(m_bindButton);
    bindingRow->addWidget(new QLabel(tr("状态："), this));
    bindingRow->addWidget(m_bindStatusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addLayout(settingsRow);
    layout->addLayout(bindingRow);
    layout->addWidget(m_terminal, 1);

    connect(m_bindButton, &QPushButton::clicked, this, &UdpTool::toggleBinding);
    connect(m_localAddressEdit, &QLineEdit::returnPressed, this, &UdpTool::toggleBinding);
    connect(m_terminal, &TerminalWidget::sendRequested, this, &UdpTool::sendDatagram);
    connect(&m_socket, &QUdpSocket::readyRead, this, &UdpTool::readPendingDatagrams);
    connect(&m_socket, &QUdpSocket::stateChanged, this, [this] {
        updateUiState();
    });
    connect(&m_socket, &QUdpSocket::errorOccurred, this, &UdpTool::handleSocketError);
    connect(m_targetAddressEdit, &QLineEdit::textChanged, this, [this] {
        updateUiState();
    });
    connect(m_targetPortSpin, &QSpinBox::valueChanged, this, [this] {
        updateUiState();
    });

    updateUiState();
}

UdpTool::~UdpTool()
{
    m_socket.close();
}

TerminalWidget *UdpTool::terminalWidget() const
{
    return m_terminal;
}

bool UdpTool::isBound() const
{
    return m_socket.state() == QAbstractSocket::BoundState;
}

bool UdpTool::bindLocal(quint16 localPort,
                        const QHostAddress &localAddress,
                        bool shareAddress)
{
    if (localAddress.isNull()) {
        m_bindStatusLabel->setText(tr("本地地址无效"));
        m_terminal->appendSystemMessage(tr("无法绑定：本地地址无效。"));
        return false;
    }

    if (isBound()) {
        unbindLocal();
    }

    QAbstractSocket::BindMode bindMode = QAbstractSocket::DefaultForPlatform;
    if (shareAddress) {
        bindMode = QAbstractSocket::ShareAddress | QAbstractSocket::ReuseAddressHint;
    }

    if (!m_socket.bind(localAddress, localPort, bindMode)) {
        m_bindStatusLabel->setText(tr("绑定失败：%1").arg(m_socket.errorString()));
        m_terminal->appendSystemMessage(
            tr("UDP 绑定 %1:%2 失败：%3")
                .arg(localAddress.toString())
                .arg(localPort)
                .arg(m_socket.errorString()));
        updateUiState();
        return false;
    }

    m_localAddressEdit->setText(localAddress.toString());
    m_localPortSpin->setValue(static_cast<int>(m_socket.localPort()));
    m_shareAddressCheck->setChecked(shareAddress);
    m_bindStatusLabel->setText(
        tr("已绑定 %1:%2").arg(m_socket.localAddress().toString()).arg(m_socket.localPort()));
    m_terminal->appendSystemMessage(
        tr("UDP 已绑定到 %1:%2。")
            .arg(m_socket.localAddress().toString())
            .arg(m_socket.localPort()));
    updateUiState();
    emit boundChanged(true);
    return true;
}

void UdpTool::unbindLocal()
{
    if (!isBound()) {
        updateUiState();
        return;
    }

    const QString endpoint = QStringLiteral("%1:%2")
                                 .arg(m_socket.localAddress().toString())
                                 .arg(m_socket.localPort());
    m_socket.close();
    m_bindStatusLabel->setText(tr("未绑定"));
    m_terminal->appendSystemMessage(tr("UDP 已从 %1 解绑。").arg(endpoint));
    updateUiState();
    emit boundChanged(false);
}

bool UdpTool::setTargetEndpoint(const QString &address, quint16 port)
{
    QHostAddress parsedAddress;
    if (!parseAddress(address, &parsedAddress) || port == 0) {
        return false;
    }

    m_targetAddressEdit->setText(parsedAddress.toString());
    m_targetPortSpin->setValue(static_cast<int>(port));
    updateUiState();
    return true;
}

QHostAddress UdpTool::targetAddress() const
{
    QHostAddress address;
    parseAddress(m_targetAddressEdit->text(), &address);
    return address;
}

quint16 UdpTool::targetPort() const
{
    return static_cast<quint16>(m_targetPortSpin->value());
}

quint16 UdpTool::localPort() const
{
    return isBound() ? m_socket.localPort() : 0;
}

void UdpTool::toggleBinding()
{
    if (isBound()) {
        unbindLocal();
        return;
    }

    QHostAddress localAddress;
    if (!parseAddress(m_localAddressEdit->text(), &localAddress)) {
        m_bindStatusLabel->setText(tr("本地地址无效"));
        m_terminal->appendSystemMessage(
            tr("本地地址“%1”无效，请输入 IPv4 或 IPv6 地址。")
                .arg(m_localAddressEdit->text().trimmed()));
        m_localAddressEdit->setFocus();
        return;
    }

    bindLocal(static_cast<quint16>(m_localPortSpin->value()),
              localAddress,
              m_shareAddressCheck->isChecked());
}

void UdpTool::sendDatagram(const QByteArray &payload)
{
    if (!isBound()) {
        m_terminal->appendSystemMessage(tr("发送失败：请先绑定本地 UDP 端口。"));
        return;
    }

    QHostAddress destination;
    if (!parseAddress(m_targetAddressEdit->text(), &destination)) {
        m_terminal->appendSystemMessage(
            tr("发送失败：目标地址“%1”无效。")
                .arg(m_targetAddressEdit->text().trimmed()));
        m_targetAddressEdit->setFocus();
        updateUiState();
        return;
    }

    const quint16 destinationPort = targetPort();
    if (destinationPort == 0) {
        m_terminal->appendSystemMessage(tr("发送失败：目标端口必须为 1 到 65535。"));
        return;
    }

    const qint64 sent = m_socket.writeDatagram(payload, destination, destinationPort);
    if (sent < 0) {
        m_terminal->appendSystemMessage(tr("UDP 发送失败：%1").arg(m_socket.errorString()));
    } else if (sent != payload.size()) {
        m_terminal->appendSystemMessage(
            tr("UDP 仅发送了 %1/%2 字节。 ").arg(sent).arg(payload.size()));
    } else {
        m_terminal->appendSystemMessage(
            tr("UDP 已发送到 %1:%2（%3 字节）")
                .arg(destination.toString())
                .arg(destinationPort)
                .arg(sent));
        m_terminal->appendSent(payload);
    }
}

void UdpTool::readPendingDatagrams()
{
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket.receiveDatagram();
        if (!datagram.isValid()) {
            m_terminal->appendSystemMessage(
                tr("读取 UDP 数据报失败：%1").arg(m_socket.errorString()));
            break;
        }

        m_terminal->appendSystemMessage(
            tr("收到来自 %1:%2 的 UDP 数据报（%3 字节）")
                .arg(datagram.senderAddress().toString())
                .arg(datagram.senderPort())
                .arg(datagram.data().size()));
        m_terminal->appendReceivedDatagram(datagram.data());
    }
}

void UdpTool::updateUiState()
{
    const bool bound = isBound();
    QHostAddress destination;
    const bool targetValid = parseAddress(m_targetAddressEdit->text(), &destination)
                             && m_targetPortSpin->value() > 0;

    m_localAddressEdit->setEnabled(!bound);
    m_localPortSpin->setEnabled(!bound);
    m_shareAddressCheck->setEnabled(!bound);
    m_bindButton->setText(bound ? tr("解绑") : tr("绑定"));
    m_terminal->setSendEnabled(bound && targetValid);

    if (bound) {
        m_bindStatusLabel->setText(
            tr("已绑定 %1:%2").arg(m_socket.localAddress().toString()).arg(m_socket.localPort()));
    } else if (!m_bindStatusLabel->text().startsWith(tr("绑定失败"))
               && m_bindStatusLabel->text() != tr("本地地址无效")) {
        m_bindStatusLabel->setText(tr("未绑定"));
    }
}

void UdpTool::handleSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    const QString reason = m_socket.errorString();
    m_terminal->appendSystemMessage(tr("UDP 错误：%1").arg(reason));
    if (!isBound()) {
        m_bindStatusLabel->setText(tr("套接字错误：%1").arg(reason));
        updateUiState();
    }
}

bool UdpTool::parseAddress(const QString &text, QHostAddress *address) const
{
    if (!address) {
        return false;
    }
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        address->clear();
        return false;
    }
    return address->setAddress(trimmed);
}

} // namespace EngineerToolbox
