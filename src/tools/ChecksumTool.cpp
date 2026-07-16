#include "tools/ChecksumTool.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace EngineerToolbox {

namespace {

QString descriptionFor(Checksum::Algorithm algorithm)
{
    switch (algorithm) {
    case Checksum::Algorithm::ModbusCrc16:
        return QStringLiteral("多用于 Modbus RTU；结果为 16 位，报文发送时通常低字节在前。");
    case Checksum::Algorithm::Crc16Ccitt:
        return QStringLiteral("CRC-16/CCITT-FALSE：多项式 0x1021，初值 0xFFFF。");
    case Checksum::Algorithm::Crc32:
        return QStringLiteral("标准 CRC-32/ISO-HDLC，与 ZIP、Ethernet 常用 CRC-32 参数一致。");
    case Checksum::Algorithm::Xor8:
        return QStringLiteral("将所有字节逐一异或，保留 8 位结果。");
    case Checksum::Algorithm::Sum8:
        return QStringLiteral("将所有字节相加并对 256 取模，保留低 8 位。");
    }
    return {};
}

} // namespace

ChecksumTool::ChecksumTool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("checksumTool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *optionsLayout = new QHBoxLayout;
    optionsLayout->setSpacing(10);
    optionsLayout->addWidget(new QLabel(QStringLiteral("输入格式"), this));
    m_inputFormat = new QComboBox(this);
    const DataCodec::Format formats[] = {
        DataCodec::Format::Hex,
        DataCodec::Format::Utf8,
        DataCodec::Format::DecimalBytes,
    };
    for (const DataCodec::Format format : formats) {
        m_inputFormat->addItem(DataCodec::formatName(format), static_cast<int>(format));
    }
    optionsLayout->addWidget(m_inputFormat, 1);

    optionsLayout->addSpacing(12);
    optionsLayout->addWidget(new QLabel(QStringLiteral("校验算法"), this));
    m_algorithm = new QComboBox(this);
    const Checksum::Algorithm algorithms[] = {
        Checksum::Algorithm::ModbusCrc16,
        Checksum::Algorithm::Crc16Ccitt,
        Checksum::Algorithm::Crc32,
        Checksum::Algorithm::Xor8,
        Checksum::Algorithm::Sum8,
    };
    for (const Checksum::Algorithm item : algorithms) {
        m_algorithm->addItem(Checksum::algorithmName(item), static_cast<int>(item));
    }
    optionsLayout->addWidget(m_algorithm, 1);
    rootLayout->addLayout(optionsLayout);

    m_algorithmDescription = new QLabel(this);
    m_algorithmDescription->setWordWrap(true);
    rootLayout->addWidget(m_algorithmDescription);
    updateAlgorithmDescription();

    auto *inputGroup = new QGroupBox(QStringLiteral("待校验数据"), this);
    auto *inputLayout = new QVBoxLayout(inputGroup);
    m_input = new QPlainTextEdit(inputGroup);
    m_input->setObjectName(QStringLiteral("checksumInput"));
    m_input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_input->setPlaceholderText(QStringLiteral("例如：01 03 00 10 00 02"));
    inputLayout->addWidget(m_input);
    rootLayout->addWidget(inputGroup, 1);

    auto *resultGroup = new QGroupBox(QStringLiteral("校验结果"), this);
    auto *resultLayout = new QHBoxLayout(resultGroup);
    m_result = new QLineEdit(resultGroup);
    m_result->setObjectName(QStringLiteral("checksumResult"));
    m_result->setReadOnly(true);
    QFont resultFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    resultFont.setPointSize(resultFont.pointSize() + 3);
    resultFont.setBold(true);
    m_result->setFont(resultFont);
    m_result->setPlaceholderText(QStringLiteral("0x----"));
    auto *copyButton = new QPushButton(QStringLiteral("复制结果"), resultGroup);
    resultLayout->addWidget(m_result, 1);
    resultLayout->addWidget(copyButton);
    rootLayout->addWidget(resultGroup);

    auto *actionLayout = new QHBoxLayout;
    auto *calculateButton = new QPushButton(QStringLiteral("计算"), this);
    calculateButton->setObjectName(QStringLiteral("primaryButton"));
    calculateButton->setProperty("primary", true);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    actionLayout->addWidget(calculateButton);
    actionLayout->addWidget(clearButton);
    actionLayout->addSpacing(8);
    actionLayout->addWidget(m_status, 1);
    rootLayout->addLayout(actionLayout);

    connect(calculateButton, &QPushButton::clicked, this, [this] { (void)calculate(); });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_input->clear();
        m_result->clear();
        m_status->clear();
        m_resultValue = 0;
        m_hasResult = false;
        m_input->setFocus();
    });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        if (m_hasResult) {
            QApplication::clipboard()->setText(m_result->text());
            setStatus(QStringLiteral("校验结果已复制到剪贴板"), true);
        }
    });
    const auto invalidateResult = [this] {
        m_result->clear();
        m_status->clear();
        m_resultValue = 0;
        m_hasResult = false;
    };
    connect(m_input, &QPlainTextEdit::textChanged, this, invalidateResult);
    connect(m_inputFormat, &QComboBox::currentIndexChanged, this, invalidateResult);
    connect(m_algorithm, &QComboBox::currentIndexChanged, this, [this, invalidateResult] {
        updateAlgorithmDescription();
        invalidateResult();
    });
}

QString ChecksumTool::toolId()
{
    return QStringLiteral("checksum-calculator");
}

QString ChecksumTool::title() const
{
    return QStringLiteral("校验计算");
}

void ChecksumTool::setInputText(const QString &text)
{
    m_input->setPlainText(text);
}

QString ChecksumTool::inputText() const
{
    return m_input->toPlainText();
}

void ChecksumTool::setInputFormat(DataCodec::Format format)
{
    selectData(m_inputFormat, static_cast<int>(format));
}

DataCodec::Format ChecksumTool::inputFormat() const noexcept
{
    return static_cast<DataCodec::Format>(m_inputFormat->currentData().toInt());
}

void ChecksumTool::setAlgorithm(Checksum::Algorithm algorithm)
{
    selectData(m_algorithm, static_cast<int>(algorithm));
}

Checksum::Algorithm ChecksumTool::algorithm() const noexcept
{
    return static_cast<Checksum::Algorithm>(m_algorithm->currentData().toInt());
}

bool ChecksumTool::calculate(QString *errorMessage)
{
    const QString sourceText = m_input->toPlainText();
    if (sourceText.trimmed().isEmpty()) {
        const QString error = QStringLiteral("请输入待校验的数据");
        m_result->clear();
        m_hasResult = false;
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    }

    const DataCodec::ByteResult decoded = DataCodec::decode(inputFormat(), sourceText);
    if (!decoded.isValid()) {
        m_result->clear();
        m_hasResult = false;
        setStatus(decoded.error, false);
        if (errorMessage) {
            *errorMessage = decoded.error;
        }
        return false;
    }

    m_resultValue = Checksum::calculate(algorithm(), decoded.value);
    m_hasResult = true;
    m_result->setText(QStringLiteral("0x%1").arg(Checksum::toHexString(algorithm(), m_resultValue)));
    setStatus(QStringLiteral("计算完成：%1 字节，十进制结果 %2")
                  .arg(decoded.value.size())
                  .arg(m_resultValue),
              true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

bool ChecksumTool::hasResult() const noexcept
{
    return m_hasResult;
}

quint32 ChecksumTool::resultValue() const noexcept
{
    return m_resultValue;
}

QString ChecksumTool::resultText() const
{
    return m_result->text();
}

void ChecksumTool::setStatus(const QString &message, bool success)
{
    m_status->setText(message);
    m_status->setStyleSheet(success
                                ? QStringLiteral("color: #2e7d32;")
                                : QStringLiteral("color: #c62828;"));
}

void ChecksumTool::updateAlgorithmDescription()
{
    m_algorithmDescription->setText(descriptionFor(algorithm()));
}

void ChecksumTool::selectData(QComboBox *comboBox, int value)
{
    const int index = comboBox->findData(value);
    if (index >= 0) {
        comboBox->setCurrentIndex(index);
    }
}

} // namespace EngineerToolbox
