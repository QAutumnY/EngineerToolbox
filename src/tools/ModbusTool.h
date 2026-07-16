#pragma once

#include <QModbusDataUnit>
#include <QList>
#include <QWidget>

class QLabel;
class QComboBox;
class QLineEdit;
class QModbusClient;
class QModbusReply;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;

namespace EngineerToolbox {

class ModbusTool final : public QWidget
{
    Q_OBJECT

public:
    explicit ModbusTool(QWidget *parent = nullptr);
    ~ModbusTool() override;

    [[nodiscard]] bool isConnected() const;

private:
    void refreshSerialPorts();
    void toggleConnection();
    void createClient();
    void readData();
    void writeData();
    void handleReply(QModbusReply *reply, bool isWrite);
    void updateConnectionUi();
    void appendLog(const QString &message);
    [[nodiscard]] QModbusDataUnit::RegisterType registerType() const;
    [[nodiscard]] QString registerTypeName(QModbusDataUnit::RegisterType type) const;
    [[nodiscard]] QList<quint16> parseWriteValues(bool *ok, QString *error) const;

    QModbusClient *m_client = nullptr;
    QComboBox *m_transportCombo = nullptr;
    QStackedWidget *m_connectionStack = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_networkPortSpin = nullptr;
    QComboBox *m_serialPortCombo = nullptr;
    QComboBox *m_baudCombo = nullptr;
    QComboBox *m_parityCombo = nullptr;
    QSpinBox *m_timeoutSpin = nullptr;
    QSpinBox *m_retriesSpin = nullptr;
    QPushButton *m_connectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QSpinBox *m_serverAddressSpin = nullptr;
    QComboBox *m_registerTypeCombo = nullptr;
    QSpinBox *m_startAddressSpin = nullptr;
    QSpinBox *m_countSpin = nullptr;
    QLineEdit *m_writeValuesEdit = nullptr;
    QPushButton *m_readButton = nullptr;
    QPushButton *m_writeButton = nullptr;
    QTableWidget *m_resultTable = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    int m_pendingRequests = 0;
};

} // namespace EngineerToolbox
