#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTcpSocket;
class QTimer;

namespace EngineerToolbox {

class MqttClientTool final : public QWidget
{
    Q_OBJECT

public:
    explicit MqttClientTool(QWidget *parent = nullptr);
    ~MqttClientTool() override;

private:
    enum class State {
        Disconnected,
        TcpConnecting,
        AwaitingConnack,
        Connected,
        Disconnecting
    };

    void toggleConnection();
    void connectToBroker();
    void disconnectFromBroker();
    void handleTcpConnected();
    void handleTcpDisconnected();
    void handleReadyRead();
    void processPacket(quint8 fixedHeader, const QByteArray &body);
    void handleConnack(const QByteArray &body);
    void handleSuback(const QByteArray &body);
    void handlePublish(quint8 fixedHeader, const QByteArray &body);
    void subscribe();
    void publish();
    void checkKeepAlive();
    void protocolError(const QString &message);
    void appendLog(const QString &message);
    void updateUi();

    [[nodiscard]] bool sendConnectPacket();
    [[nodiscard]] bool writePacket(const QByteArray &packet);
    [[nodiscard]] quint16 nextPacketIdentifier();
    [[nodiscard]] static QByteArray makePacket(quint8 fixedHeader, const QByteArray &body);
    [[nodiscard]] static bool appendUtf8String(QByteArray &target, const QString &value);
    [[nodiscard]] static bool isValidUtf8Field(const QString &value, bool requireNonEmpty);
    [[nodiscard]] static bool isValidTopicFilter(const QString &topic);
    [[nodiscard]] static bool isValidPublishTopic(const QString &topic);

    QTcpSocket *m_socket = nullptr;
    QTimer *m_connectionTimeout = nullptr;
    QTimer *m_keepAliveTimer = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_portSpin = nullptr;
    QLineEdit *m_clientIdEdit = nullptr;
    QLineEdit *m_userEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QSpinBox *m_keepAliveSpin = nullptr;
    QPushButton *m_connectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLineEdit *m_subscribeTopicEdit = nullptr;
    QPushButton *m_subscribeButton = nullptr;
    QLineEdit *m_publishTopicEdit = nullptr;
    QPlainTextEdit *m_publishPayloadEdit = nullptr;
    QPushButton *m_publishButton = nullptr;
    QPlainTextEdit *m_log = nullptr;

    State m_state = State::Disconnected;
    QByteArray m_receiveBuffer;
    QHash<quint16, QString> m_pendingSubscriptions;
    quint16 m_lastPacketIdentifier = 0;
    QElapsedTimer m_lastSend;
    QElapsedTimer m_pingSent;
    bool m_pingOutstanding = false;
    bool m_userRequestedDisconnect = false;
};

} // namespace EngineerToolbox
