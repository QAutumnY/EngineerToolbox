#pragma once

#include <QHostAddress>
#include <QList>
#include <QTcpServer>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTcpSocket;

namespace EngineerToolbox {

class TerminalWidget;

class TcpServerTool final : public QWidget
{
    Q_OBJECT

public:
    explicit TcpServerTool(QWidget *parent = nullptr);
    ~TcpServerTool() override;

    [[nodiscard]] TerminalWidget *terminalWidget() const;
    [[nodiscard]] bool isListening() const;
    [[nodiscard]] quint16 serverPort() const;
    [[nodiscard]] int clientCount() const;
    bool startListening(quint16 port, const QHostAddress &address = QHostAddress::Any);
    void stopListening();

private:
    void toggleListening();
    void acceptConnections();
    void removeClient(QTcpSocket *client);
    void rebuildClientCombo();
    void sendData(const QByteArray &payload);
    void updateUi();
    [[nodiscard]] QString endpointText(const QTcpSocket *client) const;

    QTcpServer m_server;
    QList<QTcpSocket *> m_clients;
    TerminalWidget *m_terminal = nullptr;
    QLineEdit *m_addressEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QPushButton *m_listenButton = nullptr;
    QComboBox *m_clientCombo = nullptr;
    QLabel *m_statusLabel = nullptr;
    bool m_targetSelectionLost = false;
};

} // namespace EngineerToolbox
