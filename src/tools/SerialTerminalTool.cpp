#include "SerialTerminalTool.h"

#include "widgets/TerminalWidget.h"

#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QPushButton>
#include <QSerialPortInfo>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

namespace EngineerToolbox {

SerialTerminalTool::SerialTerminalTool(QWidget *parent)
    : QWidget(parent)
    , m_serialPort(this)
    , m_terminal(new TerminalWidget(this))
    , m_portCombo(new QComboBox(this))
    , m_baudCombo(new QComboBox(this))
    , m_dataBitsCombo(new QComboBox(this))
    , m_parityCombo(new QComboBox(this))
    , m_stopBitsCombo(new QComboBox(this))
    , m_flowControlCombo(new QComboBox(this))
    , m_refreshButton(new QPushButton(tr("刷新"), this))
    , m_connectButton(new QPushButton(tr("打开串口"), this))
    , m_statusLabel(new QLabel(tr("未连接"), this))
    , m_portScanTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("serialTerminalTool"));

    m_portCombo->setObjectName(QStringLiteral("serialPortCombo"));
    m_baudCombo->setObjectName(QStringLiteral("serialBaudCombo"));
    m_connectButton->setObjectName(QStringLiteral("serialConnectButton"));
    m_connectButton->setProperty("primary", true);
    m_statusLabel->setObjectName(QStringLiteral("serialStatusLabel"));

    for (const int baud : {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200,
                           230400, 460800, 921600}) {
        m_baudCombo->addItem(QString::number(baud), baud);
    }
    m_baudCombo->setCurrentText(QStringLiteral("115200"));
    m_baudCombo->setEditable(true);
    m_baudCombo->setInsertPolicy(QComboBox::NoInsert);
    m_baudCombo->setValidator(new QIntValidator(1, 4000000, m_baudCombo));

    m_dataBitsCombo->addItem(QStringLiteral("5"), static_cast<int>(QSerialPort::Data5));
    m_dataBitsCombo->addItem(QStringLiteral("6"), static_cast<int>(QSerialPort::Data6));
    m_dataBitsCombo->addItem(QStringLiteral("7"), static_cast<int>(QSerialPort::Data7));
    m_dataBitsCombo->addItem(QStringLiteral("8"), static_cast<int>(QSerialPort::Data8));
    m_dataBitsCombo->setCurrentIndex(3);

    m_parityCombo->addItem(tr("无校验"), static_cast<int>(QSerialPort::NoParity));
    m_parityCombo->addItem(tr("奇校验"), static_cast<int>(QSerialPort::OddParity));
    m_parityCombo->addItem(tr("偶校验"), static_cast<int>(QSerialPort::EvenParity));
    m_parityCombo->addItem(tr("标记校验"), static_cast<int>(QSerialPort::MarkParity));
    m_parityCombo->addItem(tr("空格校验"), static_cast<int>(QSerialPort::SpaceParity));

    m_stopBitsCombo->addItem(tr("1 位"), static_cast<int>(QSerialPort::OneStop));
    m_stopBitsCombo->addItem(tr("1.5 位"), static_cast<int>(QSerialPort::OneAndHalfStop));
    m_stopBitsCombo->addItem(tr("2 位"), static_cast<int>(QSerialPort::TwoStop));

    m_flowControlCombo->addItem(tr("无流控"), static_cast<int>(QSerialPort::NoFlowControl));
    m_flowControlCombo->addItem(tr("硬件流控"), static_cast<int>(QSerialPort::HardwareControl));
    m_flowControlCombo->addItem(tr("软件流控"), static_cast<int>(QSerialPort::SoftwareControl));

    auto *portRow = new QHBoxLayout;
    portRow->setContentsMargins(0, 0, 0, 0);
    portRow->addWidget(m_portCombo, 1);
    portRow->addWidget(m_refreshButton);

    auto *portRowWidget = new QWidget(this);
    portRowWidget->setLayout(portRow);

    auto *form = new QFormLayout;
    form->addRow(tr("串口："), portRowWidget);
    form->addRow(tr("波特率："), m_baudCombo);
    form->addRow(tr("数据位："), m_dataBitsCombo);
    form->addRow(tr("校验位："), m_parityCombo);
    form->addRow(tr("停止位："), m_stopBitsCombo);
    form->addRow(tr("流控制："), m_flowControlCombo);

    auto *settingsGroup = new QGroupBox(tr("串口设置"), this);
    settingsGroup->setLayout(form);

    auto *connectionBar = new QHBoxLayout;
    connectionBar->addWidget(m_connectButton);
    connectionBar->addWidget(new QLabel(tr("状态："), this));
    connectionBar->addWidget(m_statusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(settingsGroup);
    layout->addLayout(connectionBar);
    layout->addWidget(m_terminal, 1);

    connect(m_refreshButton, &QPushButton::clicked, this, &SerialTerminalTool::refreshPorts);
    connect(m_connectButton, &QPushButton::clicked, this, &SerialTerminalTool::toggleConnection);
    connect(m_terminal, &TerminalWidget::sendRequested, this, &SerialTerminalTool::writeData);
    connect(&m_serialPort, &QSerialPort::readyRead, this, [this] {
        m_terminal->appendReceived(m_serialPort.readAll());
    });
    connect(&m_serialPort, &QSerialPort::errorOccurred,
            this, &SerialTerminalTool::handleSerialError);

    m_portScanTimer->setInterval(1500);
    connect(m_portScanTimer, &QTimer::timeout, this, &SerialTerminalTool::refreshPorts);
    m_portScanTimer->start();

    refreshPorts();
    updateConnectionUi();
}

SerialTerminalTool::~SerialTerminalTool()
{
    if (m_serialPort.isOpen()) {
        m_serialPort.close();
    }
}

TerminalWidget *SerialTerminalTool::terminalWidget() const
{
    return m_terminal;
}

bool SerialTerminalTool::isOpen() const
{
    return m_serialPort.isOpen();
}

void SerialTerminalTool::refreshPorts()
{
    const QString previousPort = m_serialPort.isOpen() ? m_serialPort.portName()
                                                       : selectedPortName();
    const QList<QSerialPortInfo> ports = QSerialPortInfo::availablePorts();
    bool connectedPortPresent = !m_serialPort.isOpen();

    const QSignalBlocker blocker(m_portCombo);
    m_portCombo->clear();

    for (const QSerialPortInfo &info : ports) {
        QString label = info.portName();
        if (!info.description().trimmed().isEmpty()) {
            label += QStringLiteral(" — ") + info.description().trimmed();
        }
        m_portCombo->addItem(label, info.portName());
        if (info.portName().compare(previousPort, Qt::CaseInsensitive) == 0) {
            m_portCombo->setCurrentIndex(m_portCombo->count() - 1);
        }
        if (m_serialPort.isOpen()
            && info.portName().compare(m_serialPort.portName(), Qt::CaseInsensitive) == 0) {
            connectedPortPresent = true;
        }
    }

    if (m_portCombo->count() == 0) {
        m_portCombo->addItem(tr("未发现可用串口"), QString());
    } else if (m_portCombo->currentIndex() < 0) {
        m_portCombo->setCurrentIndex(0);
    }

    if (m_serialPort.isOpen() && !connectedPortPresent) {
        ++m_missingPortScans;
        if (m_missingPortScans >= 2) {
            closePort(tr("串口 %1 已被拔出，连接已安全关闭。").arg(m_serialPort.portName()));
        }
    } else {
        m_missingPortScans = 0;
    }

    updateConnectionUi();
}

void SerialTerminalTool::toggleConnection()
{
    if (m_serialPort.isOpen()) {
        closePort(tr("串口已关闭。"));
    } else {
        openPort();
    }
}

void SerialTerminalTool::openPort()
{
    const QString portName = selectedPortName();
    bool baudOk = false;
    const int baudRate = m_baudCombo->currentText().toInt(&baudOk);
    if (portName.isEmpty()) {
        m_terminal->appendSystemMessage(tr("没有可打开的串口，请连接设备后刷新。"));
        return;
    }
    if (!baudOk || baudRate <= 0) {
        m_terminal->appendSystemMessage(tr("波特率无效，请输入正整数。"));
        return;
    }

    m_serialPort.setPortName(portName);
    m_serialPort.setBaudRate(baudRate);
    m_serialPort.setDataBits(static_cast<QSerialPort::DataBits>(m_dataBitsCombo->currentData().toInt()));
    m_serialPort.setParity(static_cast<QSerialPort::Parity>(m_parityCombo->currentData().toInt()));
    m_serialPort.setStopBits(static_cast<QSerialPort::StopBits>(m_stopBitsCombo->currentData().toInt()));
    m_serialPort.setFlowControl(
        static_cast<QSerialPort::FlowControl>(m_flowControlCombo->currentData().toInt()));

    if (!m_serialPort.open(QIODevice::ReadWrite)) {
        m_statusLabel->setText(tr("打开失败：%1").arg(m_serialPort.errorString()));
        m_terminal->appendSystemMessage(
            tr("无法打开串口 %1：%2").arg(portName, m_serialPort.errorString()));
        updateConnectionUi();
        return;
    }

    m_missingPortScans = 0;
    m_terminal->appendSystemMessage(
        tr("已打开 %1，%2 波特。 ").arg(portName).arg(baudRate));
    updateConnectionUi();
}

void SerialTerminalTool::closePort(const QString &message)
{
    const QString portName = m_serialPort.portName();
    if (m_serialPort.isOpen()) {
        m_serialPort.close();
    }
    m_missingPortScans = 0;
    if (!message.isEmpty()) {
        m_terminal->appendSystemMessage(message);
    } else if (!portName.isEmpty()) {
        m_terminal->appendSystemMessage(tr("串口 %1 已关闭。").arg(portName));
    }
    updateConnectionUi();
}

void SerialTerminalTool::writeData(const QByteArray &payload)
{
    if (!m_serialPort.isOpen()) {
        m_terminal->appendSystemMessage(tr("发送失败：串口未打开。"));
        return;
    }

    const qint64 queued = m_serialPort.write(payload);
    if (queued < 0) {
        m_terminal->appendSystemMessage(tr("发送失败：%1").arg(m_serialPort.errorString()));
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

void SerialTerminalTool::handleSerialError(QSerialPort::SerialPortError error)
{
    if (error == QSerialPort::NoError || !m_serialPort.isOpen()) {
        return;
    }

    const QString reason = m_serialPort.errorString();
    switch (error) {
    case QSerialPort::DeviceNotFoundError:
    case QSerialPort::PermissionError:
    case QSerialPort::ResourceError:
    case QSerialPort::ReadError:
        closePort(tr("串口连接异常，已安全关闭：%1").arg(reason));
        break;
    case QSerialPort::WriteError:
        m_terminal->appendSystemMessage(tr("串口写入错误：%1").arg(reason));
        break;
    default:
        m_statusLabel->setText(tr("串口错误：%1").arg(reason));
        break;
    }
}

void SerialTerminalTool::updateConnectionUi()
{
    const bool connected = m_serialPort.isOpen();
    m_portCombo->setEnabled(!connected);
    m_baudCombo->setEnabled(!connected);
    m_dataBitsCombo->setEnabled(!connected);
    m_parityCombo->setEnabled(!connected);
    m_stopBitsCombo->setEnabled(!connected);
    m_flowControlCombo->setEnabled(!connected);
    m_refreshButton->setEnabled(!connected);
    m_connectButton->setText(connected ? tr("关闭串口") : tr("打开串口"));
    m_connectButton->setEnabled(connected || !selectedPortName().isEmpty());
    m_terminal->setSendEnabled(connected);

    if (connected) {
        m_statusLabel->setText(tr("已连接 %1 @ %2")
                                   .arg(m_serialPort.portName())
                                   .arg(m_serialPort.baudRate()));
    } else if (!m_statusLabel->text().startsWith(tr("打开失败"))) {
        m_statusLabel->setText(tr("未连接"));
    }
}

QString SerialTerminalTool::selectedPortName() const
{
    return m_portCombo->currentData().toString();
}

} // namespace EngineerToolbox
