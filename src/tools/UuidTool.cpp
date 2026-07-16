#include "tools/UuidTool.h"

#include <QApplication>
#include <QCheckBox>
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
#include <QSpinBox>
#include <QUuid>
#include <QVBoxLayout>

namespace EngineerToolbox {

UuidTool::UuidTool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("uuidTool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *optionGroup = new QGroupBox(QStringLiteral("生成选项"), this);
    auto *optionLayout = new QHBoxLayout(optionGroup);
    optionLayout->setSpacing(10);

    optionLayout->addWidget(new QLabel(QStringLiteral("版本"), optionGroup));
    m_version = new QComboBox(optionGroup);
    m_version->setObjectName(QStringLiteral("uuidVersion"));
    m_version->addItem(QStringLiteral("随机 UUID v4"), static_cast<int>(Version::RandomV4));
    m_version->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    optionLayout->addWidget(m_version, 1);

    optionLayout->addWidget(new QLabel(QStringLiteral("数量"), optionGroup));
    m_count = new QSpinBox(optionGroup);
    m_count->setObjectName(QStringLiteral("uuidCount"));
    m_count->setRange(1, 1000);
    m_count->setValue(1);
    m_count->setSuffix(QStringLiteral(" 个"));
    optionLayout->addWidget(m_count);

    m_uppercase = new QCheckBox(QStringLiteral("大写"), optionGroup);
    m_uppercase->setObjectName(QStringLiteral("uuidUppercase"));
    optionLayout->addWidget(m_uppercase);
    m_braces = new QCheckBox(QStringLiteral("花括号"), optionGroup);
    m_braces->setObjectName(QStringLiteral("uuidBraces"));
    optionLayout->addWidget(m_braces);
    m_hyphens = new QCheckBox(QStringLiteral("保留连字符"), optionGroup);
    m_hyphens->setObjectName(QStringLiteral("uuidHyphens"));
    m_hyphens->setChecked(true);
    optionLayout->addWidget(m_hyphens);
    rootLayout->addWidget(optionGroup);

    auto *outputGroup = new QGroupBox(QStringLiteral("UUID 结果"), this);
    auto *outputLayout = new QVBoxLayout(outputGroup);
    m_output = new QPlainTextEdit(outputGroup);
    m_output->setObjectName(QStringLiteral("uuidOutput"));
    m_output->setReadOnly(true);
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_output->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_output->setPlaceholderText(QStringLiteral("生成的 UUID 将逐行显示在这里"));
    outputLayout->addWidget(m_output);
    rootLayout->addWidget(outputGroup, 1);

    auto *actionLayout = new QHBoxLayout;
    auto *generateButton = new QPushButton(QStringLiteral("生成"), this);
    generateButton->setObjectName(QStringLiteral("primaryButton"));
    generateButton->setProperty("primary", true);
    auto *copyButton = new QPushButton(QStringLiteral("复制全部"), this);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    actionLayout->addWidget(generateButton);
    actionLayout->addWidget(copyButton);
    actionLayout->addWidget(clearButton);
    actionLayout->addSpacing(8);
    actionLayout->addWidget(m_status, 1);
    rootLayout->addLayout(actionLayout);

    connect(generateButton, &QPushButton::clicked, this, [this] { (void)generate(); });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        const QString result = outputText();
        if (result.isEmpty()) {
            setStatus(QStringLiteral("暂无可复制的 UUID"), false);
            return;
        }
        QApplication::clipboard()->setText(result);
        setStatus(QStringLiteral("UUID 已复制到剪贴板"), true);
    });
    connect(clearButton, &QPushButton::clicked, this, [this] { clearResult(); });
    connect(m_version, &QComboBox::currentIndexChanged, this, [this] { clearResult(); });
    connect(m_count, &QSpinBox::valueChanged, this, [this] { clearResult(); });
    connect(m_uppercase, &QCheckBox::toggled, this, [this] { clearResult(); });
    connect(m_braces, &QCheckBox::toggled, this, [this] { clearResult(); });
    connect(m_hyphens, &QCheckBox::toggled, this, [this] { clearResult(); });
}

QString UuidTool::toolId()
{
    return QStringLiteral("uuid");
}

QString UuidTool::title() const
{
    return QStringLiteral("UUID 生成器");
}

void UuidTool::setGenerationCount(int count)
{
    m_count->setValue(count);
}

void UuidTool::setUppercaseEnabled(bool enabled)
{
    m_uppercase->setChecked(enabled);
}

void UuidTool::setBracesEnabled(bool enabled)
{
    m_braces->setChecked(enabled);
}

void UuidTool::setHyphensEnabled(bool enabled)
{
    m_hyphens->setChecked(enabled);
}

int UuidTool::generationCount() const noexcept
{
    return m_count->value();
}

QString UuidTool::outputText() const
{
    return m_output->toPlainText();
}

bool UuidTool::generate(QString *errorMessage)
{
    if (static_cast<Version>(m_version->currentData().toInt()) != Version::RandomV4) {
        const QString error = QStringLiteral("暂不支持所选 UUID 版本");
        clearResult();
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    }

    QStringList values;
    values.reserve(generationCount());
    for (int index = 0; index < generationCount(); ++index) {
        const QString uuid = QUuid::createUuid().toString(QUuid::WithoutBraces);
        values.append(formatUuid(uuid));
    }
    m_output->setPlainText(values.join(QLatin1Char('\n')));
    setStatus(QStringLiteral("已生成 %1 个随机 UUID v4").arg(generationCount()), true);
    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

void UuidTool::clearResult()
{
    m_output->clear();
    m_status->clear();
}

void UuidTool::setStatus(const QString &message, bool success)
{
    QPalette palette = m_status->palette();
    palette.setColor(QPalette::WindowText,
                     success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_status->setPalette(palette);
    m_status->setText(message);
}

QString UuidTool::formatUuid(const QString &uuid) const
{
    QString value = uuid;
    if (!m_hyphens->isChecked()) {
        value.remove(QLatin1Char('-'));
    }
    if (m_uppercase->isChecked()) {
        value = value.toUpper();
    }
    if (m_braces->isChecked()) {
        value.prepend(QLatin1Char('{'));
        value.append(QLatin1Char('}'));
    }
    return value;
}

} // namespace EngineerToolbox
