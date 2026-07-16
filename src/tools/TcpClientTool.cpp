#include "TcpClientTool.h"

#include "widgets/TerminalWidget.h"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

namespace EngineerToolbox {
namespace {

constexpr qint64 kSocketReadBufferBytes = 512 * 1024;
constexpr qint64 kSocketReadChunkBytes = 64 * 1024;

} // namespace

TcpClientTool::TcpClientTool(QWidget *parent)
    : QWidget(parent)
    , m_socket(this)
    , m_terminal(new TerminalWidget(this))
    , m_hostEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_portSpin(new QSpinBox(this))
    , m_autoReconnectCheck(new QCheckBox(tr("断线自动重连"), this))
    , m_reconnectDelaySpin(new QSpinBox(this))
    , m_connectButton(new QPushButton(tr("连接"), this))
    , m_statusLabel(new QLabel(tr("未连接"), this))
    , m_reconnectTimer(new QTimer(this))
    , m_connectTimeoutTimer(new QTimer(this))
{
    m_socket.setReadBufferSize(kSocketReadBufferBytes);

    setObjectName(QStringLiteral("tcpClientTool"));
    m_hostEdit->setObjectName(QStringLiteral("tcpHostEdit"));
    m_portSpin->setObjectName(QStringLiteral("tcpPortSpin"));
    m_connectButton->setObjectName(QStringLiteral("tcpConnectButton"));
    m_connectButton->setProperty("primary", true);
    m_statusLabel->setObjectName(QStringLiteral("tcpStatusLabel"));

    m_hostEdit->setClearButtonEnabled(true);
    m_hostEdit->setPlaceholderText(tr("主机名或 IP 地址"));
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(502);
    m_autoReconnectCheck->setChecked(true);
    m_reconnectDelaySpin->setRange(1, 60);
    m_reconnectDelaySpin->setValue(3);
    m_reconnectDelaySpin->setSuffix(tr(" 秒"));

    auto *form = new QFormLayout;
    form->addRow(tr("服务器："), m_hostEdit);
    form->addRow(tr("端口："), m_portSpin);

    auto *reconnectRow = new QHBoxLayout;
    reconnectRow->setContentsMargins(0, 0, 0, 0);
    reconnectRow->addWidget(m_autoReconnectCheck);
    reconnectRow->addWidget(new QLabel(tr("间隔："), this));
    reconnectRow->addWidget(m_reconnectDelaySpin);
    reconnectRow->addStretch();

    auto *reconnectWidget = new QWidget(this);
    reconnectWidget->setLayout(reconnectRow);
    form->addRow(tr("重连："), reconnectWidget);

    auto *settingsGroup = new QGroupBox(tr("TCP 客户端设置"), this);
    settingsGroup->setLayout(form);

    auto *connectionBar = new QHBoxLayout;
    connectionBar->addWidget(m_connectButton);
    connectionBar->addWidget(new QLabel(tr("状态："), this));
    connectionBar->addWidget(m_statusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(settingsGroup);
    layout->addLayout(connectionBar);
    layout->addWidget(m_terminal, 1);

    m_reconnectTimer->setSingleShot(true);
    m_connectTimeoutTimer->setSingleShot(true);
    m_connectTimeoutTimer->setInterval(10000);

    connect(m_connectButton, &QPushButton::clicked, this, &TcpClientTool::toggleConnection);
    connect(m_hostEdit, &QLineEdit::returnPressed, this, &TcpClientTool::toggleConnection);
    connect(m_terminal, &TerminalWidget::sendRequested, this, &TcpClientTool::writeData);
    connect(&m_socket, &QTcpSocket::readyRead, this, [this] {
        while (m_socket.bytesAvailable() > 0) {
            const QByteArray chunk = m_socket.read(kSocketReadChunkBytes);
            if (chunk.isEmpty()) {
                break;
            }
            m_terminal->appendReceived(chunk);
        }
    });
    connect(&m_socket, &QTcpSocket::connected, this, [this] {
        m_connectTimeoutTimer->stop();
        m_retryCount = 0;
        m_terminal->appendSystemMessage(tr("已连接到 %1。").arg(endpointText()));
    });
    connect(&m_socket, &QTcpSocket::disconnected, this, [this] {
        m_connectTimeoutTimer->stop();
        if (m_hasConnectionRequest) {
            m_terminal->appendSystemMessage(tr("与 %1 的连接已断开。").arg(endpointText()));
        }
        scheduleReconnect();
    });
    connect(&m_socket, &QTcpSocket::stateChanged,
            this, &TcpClientTool::handleStateChanged);
    connect(&m_socket, &QTcpSocket::errorOccurred,
            this, &TcpClientTool::handleSocketError);
    connect(m_reconnectTimer, &QTimer::timeout, this, [this] {
        if (!m_userRequestedDisconnect && m_autoReconnectCheck->isChecked()) {
            startConnection(false);
        }
    });
    connect(m_connectTimeoutTimer, &QTimer::timeout, this, [this] {
        if (m_socket.state() == QAbstractSocket::ConnectingState
            || m_socket.state() == QAbstractSocket::HostLookupState) {
            m_terminal->appendSystemMessage(tr("连接 %1 超时。").arg(endpointText()));
            m_socket.abort();
            scheduleReconnect();
        }
    });
    connect(m_autoReconnectCheck, &QCheckBox::toggled, this, [this](bool checked) {
        m_reconnectDelaySpin->setEnabled(checked);
        if (!checked) {
            m_reconnectTimer->stop();
            if (m_socket.state() == QAbstractSocket::UnconnectedState
                && m_hasConnectionRequest && !m_userRequestedDisconnect) {
                m_statusLabel->setText(tr("连接已断开（自动重连关闭）"));
            }
        } else if (m_socket.state() == QAbstractSocket::UnconnectedState) {
            scheduleReconnect();
        }
    });

    updateConnectionUi();
}

TcpClientTool::~TcpClientTool()
{
    m_userRequestedDisconnect = true;
    m_reconnectTimer->stop();
    m_connectTimeoutTimer->stop();
    m_socket.abort();
}

TerminalWidget *TcpClientTool::terminalWidget() const
{
    return m_terminal;
}

bool TcpClientTool::isConnected() const
{
    return m_socket.state() == QAbstractSocket::ConnectedState;
}

void TcpClientTool::toggleConnection()
{
    if (m_socket.state() != QAbstractSocket::UnconnectedState
        || m_reconnectTimer->isActive()) {
        disconnectByUser();
    } else {
        startConnection(true);
    }
}

void TcpClientTool::startConnection(bool resetRetryCount)
{
    const QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty()) {
        m_statusLabel->setText(tr("请输入服务器地址"));
        m_hostEdit->setFocus();
        return;
    }
    if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        return;
    }

    if (resetRetryCount) {
        m_retryCount = 0;
    }
    m_hasConnectionRequest = true;
    m_userRequestedDisconnect = false;
    m_reconnectTimer->stop();
    m_hostEdit->setText(host);

    if (m_retryCount > 0) {
        m_statusLabel->setText(tr("正在进行第 %1 次重连：%2")
                                   .arg(m_retryCount)
                                   .arg(endpointText()));
    } else {
        m_statusLabel->setText(tr("正在连接 %1…").arg(endpointText()));
    }
    updateConnectionUi();
    m_connectTimeoutTimer->start();
    m_socket.connectToHost(host, static_cast<quint16>(m_portSpin->value()));
}

void TcpClientTool::disconnectByUser()
{
    m_userRequestedDisconnect = true;
    m_hasConnectionRequest = false;
    m_retryCount = 0;
    m_reconnectTimer->stop();
    m_connectTimeoutTimer->stop();

    if (m_socket.state() == QAbstractSocket::ConnectedState) {
        m_socket.disconnectFromHost();
    } else if (m_socket.state() != QAbstractSocket::UnconnectedState) {
        m_socket.abort();
    }

    m_statusLabel->setText(tr("未连接"));
    m_terminal->appendSystemMessage(tr("已停止 TCP 连接和自动重连。"));
    updateConnectionUi();
}

void TcpClientTool::scheduleReconnect()
{
    if (m_userRequestedDisconnect || !m_hasConnectionRequest
        || !m_autoReconnectCheck->isChecked() || m_reconnectTimer->isActive()
        || m_socket.state() != QAbstractSocket::UnconnectedState) {
        updateConnectionUi();
        return;
    }

    ++m_retryCount;
    const int delaySeconds = m_reconnectDelaySpin->value();
    m_statusLabel->setText(tr("%1 秒后进行第 %2 次重连")
                               .arg(delaySeconds)
                               .arg(m_retryCount));
    m_reconnectTimer->start(delaySeconds * 1000);
    updateConnectionUi();
}

void TcpClientTool::writeData(const QByteArray &payload)
{
    if (!isConnected()) {
        m_terminal->appendSystemMessage(tr("发送失败：TCP 尚未连接。"));
        return;
    }

    const qint64 queued = m_socket.write(payload);
    if (queued < 0) {
        m_terminal->appendSystemMessage(tr("发送失败：%1").arg(m_socket.errorString()));
    } else {
        if (queued > 0) {
            m_terminal->appendSent(payload.first(queued));
        }
        if (queued != payload.size()) {
            m_terminal->appendSystemMessage(
                tr("发送缓冲区仅接收了 %1/%2 字节。").arg(queued).arg(payload.size()));
        }
    }
}

void TcpClientTool::handleStateChanged(QAbstractSocket::SocketState state)
{
    switch (state) {
    case QAbstractSocket::HostLookupState:
        m_statusLabel->setText(tr("正在解析服务器地址…"));
        break;
    case QAbstractSocket::ConnectingState:
        m_statusLabel->setText(m_retryCount > 0
                                   ? tr("正在进行第 %1 次重连…").arg(m_retryCount)
                                   : tr("正在连接…"));
        break;
    case QAbstractSocket::ConnectedState:
        m_statusLabel->setText(tr("已连接 %1").arg(endpointText()));
        break;
    case QAbstractSocket::ClosingState:
        m_statusLabel->setText(tr("正在断开…"));
        break;
    case QAbstractSocket::UnconnectedState:
        if (m_userRequestedDisconnect || !m_hasConnectionRequest) {
            m_statusLabel->setText(tr("未连接"));
        } else if (!m_autoReconnectCheck->isChecked()) {
            m_statusLabel->setText(tr("连接已断开（自动重连关闭）"));
        } else {
            scheduleReconnect();
        }
        break;
    case QAbstractSocket::BoundState:
    case QAbstractSocket::ListeningState:
        break;
    }
    updateConnectionUi();
}

void TcpClientTool::handleSocketError(QAbstractSocket::SocketError error)
{
    Q_UNUSED(error)
    m_connectTimeoutTimer->stop();
    if (m_userRequestedDisconnect) {
        return;
    }

    const QString reason = m_socket.errorString();
    m_statusLabel->setText(tr("连接错误：%1").arg(reason));
    m_terminal->appendSystemMessage(tr("TCP 错误：%1").arg(reason));
    if (m_socket.state() == QAbstractSocket::UnconnectedState) {
        scheduleReconnect();
    }
}

void TcpClientTool::updateConnectionUi()
{
    const QAbstractSocket::SocketState state = m_socket.state();
    const bool busy = state != QAbstractSocket::UnconnectedState || m_reconnectTimer->isActive();
    const bool connected = state == QAbstractSocket::ConnectedState;

    m_hostEdit->setEnabled(!busy);
    m_portSpin->setEnabled(!busy);
    m_autoReconnectCheck->setEnabled(state == QAbstractSocket::UnconnectedState || connected);
    m_reconnectDelaySpin->setEnabled(m_autoReconnectCheck->isChecked() && !busy);
    m_connectButton->setText(busy ? tr("断开 / 取消") : tr("连接"));
    m_terminal->setSendEnabled(connected);
}

QString TcpClientTool::endpointText() const
{
    return QStringLiteral("%1:%2").arg(m_hostEdit->text().trimmed()).arg(m_portSpin->value());
}

} // namespace EngineerToolbox
