#include "tools/JsonFormatterTool.h"

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSizePolicy>
#include <QSplitter>
#include <QVBoxLayout>

namespace EngineerToolbox {

JsonFormatterTool::JsonFormatterTool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("jsonFormatterTool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *editors = new QSplitter(Qt::Horizontal, this);
    editors->setChildrenCollapsible(false);

    auto *inputGroup = new QGroupBox(QStringLiteral("输入 JSON"), editors);
    auto *inputLayout = new QVBoxLayout(inputGroup);
    m_input = new QPlainTextEdit(inputGroup);
    m_input->setObjectName(QStringLiteral("jsonFormatterInput"));
    m_input->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_input->setPlaceholderText(QStringLiteral("例如：{\"device\":\"sensor-01\",\"online\":true}"));
    inputLayout->addWidget(m_input);

    auto *outputGroup = new QGroupBox(QStringLiteral("输出结果"), editors);
    auto *outputLayout = new QVBoxLayout(outputGroup);
    m_output = new QPlainTextEdit(outputGroup);
    m_output->setObjectName(QStringLiteral("jsonFormatterOutput"));
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_output->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_output->setReadOnly(true);
    m_output->setPlaceholderText(QStringLiteral("格式化或压缩后的 JSON 将显示在这里"));
    outputLayout->addWidget(m_output);

    editors->addWidget(inputGroup);
    editors->addWidget(outputGroup);
    editors->setStretchFactor(0, 1);
    editors->setStretchFactor(1, 1);
    rootLayout->addWidget(editors, 1);

    auto *actions = new QHBoxLayout;
    auto *formatButton = new QPushButton(QStringLiteral("格式化"), this);
    formatButton->setProperty("primary", true);
    auto *minifyButton = new QPushButton(QStringLiteral("压缩"), this);
    auto *validateButton = new QPushButton(QStringLiteral("校验"), this);
    auto *copyButton = new QPushButton(QStringLiteral("复制结果"), this);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    actions->addWidget(formatButton);
    actions->addWidget(minifyButton);
    actions->addWidget(validateButton);
    actions->addWidget(copyButton);
    actions->addWidget(clearButton);
    actions->addSpacing(8);
    actions->addWidget(m_status, 1);
    rootLayout->addLayout(actions);

    connect(formatButton, &QPushButton::clicked, this, [this] { (void)format(); });
    connect(minifyButton, &QPushButton::clicked, this, [this] { (void)minify(); });
    connect(validateButton, &QPushButton::clicked, this, [this] { (void)validate(); });
    connect(m_input, &QPlainTextEdit::textChanged, this, [this] {
        m_output->clear();
        m_status->clear();
    });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        const QString result = m_output->toPlainText();
        if (result.isEmpty()) {
            setStatus(QStringLiteral("暂无可复制的输出结果"), false);
            return;
        }
        QApplication::clipboard()->setText(result);
        setStatus(QStringLiteral("输出结果已复制到剪贴板"), true);
    });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_input->clear();
        m_output->clear();
        m_status->clear();
        m_input->setFocus();
    });
}

QString JsonFormatterTool::toolId()
{
    return QStringLiteral("json-formatter");
}

QString JsonFormatterTool::title() const
{
    return QStringLiteral("JSON 格式化与校验");
}

void JsonFormatterTool::setInputText(const QString &text)
{
    m_input->setPlainText(text);
}

QString JsonFormatterTool::inputText() const
{
    return m_input->toPlainText();
}

QString JsonFormatterTool::outputText() const
{
    return m_output->toPlainText();
}

bool JsonFormatterTool::format(QString *errorMessage)
{
    const QString source = inputText();
    return applyOutput(JsonFormatter::format(source),
                       QStringLiteral("JSON 格式化完成"), errorMessage);
}

bool JsonFormatterTool::minify(QString *errorMessage)
{
    const QString source = inputText();
    return applyOutput(JsonFormatter::minify(source),
                       QStringLiteral("JSON 压缩完成"), errorMessage);
}

bool JsonFormatterTool::validate(QString *errorMessage)
{
    const QString source = inputText();
    return applyValidation(JsonFormatter::validate(source), errorMessage);
}

bool JsonFormatterTool::applyOutput(const JsonFormatter::Result &result,
                                    const QString &successMessage,
                                    QString *errorMessage)
{
    if (!result.isValid()) {
        m_output->clear();
        setStatus(result.error, false);
        if (errorMessage) {
            *errorMessage = result.error;
        }
        return false;
    }

    m_output->setPlainText(result.output);
    setStatus(successMessage, true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

bool JsonFormatterTool::applyValidation(const JsonFormatter::Result &result,
                                        QString *errorMessage)
{
    if (!result.isValid()) {
        setStatus(result.error, false);
        if (errorMessage) {
            *errorMessage = result.error;
        }
        return false;
    }

    setStatus(QStringLiteral("JSON 格式有效"), true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

void JsonFormatterTool::setStatus(const QString &message, bool success)
{
    QPalette statusPalette = m_status->palette();
    statusPalette.setColor(QPalette::WindowText,
                           success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_status->setPalette(statusPalette);
    m_status->setText(message);
}

} // namespace EngineerToolbox
