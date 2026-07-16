#pragma once

#include <QHostAddress>
#include <QUdpSocket>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace EngineerToolbox {

class TerminalWidget;

class UdpTool final : public QWidget
{
    Q_OBJECT

public:
    explicit UdpTool(QWidget *parent = nullptr);
    ~UdpTool() override;

    TerminalWidget *terminalWidget() const;
    bool isBound() const;

    bool bindLocal(quint16 localPort,
                   const QHostAddress &localAddress = QHostAddress(QHostAddress::AnyIPv4),
                   bool shareAddress = false);
    void unbindLocal();

    bool setTargetEndpoint(const QString &address, quint16 port);
    QHostAddress targetAddress() const;
    quint16 targetPort() const;
    quint16 localPort() const;

signals:
    void boundChanged(bool bound);

private:
    void toggleBinding();
    void sendDatagram(const QByteArray &payload);
    void readPendingDatagrams();
    void updateUiState();
    void handleSocketError(QAbstractSocket::SocketError error);
    bool parseAddress(const QString &text, QHostAddress *address) const;

    QUdpSocket m_socket;
    TerminalWidget *m_terminal = nullptr;
    QLineEdit *m_localAddressEdit = nullptr;
    QSpinBox *m_localPortSpin = nullptr;
    QCheckBox *m_shareAddressCheck = nullptr;
    QPushButton *m_bindButton = nullptr;
    QLabel *m_bindStatusLabel = nullptr;
    QLineEdit *m_targetAddressEdit = nullptr;
    QSpinBox *m_targetPortSpin = nullptr;
};

} // namespace EngineerToolbox
