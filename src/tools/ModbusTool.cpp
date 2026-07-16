#include "tools/ModbusTool.h"

#include <QComboBox>
#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QModbusClient>
#include <QModbusDevice>
#include <QModbusReply>
#include <QModbusRtuSerialClient>
#include <QModbusTcpClient>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace EngineerToolbox {

ModbusTool::ModbusTool(QWidget *parent)
    : QWidget(parent)
    , m_transportCombo(new QComboBox(this))
    , m_connectionStack(new QStackedWidget(this))
    , m_hostEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_networkPortSpin(new QSpinBox(this))
    , m_serialPortCombo(new QComboBox(this))
    , m_baudCombo(new QComboBox(this))
    , m_parityCombo(new QComboBox(this))
    , m_timeoutSpin(new QSpinBox(this))
    , m_retriesSpin(new QSpinBox(this))
    , m_connectButton(new QPushButton(tr("连接"), this))
    , m_statusLabel(new QLabel(tr("未连接"), this))
    , m_serverAddressSpin(new QSpinBox(this))
    , m_registerTypeCombo(new QComboBox(this))
    , m_startAddressSpin(new QSpinBox(this))
    , m_countSpin(new QSpinBox(this))
    , m_writeValuesEdit(new QLineEdit(this))
    , m_readButton(new QPushButton(tr("读取"), this))
    , m_writeButton(new QPushButton(tr("写入"), this))
    , m_resultTable(new QTableWidget(this))
    , m_logView(new QPlainTextEdit(this))
{
    setObjectName(QStringLiteral("modbusTool"));
    m_transportCombo->setObjectName(QStringLiteral("modbusTransportCombo"));
    m_hostEdit->setObjectName(QStringLiteral("modbusHostEdit"));
    m_networkPortSpin->setObjectName(QStringLiteral("modbusNetworkPortSpin"));
    m_serialPortCombo->setObjectName(QStringLiteral("modbusSerialPortCombo"));
    m_connectButton->setObjectName(QStringLiteral("modbusConnectButton"));
    m_serverAddressSpin->setObjectName(QStringLiteral("modbusServerAddressSpin"));
    m_registerTypeCombo->setObjectName(QStringLiteral("modbusRegisterTypeCombo"));
    m_startAddressSpin->setObjectName(QStringLiteral("modbusStartAddressSpin"));
    m_countSpin->setObjectName(QStringLiteral("modbusCountSpin"));
    m_writeValuesEdit->setObjectName(QStringLiteral("modbusWriteValuesEdit"));
    m_readButton->setObjectName(QStringLiteral("modbusReadButton"));
    m_writeButton->setObjectName(QStringLiteral("modbusWriteButton"));
    m_resultTable->setObjectName(QStringLiteral("modbusResultTable"));
    m_connectButton->setProperty("primary", true);

    m_transportCombo->addItem(tr("Modbus TCP"), QStringLiteral("tcp"));
    m_transportCombo->addItem(tr("Modbus RTU"), QStringLiteral("rtu"));

    m_hostEdit->setClearButtonEnabled(true);
    m_networkPortSpin->setRange(1, 65535);
    m_networkPortSpin->setValue(502);
    auto *tcpPage = new QWidget(m_connectionStack);
    auto *tcpForm = new QFormLayout(tcpPage);
    tcpForm->setContentsMargins(0, 0, 0, 0);
    tcpForm->addRow(tr("服务器："), m_hostEdit);
    tcpForm->addRow(tr("端口："), m_networkPortSpin);
    m_connectionStack->addWidget(tcpPage);

    const QList<qint32> baudRates = {9600, 19200, 38400, 57600, 115200};
    for (const qint32 baudRate : baudRates) {
        m_baudCombo->addItem(QString::number(baudRate), baudRate);
    }
    m_baudCombo->setCurrentText(QStringLiteral("9600"));
    m_parityCombo->addItem(tr("无校验"), static_cast<int>(QSerialPort::NoParity));
    m_parityCombo->addItem(tr("偶校验"), static_cast<int>(QSerialPort::EvenParity));
    m_parityCombo->addItem(tr("奇校验"), static_cast<int>(QSerialPort::OddParity));
    auto *rtuPage = new QWidget(m_connectionStack);
    auto *rtuForm = new QFormLayout(rtuPage);
    rtuForm->setContentsMargins(0, 0, 0, 0);
    rtuForm->addRow(tr("串口："), m_serialPortCombo);
    rtuForm->addRow(tr("波特率："), m_baudCombo);
    rtuForm->addRow(tr("校验："), m_parityCombo);
    m_connectionStack->addWidget(rtuPage);
    refreshSerialPorts();

    m_timeoutSpin->setRange(100, 30000);
    m_timeoutSpin->setValue(1000);
    m_timeoutSpin->setSuffix(tr(" ms"));
    m_retriesSpin->setRange(0, 10);
    m_retriesSpin->setValue(2);

    auto *connectionForm = new QFormLayout;
    connectionForm->addRow(tr("传输方式："), m_transportCombo);
    connectionForm->addRow(m_connectionStack);
    connectionForm->addRow(tr("响应超时："), m_timeoutSpin);
    connectionForm->addRow(tr("重试次数："), m_retriesSpin);
    auto *connectionGroup = new QGroupBox(tr("连接设置"), this);
    connectionGroup->setLayout(connectionForm);

    auto *connectionBar = new QHBoxLayout;
    auto *refreshButton = new QPushButton(tr("刷新串口"), this);
    connectionBar->addWidget(m_connectButton);
    connectionBar->addWidget(refreshButton);
    connectionBar->addWidget(new QLabel(tr("状态："), this));
    connectionBar->addWidget(m_statusLabel, 1);

    m_serverAddressSpin->setRange(1, 247);
    m_serverAddressSpin->setValue(1);
    m_registerTypeCombo->addItem(tr("保持寄存器 (4x)"),
                                static_cast<int>(QModbusDataUnit::HoldingRegisters));
    m_registerTypeCombo->addItem(tr("输入寄存器 (3x)"),
                                static_cast<int>(QModbusDataUnit::InputRegisters));
    m_registerTypeCombo->addItem(tr("线圈 (0x)"),
                                static_cast<int>(QModbusDataUnit::Coils));
    m_registerTypeCombo->addItem(tr("离散输入 (1x)"),
                                static_cast<int>(QModbusDataUnit::DiscreteInputs));
    m_startAddressSpin->setRange(0, 65535);
    m_countSpin->setRange(1, 125);
    m_countSpin->setValue(1);
    m_writeValuesEdit->setPlaceholderText(tr("例如：10 20 30；线圈使用 0 或 1"));
    m_writeValuesEdit->setClearButtonEnabled(true);

    auto *operationForm = new QFormLayout;
    operationForm->addRow(tr("从站地址："), m_serverAddressSpin);
    operationForm->addRow(tr("数据区："), m_registerTypeCombo);
    operationForm->addRow(tr("起始地址："), m_startAddressSpin);
    operationForm->addRow(tr("读取数量："), m_countSpin);
    operationForm->addRow(tr("写入值："), m_writeValuesEdit);
    auto *operationGroup = new QGroupBox(tr("读写设置"), this);
    operationGroup->setLayout(operationForm);

    auto *operationButtons = new QHBoxLayout;
    operationButtons->addWidget(m_readButton);
    operationButtons->addWidget(m_writeButton);
    operationButtons->addStretch();

    m_resultTable->setColumnCount(3);
    m_resultTable->setHorizontalHeaderLabels({tr("地址"), tr("十进制"), tr("十六进制/状态")});
    m_resultTable->horizontalHeader()->setStretchLastSection(true);
    m_resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(1000);
    m_logView->setPlaceholderText(tr("Modbus 操作记录"));

    auto *topRow = new QHBoxLayout;
    topRow->addWidget(connectionGroup, 1);
    topRow->addWidget(operationGroup, 1);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 16, 18, 16);
    layout->addLayout(topRow);
    layout->addLayout(connectionBar);
    layout->addLayout(operationButtons);
    layout->addWidget(m_resultTable, 2);
    layout->addWidget(m_logView, 1);

    connect(m_transportCombo, &QComboBox::currentIndexChanged,
            m_connectionStack, &QStackedWidget::setCurrentIndex);
    connect(m_transportCombo, &QComboBox::currentIndexChanged, this, [this] {
        if (m_transportCombo->currentIndex() == 1) {
            refreshSerialPorts();
        }
    });
    connect(refreshButton, &QPushButton::clicked, this, &ModbusTool::refreshSerialPorts);
    connect(m_connectButton, &QPushButton::clicked, this, &ModbusTool::toggleConnection);
    connect(m_readButton, &QPushButton::clicked, this, &ModbusTool::readData);
    connect(m_writeButton, &QPushButton::clicked, this, &ModbusTool::writeData);
    connect(m_registerTypeCombo, &QComboBox::currentIndexChanged, this, [this] {
        const auto type = registerType();
        const bool bitType = type == QModbusDataUnit::Coils
                             || type == QModbusDataUnit::DiscreteInputs;
        m_countSpin->setMaximum(bitType ? 2000 : 125);
        updateConnectionUi();
    });

    updateConnectionUi();
}

ModbusTool::~ModbusTool()
{
    if (m_client) {
        m_client->disconnectDevice();
    }
}

bool ModbusTool::isConnected() const
{
    return m_client && m_client->state() == QModbusDevice::ConnectedState;
}

void ModbusTool::refreshSerialPorts()
{
    const QString previous = m_serialPortCombo->currentData().toString();
    m_serialPortCombo->clear();
    for (const QSerialPortInfo &port : QSerialPortInfo::availablePorts()) {
        const QString label = port.description().isEmpty()
                                  ? port.portName()
                                  : QStringLiteral("%1 — %2").arg(port.portName(), port.description());
        m_serialPortCombo->addItem(label, port.portName());
    }
    const int previousIndex = m_serialPortCombo->findData(previous);
    if (previousIndex >= 0) {
        m_serialPortCombo->setCurrentIndex(previousIndex);
    }
}

void ModbusTool::toggleConnection()
{
    if (m_client && m_client->state() != QModbusDevice::UnconnectedState) {
        m_client->disconnectDevice();
        return;
    }

    createClient();
    if (!m_client) {
        return;
    }
    if (!m_client->connectDevice()) {
        appendLog(tr("连接启动失败：%1").arg(m_client->errorString()));
        m_statusLabel->setText(tr("连接失败"));
    } else {
        m_statusLabel->setText(tr("正在连接…"));
    }
    updateConnectionUi();
}

void ModbusTool::createClient()
{
    if (m_client) {
        m_client->disconnectDevice();
        delete m_client;
        m_client = nullptr;
    }
    m_pendingRequests = 0;

    if (m_transportCombo->currentIndex() == 0) {
        const QString host = m_hostEdit->text().trimmed();
        if (host.isEmpty()) {
            m_statusLabel->setText(tr("请输入服务器地址"));
            return;
        }
        auto *client = new QModbusTcpClient(this);
        client->setConnectionParameter(QModbusDevice::NetworkAddressParameter, host);
        client->setConnectionParameter(QModbusDevice::NetworkPortParameter,
                                       m_networkPortSpin->value());
        m_client = client;
    } else {
        const QString portName = m_serialPortCombo->currentData().toString();
        if (portName.isEmpty()) {
            m_statusLabel->setText(tr("未找到可用串口"));
            return;
        }
        auto *client = new QModbusRtuSerialClient(this);
        client->setConnectionParameter(QModbusDevice::SerialPortNameParameter, portName);
        client->setConnectionParameter(QModbusDevice::SerialBaudRateParameter,
                                       m_baudCombo->currentData());
        client->setConnectionParameter(QModbusDevice::SerialDataBitsParameter,
                                       static_cast<int>(QSerialPort::Data8));
        client->setConnectionParameter(QModbusDevice::SerialParityParameter,
                                       m_parityCombo->currentData());
        client->setConnectionParameter(QModbusDevice::SerialStopBitsParameter,
                                       static_cast<int>(QSerialPort::OneStop));
        m_client = client;
    }

    m_client->setTimeout(m_timeoutSpin->value());
    m_client->setNumberOfRetries(m_retriesSpin->value());
    connect(m_client, &QModbusDevice::stateChanged, this, [this](QModbusDevice::State state) {
        switch (state) {
        case QModbusDevice::ConnectedState:
            m_statusLabel->setText(tr("已连接"));
            appendLog(tr("连接成功。"));
            break;
        case QModbusDevice::ConnectingState:
            m_statusLabel->setText(tr("正在连接…"));
            break;
        case QModbusDevice::ClosingState:
            m_statusLabel->setText(tr("正在断开…"));
            break;
        case QModbusDevice::UnconnectedState:
            m_statusLabel->setText(tr("未连接"));
            break;
        }
        updateConnectionUi();
    });
    connect(m_client, &QModbusDevice::errorOccurred, this, [this](QModbusDevice::Error error) {
        if (error != QModbusDevice::NoError) {
            appendLog(tr("设备错误：%1").arg(m_client->errorString()));
        }
    });
}

void ModbusTool::readData()
{
    if (!isConnected()) {
        appendLog(tr("读取失败：请先连接设备。"));
        return;
    }

    const int startAddress = m_startAddressSpin->value();
    const int count = m_countSpin->value();
    if (static_cast<quint32>(startAddress) + static_cast<quint32>(count) > 65536U) {
        appendLog(tr("读取范围越界：起始地址与数量不能超过 65536。"));
        return;
    }
    const QModbusDataUnit unit(registerType(), startAddress, static_cast<quint16>(count));
    QModbusReply *reply = m_client->sendReadRequest(unit, m_serverAddressSpin->value());
    if (!reply) {
        appendLog(tr("读取请求发送失败：%1").arg(m_client->errorString()));
        return;
    }
    appendLog(tr("读取 %1：从地址 %2 开始，共 %3 项。")
                  .arg(registerTypeName(registerType()))
                  .arg(m_startAddressSpin->value())
                  .arg(m_countSpin->value()));
    ++m_pendingRequests;
    updateConnectionUi();
    handleReply(reply, false);
}

void ModbusTool::writeData()
{
    if (!isConnected()) {
        appendLog(tr("写入失败：请先连接设备。"));
        return;
    }
    const auto type = registerType();
    if (type != QModbusDataUnit::Coils && type != QModbusDataUnit::HoldingRegisters) {
        appendLog(tr("当前数据区为只读，不能写入。"));
        return;
    }

    bool ok = false;
    QString error;
    const QList<quint16> values = parseWriteValues(&ok, &error);
    if (!ok) {
        appendLog(error);
        m_writeValuesEdit->setFocus();
        return;
    }

    const int maximumValues = type == QModbusDataUnit::Coils ? 1968 : 123;
    if (values.size() > maximumValues) {
        appendLog(tr("单次写入超过协议上限：当前 %1 项，上限 %2 项。")
                      .arg(values.size())
                      .arg(maximumValues));
        return;
    }
    if (static_cast<quint32>(m_startAddressSpin->value())
            + static_cast<quint32>(values.size()) > 65536U) {
        appendLog(tr("写入范围越界：起始地址与数量不能超过 65536。"));
        return;
    }

    QModbusDataUnit unit(type, m_startAddressSpin->value(),
                        static_cast<quint16>(values.size()));
    for (qsizetype index = 0; index < values.size(); ++index) {
        unit.setValue(index, values.at(index));
    }
    QModbusReply *reply = m_client->sendWriteRequest(unit, m_serverAddressSpin->value());
    if (!reply) {
        appendLog(tr("写入请求发送失败：%1").arg(m_client->errorString()));
        return;
    }
    appendLog(tr("写入 %1：地址 %2，共 %3 项。")
                  .arg(registerTypeName(type))
                  .arg(m_startAddressSpin->value())
                  .arg(values.size()));
    ++m_pendingRequests;
    updateConnectionUi();
    handleReply(reply, true);
}

void ModbusTool::handleReply(QModbusReply *reply, bool isWrite)
{
    const auto finish = [this, reply, isWrite] {
        m_pendingRequests = qMax(0, m_pendingRequests - 1);
        updateConnectionUi();
        if (reply->error() != QModbusDevice::NoError) {
            appendLog(tr("%1失败：%2").arg(isWrite ? tr("写入") : tr("读取"),
                                               reply->errorString()));
            reply->deleteLater();
            return;
        }

        if (isWrite) {
            appendLog(tr("写入成功。"));
        } else {
            const QModbusDataUnit result = reply->result();
            const int count = static_cast<int>(result.valueCount());
            m_resultTable->setRowCount(count);
            for (int row = 0; row < count; ++row) {
                const quint16 value = result.value(row);
                const int address = result.startAddress() + row;
                m_resultTable->setItem(row, 0, new QTableWidgetItem(QString::number(address)));
                m_resultTable->setItem(row, 1, new QTableWidgetItem(QString::number(value)));
                const bool isBit = result.registerType() == QModbusDataUnit::Coils
                                   || result.registerType() == QModbusDataUnit::DiscreteInputs;
                const QString display = isBit
                                            ? (value ? tr("ON") : tr("OFF"))
                                            : QStringLiteral("0x%1").arg(value, 4, 16, QLatin1Char('0')).toUpper();
                m_resultTable->setItem(row, 2, new QTableWidgetItem(display));
            }
            appendLog(tr("读取成功，返回 %1 项。").arg(count));
        }
        reply->deleteLater();
    };

    if (reply->isFinished()) {
        finish();
    } else {
        connect(reply, &QModbusReply::finished, this, finish);
    }
}

void ModbusTool::updateConnectionUi()
{
    const bool connected = isConnected();
    const bool busy = m_client && m_client->state() != QModbusDevice::UnconnectedState;
    m_transportCombo->setEnabled(!busy);
    m_connectionStack->setEnabled(!busy);
    m_timeoutSpin->setEnabled(!busy);
    m_retriesSpin->setEnabled(!busy);
    m_connectButton->setText(busy ? tr("断开") : tr("连接"));
    m_readButton->setEnabled(connected && m_pendingRequests == 0);
    const auto type = registerType();
    m_writeButton->setEnabled(connected && m_pendingRequests == 0
                              && (type == QModbusDataUnit::Coils
                                  || type == QModbusDataUnit::HoldingRegisters));
}

void ModbusTool::appendLog(const QString &message)
{
    m_logView->appendPlainText(QStringLiteral("[%1] %2")
                                   .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz")),
                                        message));
}

QModbusDataUnit::RegisterType ModbusTool::registerType() const
{
    return static_cast<QModbusDataUnit::RegisterType>(m_registerTypeCombo->currentData().toInt());
}

QString ModbusTool::registerTypeName(QModbusDataUnit::RegisterType type) const
{
    switch (type) {
    case QModbusDataUnit::Coils:
        return tr("线圈");
    case QModbusDataUnit::DiscreteInputs:
        return tr("离散输入");
    case QModbusDataUnit::InputRegisters:
        return tr("输入寄存器");
    case QModbusDataUnit::HoldingRegisters:
        return tr("保持寄存器");
    case QModbusDataUnit::Invalid:
        break;
    }
    return tr("未知数据区");
}

QList<quint16> ModbusTool::parseWriteValues(bool *ok, QString *error) const
{
    QList<quint16> values;
    const QString input = m_writeValuesEdit->text().trimmed();
    if (input.isEmpty()) {
        *ok = false;
        *error = tr("请输入至少一个写入值。");
        return values;
    }
    if (input.size() > 256 * 1024) {
        *ok = false;
        *error = tr("写入值文本过长，请减少单次写入数量。");
        return values;
    }

    const QStringList tokens = input.split(QRegularExpression(QStringLiteral("[\\s,;]+")),
                                           Qt::SkipEmptyParts);
    const bool coils = registerType() == QModbusDataUnit::Coils;
    for (const QString &token : tokens) {
        bool numberOk = false;
        const int base = token.startsWith(QStringLiteral("0x"), Qt::CaseInsensitive) ? 16 : 10;
        const QString numberText = base == 16 ? token.mid(2) : token;
        const uint value = numberText.toUInt(&numberOk, base);
        if (!numberOk || value > 65535 || (coils && value > 1)) {
            *ok = false;
            *error = coils
                         ? tr("线圈值只能为 0 或 1：%1").arg(token)
                         : tr("无效的 16 位数值：%1").arg(token);
            return {};
        }
        values.append(static_cast<quint16>(value));
    }
    *ok = true;
    error->clear();
    return values;
}

} // namespace EngineerToolbox
