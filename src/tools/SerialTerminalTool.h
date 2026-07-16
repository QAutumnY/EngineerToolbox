#pragma once

#include <QSerialPort>
#include <QWidget>

class QComboBox;
class QLabel;
class QPushButton;
class QTimer;

namespace EngineerToolbox {

class TerminalWidget;

class SerialTerminalTool final : public QWidget
{
    Q_OBJECT

public:
    explicit SerialTerminalTool(QWidget *parent = nullptr);
    ~SerialTerminalTool() override;

    TerminalWidget *terminalWidget() const;
    bool isOpen() const;

private:
    void refreshPorts();
    void toggleConnection();
    void openPort();
    void closePort(const QString &message = {});
    void writeData(const QByteArray &payload);
    void handleSerialError(QSerialPort::SerialPortError error);
    void updateConnectionUi();
    QString selectedPortName() const;

    QSerialPort m_serialPort;
    TerminalWidget *m_terminal = nullptr;
    QComboBox *m_portCombo = nullptr;
    QComboBox *m_baudCombo = nullptr;
    QComboBox *m_dataBitsCombo = nullptr;
    QComboBox *m_parityCombo = nullptr;
    QComboBox *m_stopBitsCombo = nullptr;
    QComboBox *m_flowControlCombo = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QPushButton *m_connectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_portScanTimer = nullptr;
    int m_missingPortScans = 0;
};

} // namespace EngineerToolbox
