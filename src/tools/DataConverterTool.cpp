#include "tools/DataConverterTool.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

namespace EngineerToolbox {

DataConverterTool::DataConverterTool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("dataConverterTool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *formatLayout = new QHBoxLayout;
    formatLayout->setSpacing(10);
    auto *sourceLabel = new QLabel(QStringLiteral("输入格式"), this);
    m_sourceFormat = new QComboBox(this);
    populateFormats(m_sourceFormat);
    m_sourceFormat->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *swapButton = new QPushButton(QStringLiteral("交换 ↔"), this);
    swapButton->setToolTip(QStringLiteral("交换输入和输出格式，并将当前结果作为新输入"));

    auto *targetLabel = new QLabel(QStringLiteral("输出格式"), this);
    m_targetFormat = new QComboBox(this);
    populateFormats(m_targetFormat);
    selectFormat(m_targetFormat, DataCodec::Format::Utf8);
    m_targetFormat->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    formatLayout->addWidget(sourceLabel);
    formatLayout->addWidget(m_sourceFormat, 1);
    formatLayout->addWidget(swapButton);
    formatLayout->addWidget(targetLabel);
    formatLayout->addWidget(m_targetFormat, 1);
    rootLayout->addLayout(formatLayout);

    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);

    auto *inputGroup = new QGroupBox(QStringLiteral("输入"), this);
    auto *inputLayout = new QVBoxLayout(inputGroup);
    m_input = new QPlainTextEdit(inputGroup);
    m_input->setObjectName(QStringLiteral("dataConverterInput"));
    m_input->setFont(fixedFont);
    m_input->setPlaceholderText(
        QStringLiteral("例如：01 03 00 10 00 02 C5 CE（可使用空格、逗号、冒号或连字符分隔）"));
    inputLayout->addWidget(m_input);
    rootLayout->addWidget(inputGroup, 1);

    auto *outputGroup = new QGroupBox(QStringLiteral("输出"), this);
    auto *outputLayout = new QVBoxLayout(outputGroup);
    m_output = new QPlainTextEdit(outputGroup);
    m_output->setObjectName(QStringLiteral("dataConverterOutput"));
    m_output->setFont(fixedFont);
    m_output->setReadOnly(true);
    m_output->setPlaceholderText(QStringLiteral("转换结果将在这里显示"));
    outputLayout->addWidget(m_output);
    rootLayout->addWidget(outputGroup, 1);

    auto *actionLayout = new QHBoxLayout;
    auto *convertButton = new QPushButton(QStringLiteral("转换"), this);
    convertButton->setObjectName(QStringLiteral("primaryButton"));
    convertButton->setProperty("primary", true);
    auto *copyButton = new QPushButton(QStringLiteral("复制结果"), this);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    actionLayout->addWidget(convertButton);
    actionLayout->addWidget(copyButton);
    actionLayout->addWidget(clearButton);
    actionLayout->addSpacing(8);
    actionLayout->addWidget(m_status, 1);
    rootLayout->addLayout(actionLayout);

    connect(convertButton, &QPushButton::clicked, this, [this] { (void)convert(); });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        if (!m_output->toPlainText().isEmpty()) {
            QApplication::clipboard()->setText(m_output->toPlainText());
            setStatus(QStringLiteral("结果已复制到剪贴板"), true);
        }
    });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_input->clear();
        m_output->clear();
        m_status->clear();
        m_input->setFocus();
    });
    connect(swapButton, &QPushButton::clicked, this, [this] {
        const DataCodec::Format oldSource = sourceFormat();
        const DataCodec::Format oldTarget = targetFormat();
        const QString previousOutput = m_output->toPlainText();
        selectFormat(m_sourceFormat, oldTarget);
        selectFormat(m_targetFormat, oldSource);
        if (!previousOutput.isEmpty()) {
            m_input->setPlainText(previousOutput);
            m_output->clear();
        }
        m_status->clear();
    });
    const auto invalidateOutput = [this] {
        m_output->clear();
        m_status->clear();
    };
    connect(m_input, &QPlainTextEdit::textChanged, this, invalidateOutput);
    connect(m_sourceFormat, &QComboBox::currentIndexChanged, this, invalidateOutput);
    connect(m_targetFormat, &QComboBox::currentIndexChanged, this, invalidateOutput);
}

QString DataConverterTool::toolId()
{
    return QStringLiteral("data-converter");
}

QString DataConverterTool::title() const
{
    return QStringLiteral("数据转换");
}

void DataConverterTool::setInputText(const QString &text)
{
    m_input->setPlainText(text);
}

QString DataConverterTool::inputText() const
{
    return m_input->toPlainText();
}

QString DataConverterTool::outputText() const
{
    return m_output->toPlainText();
}

void DataConverterTool::setSourceFormat(DataCodec::Format format)
{
    selectFormat(m_sourceFormat, format);
}

void DataConverterTool::setTargetFormat(DataCodec::Format format)
{
    selectFormat(m_targetFormat, format);
}

DataCodec::Format DataConverterTool::sourceFormat() const noexcept
{
    return static_cast<DataCodec::Format>(m_sourceFormat->currentData().toInt());
}

DataCodec::Format DataConverterTool::targetFormat() const noexcept
{
    return static_cast<DataCodec::Format>(m_targetFormat->currentData().toInt());
}

bool DataConverterTool::convert(QString *errorMessage)
{
    const QString sourceText = m_input->toPlainText();
    if (sourceText.trimmed().isEmpty()) {
        const QString error = QStringLiteral("请输入待转换的数据");
        m_output->clear();
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    }

    const DataCodec::ByteResult decoded = DataCodec::decode(sourceFormat(), sourceText);
    if (!decoded.isValid()) {
        m_output->clear();
        setStatus(decoded.error, false);
        if (errorMessage) {
            *errorMessage = decoded.error;
        }
        return false;
    }

    const DataCodec::TextResult encoded = DataCodec::encode(targetFormat(), decoded.value);
    if (!encoded.isValid()) {
        m_output->clear();
        setStatus(encoded.error, false);
        if (errorMessage) {
            *errorMessage = encoded.error;
        }
        return false;
    }

    m_output->setPlainText(encoded.value);
    setStatus(QStringLiteral("转换完成，共 %1 字节").arg(decoded.value.size()), true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

void DataConverterTool::setStatus(const QString &message, bool success)
{
    m_status->setText(message);
    m_status->setStyleSheet(success
                                ? QStringLiteral("color: #2e7d32;")
                                : QStringLiteral("color: #c62828;"));
}

void DataConverterTool::populateFormats(QComboBox *comboBox)
{
    const DataCodec::Format formats[] = {
        DataCodec::Format::Hex,
        DataCodec::Format::Utf8,
        DataCodec::Format::DecimalBytes,
    };
    for (const DataCodec::Format format : formats) {
        comboBox->addItem(DataCodec::formatName(format), static_cast<int>(format));
    }
}

void DataConverterTool::selectFormat(QComboBox *comboBox, DataCodec::Format format)
{
    const int index = comboBox->findData(static_cast<int>(format));
    if (index >= 0) {
        comboBox->setCurrentIndex(index);
    }
}

} // namespace EngineerToolbox
