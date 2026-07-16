#include "tools/Base64Tool.h"

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QComboBox>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QSplitter>
#include <QStringConverter>
#include <QStringView>
#include <QVBoxLayout>

namespace EngineerToolbox {
namespace {

constexpr qsizetype kMiB = 1024 * 1024;
constexpr qsizetype kMaxTextCharacters = 8 * kMiB;
constexpr qsizetype kMaxUtf8Bytes = 16 * kMiB;
constexpr qsizetype kMaxHexSourceCharacters = 24 * kMiB;
constexpr qsizetype kMaxHexDigits = 16 * kMiB;
constexpr qsizetype kMaxBase64SourceCharacters = 12 * kMiB;
constexpr qsizetype kMaxBase64Characters = 8 * kMiB;

bool containsNonWhitespace(QStringView source)
{
    for (const QChar character : source) {
        if (!character.isSpace()) {
            return true;
        }
    }
    return false;
}

bool utf8SizeWithinLimit(QStringView source, qsizetype limit)
{
    qsizetype byteCount = 0;
    for (qsizetype index = 0; index < source.size(); ++index) {
        const ushort value = source.at(index).unicode();
        qsizetype encodedSize = 3;
        if (value <= 0x7f) {
            encodedSize = 1;
        } else if (value <= 0x7ff) {
            encodedSize = 2;
        } else if (QChar::isHighSurrogate(value)
                   && index + 1 < source.size()
                   && QChar::isLowSurrogate(source.at(index + 1).unicode())) {
            encodedSize = 4;
            ++index;
        }

        if (byteCount > limit - encodedSize) {
            return false;
        }
        byteCount += encodedSize;
    }
    return true;
}

QString decodingStatusText(QByteArray::Base64DecodingStatus status)
{
    switch (status) {
    case QByteArray::Base64DecodingStatus::Ok:
        return {};
    case QByteArray::Base64DecodingStatus::IllegalInputLength:
        return QStringLiteral("Base64 长度无效");
    case QByteArray::Base64DecodingStatus::IllegalCharacter:
        return QStringLiteral("Base64 包含非法字符");
    case QByteArray::Base64DecodingStatus::IllegalPadding:
        return QStringLiteral("Base64 填充符号“=”的位置无效");
    }
    return QStringLiteral("Base64 数据无效");
}

bool isBase64Character(char character)
{
    return (character >= 'A' && character <= 'Z')
        || (character >= 'a' && character <= 'z')
        || (character >= '0' && character <= '9')
        || character == '+' || character == '/';
}

} // namespace

Base64Tool::Base64Tool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("base64Tool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *optionLayout = new QHBoxLayout;
    optionLayout->setSpacing(10);

    optionLayout->addWidget(new QLabel(QStringLiteral("操作"), this));
    m_operation = new QComboBox(this);
    m_operation->setObjectName(QStringLiteral("base64Operation"));
    m_operation->addItem(QStringLiteral("编码为 Base64"), static_cast<int>(Operation::Encode));
    m_operation->addItem(QStringLiteral("从 Base64 解码"), static_cast<int>(Operation::Decode));
    m_operation->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    optionLayout->addWidget(m_operation, 1);

    m_formatLabel = new QLabel(this);
    optionLayout->addWidget(m_formatLabel);
    m_dataFormat = new QComboBox(this);
    m_dataFormat->setObjectName(QStringLiteral("base64DataFormat"));
    m_dataFormat->addItem(QStringLiteral("UTF-8 文本"), static_cast<int>(DataFormat::Utf8));
    m_dataFormat->addItem(QStringLiteral("HEX 字节"), static_cast<int>(DataFormat::Hex));
    m_dataFormat->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    optionLayout->addWidget(m_dataFormat, 1);
    rootLayout->addLayout(optionLayout);

    auto *editors = new QSplitter(Qt::Horizontal, this);
    editors->setChildrenCollapsible(false);

    m_inputGroup = new QGroupBox(editors);
    auto *inputLayout = new QVBoxLayout(m_inputGroup);
    m_input = new QPlainTextEdit(m_inputGroup);
    m_input->setObjectName(QStringLiteral("base64Input"));
    m_input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_input->setLineWrapMode(QPlainTextEdit::NoWrap);
    inputLayout->addWidget(m_input);

    m_outputGroup = new QGroupBox(editors);
    auto *outputLayout = new QVBoxLayout(m_outputGroup);
    m_output = new QPlainTextEdit(m_outputGroup);
    m_output->setObjectName(QStringLiteral("base64Output"));
    m_output->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_output->setReadOnly(true);
    outputLayout->addWidget(m_output);

    editors->addWidget(m_inputGroup);
    editors->addWidget(m_outputGroup);
    editors->setStretchFactor(0, 1);
    editors->setStretchFactor(1, 1);
    rootLayout->addWidget(editors, 1);

    auto *actionLayout = new QHBoxLayout;
    auto *transformButton = new QPushButton(QStringLiteral("转换"), this);
    transformButton->setObjectName(QStringLiteral("primaryButton"));
    transformButton->setProperty("primary", true);
    auto *copyButton = new QPushButton(QStringLiteral("复制结果"), this);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    actionLayout->addWidget(transformButton);
    actionLayout->addWidget(copyButton);
    actionLayout->addWidget(clearButton);
    actionLayout->addSpacing(8);
    actionLayout->addWidget(m_status, 1);
    rootLayout->addLayout(actionLayout);

    connect(transformButton, &QPushButton::clicked, this, [this] { (void)transform(); });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        const QString result = outputText();
        if (result.isEmpty()) {
            setStatus(QStringLiteral("暂无可复制的结果"), false);
            return;
        }
        QApplication::clipboard()->setText(result);
        setStatus(QStringLiteral("结果已复制到剪贴板"), true);
    });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_input->clear();
        clearResult();
        m_input->setFocus();
    });
    connect(m_input, &QPlainTextEdit::textChanged, this, [this] { clearResult(); });
    connect(m_operation, &QComboBox::currentIndexChanged, this, [this] {
        updateInterfaceText();
        clearResult();
    });
    connect(m_dataFormat, &QComboBox::currentIndexChanged, this, [this] {
        updateInterfaceText();
        clearResult();
    });

    updateInterfaceText();
}

QString Base64Tool::toolId()
{
    return QStringLiteral("base64");
}

QString Base64Tool::title() const
{
    return QStringLiteral("Base64 编解码");
}

void Base64Tool::setInputText(const QString &text)
{
    m_input->setPlainText(text);
}

QString Base64Tool::inputText() const
{
    return m_input->toPlainText();
}

QString Base64Tool::outputText() const
{
    return m_output->toPlainText();
}

void Base64Tool::setOperation(Operation value)
{
    const int index = m_operation->findData(static_cast<int>(value));
    if (index >= 0) {
        m_operation->setCurrentIndex(index);
    }
}

void Base64Tool::setDataFormat(DataFormat value)
{
    const int index = m_dataFormat->findData(static_cast<int>(value));
    if (index >= 0) {
        m_dataFormat->setCurrentIndex(index);
    }
}

Base64Tool::Operation Base64Tool::operation() const noexcept
{
    return static_cast<Operation>(m_operation->currentData().toInt());
}

Base64Tool::DataFormat Base64Tool::dataFormat() const noexcept
{
    return static_cast<DataFormat>(m_dataFormat->currentData().toInt());
}

bool Base64Tool::transform(QString *errorMessage)
{
    const QString source = inputText();
    const bool utf8Encoding = operation() == Operation::Encode
                              && dataFormat() == DataFormat::Utf8;
    const auto fail = [this, errorMessage](const QString &error) {
        clearResult();
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    };

    if (utf8Encoding) {
        if (source.size() > kMaxTextCharacters) {
            return fail(QStringLiteral(
                "文本输入过大：最多 8 Mi 个字符（UTF-16 码元）"));
        }
        if (!utf8SizeWithinLimit(source, kMaxUtf8Bytes)) {
            return fail(QStringLiteral("文本输入过大：UTF-8 编码后最多 16 MiB"));
        }
    } else if (operation() == Operation::Encode) {
        if (source.size() > kMaxHexSourceCharacters) {
            return fail(QStringLiteral(
                "HEX 输入过大：含空白的原始文本最多 24 Mi 个字符"));
        }
    } else if (source.size() > kMaxBase64SourceCharacters) {
        return fail(QStringLiteral(
            "Base64 输入过大：含空白的原始文本最多 12 Mi 个字符"));
    }

    if ((utf8Encoding && source.isEmpty())
        || (!utf8Encoding && !containsNonWhitespace(source))) {
        const QString error = QStringLiteral("请输入待转换的数据");
        return fail(error);
    }

    QByteArray bytes;
    QString error;
    QString result;

    if (operation() == Operation::Encode) {
        if (dataFormat() == DataFormat::Utf8) {
            bytes = source.toUtf8();
        } else if (!decodeHex(source, &bytes, &error)) {
            return fail(error);
        }
        result = QString::fromLatin1(bytes.toBase64());
    } else {
        if (!decodeBase64(source, &bytes, &error)) {
            return fail(error);
        }

        if (dataFormat() == DataFormat::Utf8) {
            if (!decodeUtf8(bytes, &result, &error)) {
                return fail(error);
            }
        } else {
            result = formatHex(bytes);
        }
    }

    m_output->setPlainText(result);
    setStatus(operation() == Operation::Encode
                  ? QStringLiteral("编码完成，共 %1 字节").arg(bytes.size())
                  : QStringLiteral("解码完成，共 %1 字节").arg(bytes.size()),
              true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

void Base64Tool::updateInterfaceText()
{
    const bool encoding = operation() == Operation::Encode;
    m_formatLabel->setText(encoding ? QStringLiteral("输入格式") : QStringLiteral("输出格式"));
    m_inputGroup->setTitle(encoding ? QStringLiteral("原始数据") : QStringLiteral("Base64 输入"));
    m_outputGroup->setTitle(encoding ? QStringLiteral("Base64 结果") : QStringLiteral("解码结果"));

    if (encoding) {
        m_input->setPlaceholderText(dataFormat() == DataFormat::Utf8
                                        ? QStringLiteral("请输入 UTF-8 文本")
                                        : QStringLiteral("例如：48 65 6C 6C 6F（字节间可使用空白分隔）"));
        m_output->setPlaceholderText(QStringLiteral("Base64 编码结果将显示在这里"));
    } else {
        m_input->setPlaceholderText(QStringLiteral("请输入标准 Base64；允许换行和空白，不接受 URL-safe 变体"));
        m_output->setPlaceholderText(dataFormat() == DataFormat::Utf8
                                         ? QStringLiteral("严格校验后的 UTF-8 文本将显示在这里")
                                         : QStringLiteral("解码后的 HEX 字节将显示在这里"));
    }
}

void Base64Tool::clearResult()
{
    m_output->clear();
    m_status->clear();
}

void Base64Tool::setStatus(const QString &message, bool success)
{
    QPalette palette = m_status->palette();
    palette.setColor(QPalette::WindowText,
                     success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_status->setPalette(palette);
    m_status->setText(message);
}

bool Base64Tool::decodeHex(const QString &source, QByteArray *result, QString *errorMessage)
{
    QByteArray digits;
    digits.reserve(qMin(source.size(), kMaxHexDigits));

    for (qsizetype index = 0; index < source.size(); ++index) {
        const QChar character = source.at(index);
        if (character.isSpace()) {
            continue;
        }
        const ushort value = character.unicode();
        const bool isHex = (value >= '0' && value <= '9')
            || (value >= 'A' && value <= 'F') || (value >= 'a' && value <= 'f');
        if (!isHex) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("HEX 第 %1 个字符“%2”无效；仅允许十六进制字符和空白")
                                    .arg(index + 1)
                                    .arg(character);
            }
            return false;
        }
        if (digits.size() >= kMaxHexDigits) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                    "HEX 输入过大：有效十六进制字符最多 16 Mi（对应 8 MiB 数据）");
            }
            return false;
        }
        digits.append(static_cast<char>(value));
    }

    if (digits.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("HEX 输入不包含有效字节");
        }
        return false;
    }
    if ((digits.size() % 2) != 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("HEX 数字数量必须为偶数，当前为 %1 个").arg(digits.size());
        }
        return false;
    }

    *result = QByteArray::fromHex(digits);
    return true;
}

bool Base64Tool::decodeBase64(const QString &source, QByteArray *result, QString *errorMessage)
{
    QByteArray normalized;
    normalized.reserve(qMin(source.size(), kMaxBase64Characters));

    for (qsizetype index = 0; index < source.size(); ++index) {
        const QChar character = source.at(index);
        if (character.isSpace()) {
            continue;
        }
        if (character.unicode() > 0x7f) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("Base64 第 %1 个字符不是 ASCII 字符").arg(index + 1);
            }
            return false;
        }
        const char value = character.toLatin1();
        if (!isBase64Character(value) && value != '=') {
            if (errorMessage) {
                *errorMessage = QStringLiteral("Base64 第 %1 个字符“%2”无效")
                                    .arg(index + 1)
                                    .arg(character);
            }
            return false;
        }
        if (normalized.size() >= kMaxBase64Characters) {
            if (errorMessage) {
                *errorMessage = QStringLiteral(
                    "Base64 输入过大：有效字符最多 8 Mi（解码后最多约 6 MiB）");
            }
            return false;
        }
        normalized.append(value);
    }

    if (normalized.isEmpty()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Base64 输入为空");
        }
        return false;
    }
    if ((normalized.size() % 4) != 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Base64 有效字符数必须是 4 的倍数，当前为 %1")
                                .arg(normalized.size());
        }
        return false;
    }

    const qsizetype firstPadding = normalized.indexOf('=');
    if (firstPadding >= 0) {
        const qsizetype paddingCount = normalized.size() - firstPadding;
        if (paddingCount > 2 || normalized.mid(firstPadding) != QByteArray(paddingCount, '=')) {
            if (errorMessage) {
                *errorMessage = QStringLiteral("Base64 填充符号“=”只能连续出现在末尾，且最多两个");
            }
            return false;
        }
    }

    const auto decoded = QByteArray::fromBase64Encoding(
        normalized, QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded) {
        if (errorMessage) {
            *errorMessage = decodingStatusText(decoded.decodingStatus);
        }
        return false;
    }
    if (decoded.decoded.toBase64() != normalized) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Base64 编码不规范：请检查末尾填充或无效的尾部位");
        }
        return false;
    }

    *result = decoded.decoded;
    return true;
}

bool Base64Tool::decodeUtf8(const QByteArray &source, QString *result, QString *errorMessage)
{
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString decoded = decoder.decode(source);
    if (decoder.hasError()) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("解码后的字节不是有效 UTF-8；请切换为 HEX 输出查看原始字节");
        }
        return false;
    }
    *result = decoded;
    return true;
}

QString Base64Tool::formatHex(const QByteArray &source)
{
    return QString::fromLatin1(source.toHex(' ').toUpper());
}

} // namespace EngineerToolbox
