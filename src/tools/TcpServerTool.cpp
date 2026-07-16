#include "tools/TcpServerTool.h"

#include "widgets/TerminalWidget.h"

#include <QAbstractSocket>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTcpSocket>
#include <QVariant>
#include <QVBoxLayout>

#include <utility>

namespace EngineerToolbox {
namespace {

constexpr int kMaximumClients = 64;
constexpr qint64 kClientReadBufferBytes = 512 * 1024;

qulonglong socketIdentity(const QTcpSocket *socket)
{
    return static_cast<qulonglong>(reinterpret_cast<quintptr>(socket));
}

} // namespace

TcpServerTool::TcpServerTool(QWidget *parent)
    : QWidget(parent)
    , m_server(this)
    , m_terminal(new TerminalWidget(this))
    , m_addressEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_portSpin(new QSpinBox(this))
    , m_listenButton(new QPushButton(tr("开始监听"), this))
    , m_clientCombo(new QComboBox(this))
    , m_statusLabel(new QLabel(tr("未监听"), this))
{
    setObjectName(QStringLiteral("tcpServerTool"));
    m_addressEdit->setObjectName(QStringLiteral("tcpServerAddressEdit"));
    m_portSpin->setObjectName(QStringLiteral("tcpServerPortSpin"));
    m_listenButton->setObjectName(QStringLiteral("tcpListenButton"));
    m_clientCombo->setObjectName(QStringLiteral("tcpServerClientCombo"));
    m_listenButton->setProperty("primary", true);

    m_addressEdit->setClearButtonEnabled(true);
    m_addressEdit->setPlaceholderText(tr("本地 IPv4/IPv6 地址"));
    m_portSpin->setRange(0, 65535);
    m_portSpin->setValue(9000);
    m_portSpin->setSpecialValueText(tr("自动分配"));
    rebuildClientCombo();

    auto *form = new QFormLayout;
    form->addRow(tr("监听地址："), m_addressEdit);
    form->addRow(tr("监听端口："), m_portSpin);
    form->addRow(tr("发送目标："), m_clientCombo);
    auto *settingsGroup = new QGroupBox(tr("TCP 服务端设置"), this);
    settingsGroup->setLayout(form);

    auto *statusBar = new QHBoxLayout;
    statusBar->addWidget(m_listenButton);
    statusBar->addWidget(new QLabel(tr("状态："), this));
    statusBar->addWidget(m_statusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(settingsGroup);
    layout->addLayout(statusBar);
    layout->addWidget(m_terminal, 1);

    connect(m_listenButton, &QPushButton::clicked, this, &TcpServerTool::toggleListening);
    connect(m_addressEdit, &QLineEdit::returnPressed, this, &TcpServerTool::toggleListening);
    connect(&m_server, &QTcpServer::newConnection, this, &TcpServerTool::acceptConnections);
    connect(&m_server, &QTcpServer::acceptError, this, [this](QAbstractSocket::SocketError) {
        m_terminal->appendSystemMessage(tr("接受连接失败：%1").arg(m_server.errorString()));
    });
    connect(m_terminal, &TerminalWidget::sendRequested, this, &TcpServerTool::sendData);
    connect(m_clientCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index >= 0) {
            m_targetSelectionLost = false;
        }
    });

    updateUi();
}

TcpServerTool::~TcpServerTool()
{
    stopListening();
}

TerminalWidget *TcpServerTool::terminalWidget() const
{
    return m_terminal;
}

bool TcpServerTool::isListening() const
{
    return m_server.isListening();
}

quint16 TcpServerTool::serverPort() const
{
    return m_server.serverPort();
}

int TcpServerTool::clientCount() const
{
    return m_clients.size();
}

bool TcpServerTool::startListening(quint16 port, const QHostAddress &address)
{
    if (m_server.isListening()) {
        return true;
    }
    if (!m_server.listen(address, port)) {
        m_statusLabel->setText(tr("监听失败：%1").arg(m_server.errorString()));
        m_terminal->appendSystemMessage(m_statusLabel->text());
        updateUi();
        return false;
    }

    m_addressEdit->setText(m_server.serverAddress().toString());
    m_portSpin->setValue(m_server.serverPort());
    m_terminal->appendSystemMessage(
        tr("正在监听 %1:%2。").arg(m_server.serverAddress().toString()).arg(m_server.serverPort()));
    updateUi();
    return true;
}

void TcpServerTool::stopListening()
{
    if (m_server.isListening()) {
        m_server.close();
    }
    const QList<QTcpSocket *> clients = m_clients;
    m_clients.clear();
    for (QTcpSocket *client : clients) {
        client->disconnect(this);
        client->abort();
        client->deleteLater();
    }
    rebuildClientCombo();
    updateUi();
}

void TcpServerTool::toggleListening()
{
    if (m_server.isListening()) {
        m_terminal->appendSystemMessage(tr("TCP 服务端已停止，现有客户端已断开。"));
        stopListening();
        return;
    }

    QHostAddress address;
    const QString addressText = m_addressEdit->text().trimmed();
    if (!address.setAddress(addressText)) {
        m_statusLabel->setText(tr("监听地址无效"));
        m_addressEdit->setFocus();
        return;
    }
    (void)startListening(static_cast<quint16>(m_portSpin->value()), address);
}

void TcpServerTool::acceptConnections()
{
    while (m_server.hasPendingConnections()) {
        QTcpSocket *client = m_server.nextPendingConnection();
        if (!client) {
            continue;
        }
        if (m_clients.size() >= kMaximumClients) {
            m_terminal->appendSystemMessage(
                tr("已达到 %1 个客户端的安全上限，拒绝新连接。").arg(kMaximumClients));
            client->disconnectFromHost();
            client->deleteLater();
            continue;
        }
        client->setReadBufferSize(kClientReadBufferBytes);
        m_clients.append(client);
        const QString endpoint = endpointText(client);
        m_terminal->appendSystemMessage(tr("客户端 %1 已连接。").arg(endpoint));
        connect(client, &QTcpSocket::readyRead, this, [this, client] {
            const QByteArray payload = client->readAll();
            m_terminal->appendSystemMessage(tr("收到 %1 的 %2 字节：")
                                                .arg(endpointText(client))
                                                .arg(payload.size()));
            m_terminal->appendReceived(payload);
        });
        connect(client, &QTcpSocket::disconnected, this, [this, client] {
            m_terminal->appendSystemMessage(tr("客户端 %1 已断开。").arg(endpointText(client)));
            removeClient(client);
        });
        connect(client, &QTcpSocket::errorOccurred, this,
                [this, client](QAbstractSocket::SocketError error) {
                    Q_UNUSED(error)
                    m_terminal->appendSystemMessage(
                        tr("客户端 %1 错误：%2").arg(endpointText(client), client->errorString()));
                });
    }
    rebuildClientCombo();
    updateUi();
}

void TcpServerTool::removeClient(QTcpSocket *client)
{
    m_clients.removeAll(client);
    client->deleteLater();
    rebuildClientCombo();
    updateUi();
}

void TcpServerTool::rebuildClientCombo()
{
    const int previousIndex = m_clientCombo->currentIndex();
    const bool hadSpecificSelection = previousIndex > 0;
    const bool preserveLostSelection = previousIndex < 0 && m_targetSelectionLost;
    const qulonglong previousIdentity = hadSpecificSelection
        ? m_clientCombo->currentData().toULongLong()
        : 0;
    m_clientCombo->clear();
    m_clientCombo->addItem(tr("全部客户端"));
    int restoredIndex = -1;
    for (QTcpSocket *client : std::as_const(m_clients)) {
        const qulonglong identity = socketIdentity(client);
        m_clientCombo->addItem(endpointText(client), QVariant::fromValue(identity));
        if (hadSpecificSelection && identity == previousIdentity) {
            restoredIndex = m_clientCombo->count() - 1;
        }
    }
    if (restoredIndex >= 0) {
        m_clientCombo->setCurrentIndex(restoredIndex);
    } else if (hadSpecificSelection) {
        // Never silently turn a disconnected unicast target into a broadcast.
        m_clientCombo->setCurrentIndex(-1);
        m_clientCombo->setPlaceholderText(tr("原目标已断开，请重新选择"));
        m_targetSelectionLost = true;
    } else if (preserveLostSelection) {
        m_clientCombo->setCurrentIndex(-1);
        m_clientCombo->setPlaceholderText(tr("原目标已断开，请重新选择"));
        m_targetSelectionLost = true;
    } else {
        m_clientCombo->setCurrentIndex(0);
    }
}

void TcpServerTool::sendData(const QByteArray &payload)
{
    QList<QTcpSocket *> targets;
    if (m_clientCombo->currentIndex() == 0) {
        targets = m_clients;
    } else if (m_clientCombo->currentIndex() > 0) {
        const qulonglong selectedIdentity = m_clientCombo->currentData().toULongLong();
        for (QTcpSocket *client : std::as_const(m_clients)) {
            if (socketIdentity(client) == selectedIdentity) {
                targets.append(client);
                break;
            }
        }
    }

    int sentClients = 0;
    for (QTcpSocket *client : std::as_const(targets)) {
        if (client->state() != QAbstractSocket::ConnectedState) {
            continue;
        }
        const qint64 queued = client->write(payload);
        if (queued == payload.size()) {
            ++sentClients;
        } else if (queued < 0) {
            m_terminal->appendSystemMessage(
                tr("向 %1 发送失败：%2").arg(endpointText(client), client->errorString()));
        } else {
            m_terminal->appendSystemMessage(
                tr("向 %1 仅排队 %2/%3 字节。")
                    .arg(endpointText(client)).arg(queued).arg(payload.size()));
        }
    }
    if (sentClients == 0) {
        m_terminal->appendSystemMessage(tr("发送失败：没有可用的客户端连接。"));
    } else {
        m_terminal->appendSent(payload);
        m_terminal->appendSystemMessage(tr("已发送给 %1 个客户端。").arg(sentClients));
    }
}

void TcpServerTool::updateUi()
{
    const bool listening = m_server.isListening();
    m_addressEdit->setEnabled(!listening);
    m_portSpin->setEnabled(!listening);
    m_listenButton->setText(listening ? tr("停止监听") : tr("开始监听"));
    m_clientCombo->setEnabled(!m_clients.isEmpty());
    m_terminal->setSendEnabled(listening && !m_clients.isEmpty());
    m_statusLabel->setText(listening
                               ? tr("监听 %1:%2，客户端 %3 个")
                                     .arg(m_server.serverAddress().toString())
                                     .arg(m_server.serverPort())
                                     .arg(m_clients.size())
                               : tr("未监听"));
}

QString TcpServerTool::endpointText(const QTcpSocket *client) const
{
    if (!client) {
        return tr("未知客户端");
    }
    return QStringLiteral("%1:%2").arg(client->peerAddress().toString()).arg(client->peerPort());
}

} // namespace EngineerToolbox
