#pragma once

#include <QAbstractSocket>
#include <QTcpSocket>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTimer;

namespace EngineerToolbox {

class TerminalWidget;

class TcpClientTool final : public QWidget
{
    Q_OBJECT

public:
    explicit TcpClientTool(QWidget *parent = nullptr);
    ~TcpClientTool() override;

    TerminalWidget *terminalWidget() const;
    bool isConnected() const;

private:
    void toggleConnection();
    void startConnection(bool resetRetryCount);
    void disconnectByUser();
    void scheduleReconnect();
    void writeData(const QByteArray &payload);
    void handleStateChanged(QAbstractSocket::SocketState state);
    void handleSocketError(QAbstractSocket::SocketError error);
    void updateConnectionUi();
    QString endpointText() const;

    QTcpSocket m_socket;
    TerminalWidget *m_terminal = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QCheckBox *m_autoReconnectCheck = nullptr;
    QSpinBox *m_reconnectDelaySpin = nullptr;
    QPushButton *m_connectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_reconnectTimer = nullptr;
    QTimer *m_connectTimeoutTimer = nullptr;
    bool m_userRequestedDisconnect = true;
    bool m_hasConnectionRequest = false;
    int m_retryCount = 0;
};

} // namespace EngineerToolbox
