#include "tools/RegexTool.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QColor>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QSizePolicy>
#include <QSplitter>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include <utility>

namespace EngineerToolbox {
namespace {

constexpr int maximumDisplayedMatches = 2000;
constexpr qsizetype maximumCellPreviewCharacters = 4096;
constexpr qsizetype maximumResultCharacterBudget = 4 * 1024 * 1024;

struct PreviewText
{
    QString text;
    bool truncated = false;
};

const QString &truncationMarker()
{
    static const QString marker = QStringLiteral("…（已截断）");
    return marker;
}

void appendEscaped(QString &target, QChar character)
{
    switch (character.unicode()) {
    case '\\':
        target.append(QStringLiteral("\\\\"));
        break;
    case '\r':
        target.append(QStringLiteral("\\r"));
        break;
    case '\n':
        target.append(QStringLiteral("\\n"));
        break;
    case '\t':
        target.append(QStringLiteral("\\t"));
        break;
    default:
        target.append(character);
        break;
    }
}

PreviewText displayTextPreview(const QString &source,
                               qsizetype start,
                               qsizetype length,
                               qsizetype maximumCharacters)
{
    PreviewText preview;
    if (length == 0) {
        preview.text = QStringLiteral("（空字符串）");
        return preview;
    }

    const qsizetype safeStart = qBound<qsizetype>(0, start, source.size());
    const qsizetype safeLength = qBound<qsizetype>(0, length, source.size() - safeStart);
    const qsizetype end = safeStart + safeLength;

    auto buildPreview = [&](qsizetype characterLimit) {
        QString text;
        text.reserve(qMin(characterLimit, safeLength));
        qsizetype position = safeStart;
        while (position < end) {
            const QChar character = source.at(position);
            const qsizetype escapedLength =
                (character == QLatin1Char('\\') || character == QLatin1Char('\r')
                 || character == QLatin1Char('\n') || character == QLatin1Char('\t'))
                ? 2
                : 1;
            if (text.size() + escapedLength > characterLimit) {
                break;
            }
            appendEscaped(text, character);
            ++position;
        }
        return qMakePair(text, position);
    };

    auto [text, consumedUntil] = buildPreview(maximumCharacters);
    if (consumedUntil >= end) {
        preview.text = std::move(text);
        return preview;
    }

    preview.truncated = true;
    const qsizetype markerLength = truncationMarker().size();
    const qsizetype contentLimit = qMax<qsizetype>(0, maximumCharacters - markerLength);
    auto [shortText, ignoredPosition] = buildPreview(contentLimit);
    Q_UNUSED(ignoredPosition);
    preview.text = std::move(shortText);
    preview.text.append(truncationMarker().left(maximumCharacters - preview.text.size()));
    return preview;
}

void appendSummaryTruncationMarker(QString &text)
{
    if (text.endsWith(truncationMarker())) {
        return;
    }
    const qsizetype contentLimit =
        qMax<qsizetype>(0, maximumCellPreviewCharacters - truncationMarker().size());
    text.truncate(contentLimit);
    text.append(truncationMarker());
}

PreviewText captureSummary(const QRegularExpression &expression,
                           const QRegularExpressionMatch &match,
                           const QString &subject)
{
    PreviewText summary;
    const int count = expression.captureCount();
    if (count == 0) {
        summary.text = QStringLiteral("—");
        return summary;
    }

    const QStringList names = expression.namedCaptureGroups();
    for (int index = 1; index <= count; ++index) {
        const QString separator = index == 1 ? QString() : QStringLiteral("  |  ");
        QString label = QStringLiteral("$%1").arg(index);
        if (index < names.size() && !names.at(index).isEmpty()) {
            label += QStringLiteral(" (%1)").arg(names.at(index));
        }

        const QString prefix = separator + label + QStringLiteral(": ");
        if (summary.text.size() + prefix.size() >= maximumCellPreviewCharacters) {
            summary.truncated = true;
            break;
        }
        summary.text.append(prefix);

        const qsizetype remaining = maximumCellPreviewCharacters - summary.text.size();
        PreviewText value;
        if (match.capturedStart(index) < 0) {
            value.text = QStringLiteral("（未匹配）");
        } else {
            value = displayTextPreview(subject,
                                       match.capturedStart(index),
                                       match.capturedLength(index),
                                       remaining);
        }

        if (value.text.size() > remaining) {
            value.text.truncate(remaining);
            value.truncated = true;
        }
        summary.text.append(value.text);
        if (value.truncated) {
            summary.truncated = true;
            break;
        }
    }

    if (summary.truncated) {
        appendSummaryTruncationMarker(summary.text);
    }
    return summary;
}

} // namespace

RegexTool::RegexTool(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("regexTool"));

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(14);

    auto *patternLayout = new QHBoxLayout;
    patternLayout->setSpacing(10);
    patternLayout->addWidget(new QLabel(QStringLiteral("正则表达式"), this));
    m_pattern = new QLineEdit(this);
    m_pattern->setObjectName(QStringLiteral("regexPattern"));
    m_pattern->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_pattern->setPlaceholderText(QStringLiteral("例如：(?<name>[A-Za-z]+)\\s+(\\d+)"));
    m_pattern->setClearButtonEnabled(true);
    patternLayout->addWidget(m_pattern, 1);

    m_multiline = new QCheckBox(QStringLiteral("多行模式 (^/$ 按行匹配)"), this);
    m_multiline->setObjectName(QStringLiteral("regexMultiline"));
    patternLayout->addWidget(m_multiline);
    m_caseInsensitive = new QCheckBox(QStringLiteral("忽略大小写"), this);
    m_caseInsensitive->setObjectName(QStringLiteral("regexCaseInsensitive"));
    patternLayout->addWidget(m_caseInsensitive);
    rootLayout->addLayout(patternLayout);

    auto *splitter = new QSplitter(Qt::Vertical, this);
    splitter->setChildrenCollapsible(false);

    auto *inputGroup = new QGroupBox(QStringLiteral("待匹配文本"), splitter);
    auto *inputLayout = new QVBoxLayout(inputGroup);
    m_input = new QPlainTextEdit(inputGroup);
    m_input->setObjectName(QStringLiteral("regexInput"));
    m_input->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_input->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_input->setPlaceholderText(QStringLiteral("输入需要查找的单行或多行文本"));
    inputLayout->addWidget(m_input);

    auto *resultGroup = new QGroupBox(QStringLiteral("匹配结果"), splitter);
    auto *resultLayout = new QVBoxLayout(resultGroup);
    m_results = new QTableWidget(0, 5, resultGroup);
    m_results->setObjectName(QStringLiteral("regexResults"));
    m_results->setHorizontalHeaderLabels(
        {QStringLiteral("序号"), QStringLiteral("位置（从 0 开始）"), QStringLiteral("长度"),
         QStringLiteral("完整匹配"), QStringLiteral("捕获组")});
    m_results->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_results->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_results->setSelectionMode(QAbstractItemView::SingleSelection);
    m_results->setAlternatingRowColors(true);
    m_results->verticalHeader()->setVisible(false);
    auto *header = m_results->horizontalHeader();
    header->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(3, QHeaderView::Stretch);
    header->setSectionResizeMode(4, QHeaderView::Stretch);
    resultLayout->addWidget(m_results);

    splitter->addWidget(inputGroup);
    splitter->addWidget(resultGroup);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    rootLayout->addWidget(splitter, 1);

    auto *actionLayout = new QHBoxLayout;
    auto *matchButton = new QPushButton(QStringLiteral("开始匹配"), this);
    matchButton->setObjectName(QStringLiteral("primaryButton"));
    matchButton->setProperty("primary", true);
    auto *copyButton = new QPushButton(QStringLiteral("复制结果"), this);
    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    m_status->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    actionLayout->addWidget(matchButton);
    actionLayout->addWidget(copyButton);
    actionLayout->addWidget(clearButton);
    actionLayout->addSpacing(8);
    actionLayout->addWidget(m_status, 1);
    rootLayout->addLayout(actionLayout);

    connect(matchButton, &QPushButton::clicked, this, [this] { (void)runMatch(); });
    connect(copyButton, &QPushButton::clicked, this, [this] {
        if (m_results->rowCount() == 0) {
            setStatus(QStringLiteral("暂无可复制的匹配结果"), false);
            return;
        }
        QApplication::clipboard()->setText(resultsAsTsv());
        setStatus(QStringLiteral("匹配结果已复制为制表符分隔文本"), true);
    });
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_pattern->clear();
        m_input->clear();
        clearResults();
        m_pattern->setFocus();
    });
    connect(m_pattern, &QLineEdit::textChanged, this, [this] { clearResults(); });
    connect(m_input, &QPlainTextEdit::textChanged, this, [this] { clearResults(); });
    connect(m_multiline, &QCheckBox::toggled, this, [this] { clearResults(); });
    connect(m_caseInsensitive, &QCheckBox::toggled, this, [this] { clearResults(); });
}

QString RegexTool::toolId()
{
    return QStringLiteral("regex");
}

QString RegexTool::title() const
{
    return QStringLiteral("正则表达式测试");
}

void RegexTool::setPattern(const QString &value)
{
    m_pattern->setText(value);
}

void RegexTool::setInputText(const QString &text)
{
    m_input->setPlainText(text);
}

void RegexTool::setMultilineEnabled(bool enabled)
{
    m_multiline->setChecked(enabled);
}

void RegexTool::setCaseInsensitiveEnabled(bool enabled)
{
    m_caseInsensitive->setChecked(enabled);
}

QString RegexTool::pattern() const
{
    return m_pattern->text();
}

QString RegexTool::inputText() const
{
    return m_input->toPlainText();
}

int RegexTool::resultCount() const noexcept
{
    return m_results->rowCount();
}

bool RegexTool::runMatch(QString *errorMessage)
{
    if (pattern().isEmpty()) {
        const QString error = QStringLiteral("请输入正则表达式");
        clearResults();
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    }

    QRegularExpression::PatternOptions options = QRegularExpression::NoPatternOption;
    if (m_multiline->isChecked()) {
        options |= QRegularExpression::MultilineOption;
    }
    if (m_caseInsensitive->isChecked()) {
        options |= QRegularExpression::CaseInsensitiveOption;
    }

    const QRegularExpression expression(pattern(), options);
    if (!expression.isValid()) {
        const QString error = QStringLiteral("正则表达式无效：%1（错误位置 %2）")
                                  .arg(expression.errorString())
                                  .arg(expression.patternErrorOffset());
        clearResults();
        setStatus(error, false);
        if (errorMessage) {
            *errorMessage = error;
        }
        return false;
    }

    m_results->setRowCount(0);
    const QString subject = inputText();
    QRegularExpressionMatchIterator iterator = expression.globalMatch(subject);
    int row = 0;
    qsizetype resultCharacterCount = 0;
    bool rowLimitReached = false;
    bool characterBudgetReached = false;
    bool cellPreviewTruncated = false;

    m_results->setUpdatesEnabled(false);
    while (iterator.hasNext()) {
        if (row >= maximumDisplayedMatches) {
            rowLimitReached = true;
            break;
        }

        const QRegularExpressionMatch match = iterator.next();
        const PreviewText fullMatch = displayTextPreview(subject,
                                                         match.capturedStart(0),
                                                         match.capturedLength(0),
                                                         maximumCellPreviewCharacters);
        const PreviewText captures = captureSummary(expression, match, subject);
        const QString ordinal = QString::number(row + 1);
        const QString position = QString::number(match.capturedStart(0));
        const QString length = QString::number(match.capturedLength(0));
        const qsizetype rowCharacterCount = ordinal.size() + position.size() + length.size()
                                               + fullMatch.text.size() + captures.text.size();
        if (resultCharacterCount + rowCharacterCount > maximumResultCharacterBudget) {
            characterBudgetReached = true;
            break;
        }

        m_results->insertRow(row);
        m_results->setItem(row, 0, new QTableWidgetItem(ordinal));
        m_results->setItem(row, 1, new QTableWidgetItem(position));
        m_results->setItem(row, 2, new QTableWidgetItem(length));
        m_results->setItem(row, 3, new QTableWidgetItem(fullMatch.text));
        m_results->setItem(row, 4, new QTableWidgetItem(captures.text));
        resultCharacterCount += rowCharacterCount;
        cellPreviewTruncated =
            cellPreviewTruncated || fullMatch.truncated || captures.truncated;
        ++row;
    }
    m_results->setUpdatesEnabled(true);

    QStringList truncationReasons;
    if (rowLimitReached) {
        truncationReasons.append(QStringLiteral("行数达到 %1 条上限").arg(maximumDisplayedMatches));
    }
    if (characterBudgetReached) {
        truncationReasons.append(
            QStringLiteral("结果文本达到 %1 MiB 总预算")
                .arg(maximumResultCharacterBudget / (1024 * 1024)));
    }
    if (cellPreviewTruncated) {
        truncationReasons.append(
            QStringLiteral("部分单元格仅显示前 %1 个字符")
                .arg(maximumCellPreviewCharacters));
    }

    if (!truncationReasons.isEmpty()) {
        setStatus(QStringLiteral("匹配完成：显示 %1 条；结果已截断：%2。原始匹配位置和长度仍保留。")
                      .arg(row)
                      .arg(truncationReasons.join(QStringLiteral("、"))),
                  true);
    } else if (row == 0) {
        setStatus(QStringLiteral("匹配完成：未找到结果"), true);
    } else {
        setStatus(QStringLiteral("匹配完成：共 %1 条结果").arg(row), true);
    }

    if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

void RegexTool::clearResults()
{
    m_results->setRowCount(0);
    m_status->clear();
}

void RegexTool::setStatus(const QString &message, bool success)
{
    QPalette palette = m_status->palette();
    palette.setColor(QPalette::WindowText,
                     success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_status->setPalette(palette);
    m_status->setText(message);
}

QString RegexTool::resultsAsTsv() const
{
    QStringList lines;
    lines.reserve(m_results->rowCount() + 1);
    lines.append(QStringLiteral("序号\t位置\t长度\t完整匹配\t捕获组"));
    for (int row = 0; row < m_results->rowCount(); ++row) {
        QStringList columns;
        columns.reserve(m_results->columnCount());
        for (int column = 0; column < m_results->columnCount(); ++column) {
            const QTableWidgetItem *item = m_results->item(row, column);
            columns.append(item ? item->text() : QString());
        }
        lines.append(columns.join(QLatin1Char('\t')));
    }
    return lines.join(QLatin1Char('\n'));
}

} // namespace EngineerToolbox
