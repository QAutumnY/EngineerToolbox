#include "tools/LogViewerTool.h"

#include <QApplication>
#include <QCheckBox>
#include <QColor>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSizePolicy>
#include <QStringConverter>
#include <QTextStream>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QVBoxLayout>

#include <utility>

namespace EngineerToolbox {
namespace {

constexpr qint64 kLargeFileWarningBytes = 64LL * 1024LL * 1024LL;
constexpr qint64 kMaximumLoadableFileBytes = 128LL * 1024LL * 1024LL;
constexpr int kMaximumVisibleLines = 100000;
constexpr qsizetype kMaximumVisibleLineCharacters = 64 * 1024;
constexpr qint64 kProgressUpdateBytes = 1024LL * 1024LL;

QString decodeLogLine(const QByteArray &bytes)
{
    QStringDecoder decoder(QStringDecoder::Utf8);
    const QString result = decoder.decode(bytes);
    if (decoder.hasError()) {
        return QString::fromLocal8Bit(bytes);
    }
    return result;
}

int scaledProgress(qint64 position, qint64 total)
{
    if (total <= 0) {
        return 1000;
    }
    const long double ratio = static_cast<long double>(qMin(position, total))
        / static_cast<long double>(total);
    return static_cast<int>(ratio * 1000.0L);
}

} // namespace

LogViewerTool::LogViewerTool(QWidget *parent)
    : QWidget(parent)
    , m_pathLabel(new QLabel(tr("尚未打开日志文件"), this))
    , m_reloadButton(new QPushButton(tr("重新加载"), this))
    , m_exportButton(new QPushButton(tr("导出筛选结果"), this))
    , m_filterEdit(new QLineEdit(this))
    , m_regexCheck(new QCheckBox(tr("正则表达式"), this))
    , m_caseSensitiveCheck(new QCheckBox(tr("区分大小写"), this))
    , m_matchLabel(new QLabel(tr("匹配 0 行"), this))
    , m_viewer(new QPlainTextEdit(this))
    , m_statusLabel(new QLabel(tr("打开文本日志后即可筛选。"), this))
    , m_filterTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("logViewerTool"));

    auto *openButton = new QPushButton(tr("打开日志"), this);
    openButton->setProperty("primary", true);
    m_pathLabel->setObjectName(QStringLiteral("logPathLabel"));
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_pathLabel->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    auto *fileBar = new QHBoxLayout;
    fileBar->addWidget(openButton);
    fileBar->addWidget(m_reloadButton);
    fileBar->addWidget(m_exportButton);
    fileBar->addWidget(m_pathLabel, 1);

    m_filterEdit->setObjectName(QStringLiteral("logFilterEdit"));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setPlaceholderText(tr("输入文本或正则表达式筛选日志"));
    auto *applyButton = new QPushButton(tr("筛选"), this);
    auto *clearButton = new QPushButton(tr("清除筛选"), this);

    auto *filterBar = new QHBoxLayout;
    filterBar->addWidget(new QLabel(tr("过滤："), this));
    filterBar->addWidget(m_filterEdit, 1);
    filterBar->addWidget(m_regexCheck);
    filterBar->addWidget(m_caseSensitiveCheck);
    filterBar->addWidget(applyButton);
    filterBar->addWidget(clearButton);
    filterBar->addWidget(m_matchLabel);

    m_viewer->setObjectName(QStringLiteral("logTextViewer"));
    m_viewer->setReadOnly(true);
    m_viewer->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_viewer->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_viewer->setPlaceholderText(tr("日志内容将在这里显示，左侧数字为原始行号。"));
    m_viewer->document()->setMaximumBlockCount(kMaximumVisibleLines + 1);

    m_statusLabel->setObjectName(QStringLiteral("logStatusLabel"));
    m_statusLabel->setWordWrap(true);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(12);
    rootLayout->addLayout(fileBar);
    rootLayout->addLayout(filterBar);
    rootLayout->addWidget(m_viewer, 1);
    rootLayout->addWidget(m_statusLabel);

    m_reloadButton->setEnabled(false);
    m_exportButton->setEnabled(false);
    m_filterTimer->setSingleShot(true);
    m_filterTimer->setInterval(300);

    connect(openButton, &QPushButton::clicked,
            this, &LogViewerTool::chooseLogFile);
    connect(m_reloadButton, &QPushButton::clicked,
            this, &LogViewerTool::reloadLogFile);
    connect(m_exportButton, &QPushButton::clicked,
            this, &LogViewerTool::exportFilteredLines);
    connect(applyButton, &QPushButton::clicked,
            this, &LogViewerTool::applyFilter);
    connect(clearButton, &QPushButton::clicked,
            this, &LogViewerTool::clearFilter);
    connect(m_filterEdit, &QLineEdit::returnPressed,
            this, &LogViewerTool::applyFilter);
    connect(m_filterEdit, &QLineEdit::textChanged, this, [this] {
        m_filterTimer->start();
    });
    connect(m_regexCheck, &QCheckBox::toggled, this, [this] {
        m_filterTimer->start();
    });
    connect(m_caseSensitiveCheck, &QCheckBox::toggled, this, [this] {
        m_filterTimer->start();
    });
    connect(m_filterTimer, &QTimer::timeout,
            this, &LogViewerTool::applyFilter);
}

bool LogViewerTool::loadLogFilePath(const QString &filePath)
{
    return loadLogFile(filePath);
}

void LogViewerTool::setFilter(const QString &pattern, bool regularExpression,
                              bool caseSensitive)
{
    m_filterTimer->stop();
    m_regexCheck->setChecked(regularExpression);
    m_caseSensitiveCheck->setChecked(caseSensitive);
    m_filterEdit->setText(pattern);
    applyFilter();
}

qsizetype LogViewerTool::matchCount() const
{
    return m_filteredIndices.size();
}

QString LogViewerTool::visibleText() const
{
    return m_viewer->toPlainText();
}

void LogViewerTool::chooseLogFile()
{
    const QString initialDirectory = m_currentPath.isEmpty()
        ? QString() : QFileInfo(m_currentPath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开日志文件"), initialDirectory,
        tr("日志与文本文件 (*.log *.txt *.out *.trace);;所有文件 (*.*)"));
    if (!path.isEmpty()) {
        (void)loadLogFile(path);
    }
}

void LogViewerTool::reloadLogFile()
{
    if (!m_currentPath.isEmpty()) {
        (void)loadLogFile(m_currentPath);
    }
}

bool LogViewerTool::loadLogFile(const QString &filePath)
{
    QFileInfo fileInfo(filePath);
    if (!fileInfo.exists() || !fileInfo.isFile()) {
        setStatus(tr("日志文件不存在：%1").arg(filePath), false);
        return false;
    }

    const qint64 fileSize = fileInfo.size();
    if (fileSize > kMaximumLoadableFileBytes) {
        QMessageBox::warning(
            this, tr("日志文件过大"),
            tr("当前版本为避免内存耗尽，单个日志文件最大支持 128 MiB。"
               "请先分割该文件后再打开。"));
        setStatus(tr("文件大小超过 128 MiB 安全上限，未加载。"), false);
        return false;
    }
    if (fileSize >= kLargeFileWarningBytes) {
        const auto answer = QMessageBox::question(
            this, tr("打开大日志文件"),
            tr("该文件大小为 %1 MB。读取全部内容可能占用较多内存，"
               "但界面最多只渲染前 %2 条匹配记录。是否继续？")
                .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 1)
                .arg(kMaximumVisibleLines),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) {
            return false;
        }
    }

    QFile file(fileInfo.absoluteFilePath());
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(tr("无法读取日志：%1").arg(file.errorString()), false);
        return false;
    }

    QProgressDialog progress(tr("正在读取日志文件…"), tr("取消"), 0, 1000, this);
    progress.setWindowTitle(tr("加载日志"));
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(fileSize >= 8LL * 1024LL * 1024LL ? 0 : 800);
    progress.setValue(0);

    QVector<LogLine> loadedLines;
    qint64 lastProgressPosition = 0;
    qsizetype lineNumber = 0;
    bool canceled = false;
    while (!file.atEnd()) {
        QByteArray rawLine = file.readLine();
        if (rawLine.endsWith('\n')) {
            rawLine.chop(1);
        }
        if (rawLine.endsWith('\r')) {
            rawLine.chop(1);
        }

        QString text = decodeLogLine(rawLine);
        ++lineNumber;
        if (lineNumber == 1 && !text.isEmpty()
            && text.front() == QChar::ByteOrderMark) {
            text.remove(0, 1);
        }
        loadedLines.append({lineNumber, std::move(text)});

        if (file.pos() - lastProgressPosition >= kProgressUpdateBytes) {
            lastProgressPosition = file.pos();
            progress.setValue(scaledProgress(file.pos(), fileSize));
            QApplication::processEvents(QEventLoop::AllEvents);
            if (progress.wasCanceled()) {
                canceled = true;
                break;
            }
        }
    }
    const QFileDevice::FileError readError = file.error();
    const QString readErrorString = file.errorString();
    file.close();
    progress.setValue(1000);

    if (canceled) {
        setStatus(tr("已取消加载，原有日志内容保持不变。"), false);
        return false;
    }
    if (readError != QFileDevice::NoError) {
        setStatus(tr("读取日志失败：%1；原有日志内容保持不变。")
                      .arg(readErrorString),
                  false);
        return false;
    }

    m_lines = std::move(loadedLines);
    m_currentPath = fileInfo.absoluteFilePath();
    m_pathLabel->setText(QDir::toNativeSeparators(m_currentPath));
    m_pathLabel->setToolTip(QDir::toNativeSeparators(m_currentPath));
    m_reloadButton->setEnabled(true);
    m_exportButton->setEnabled(true);
    setStatus(tr("已加载 %1 行，文件大小 %2 MB。")
                  .arg(m_lines.size())
                  .arg(fileSize / (1024.0 * 1024.0), 0, 'f', 2),
              true);
    applyFilter();
    return true;
}

void LogViewerTool::applyFilter()
{
    if (m_filtering) {
        return;
    }
    m_filterTimer->stop();
    m_filtering = true;

    const QString pattern = m_filterEdit->text();
    const Qt::CaseSensitivity caseSensitivity = m_caseSensitiveCheck->isChecked()
        ? Qt::CaseSensitive : Qt::CaseInsensitive;

    QRegularExpression expression;
    if (m_regexCheck->isChecked() && !pattern.isEmpty()) {
        QRegularExpression::PatternOptions options = QRegularExpression::NoPatternOption;
        if (caseSensitivity == Qt::CaseInsensitive) {
            options |= QRegularExpression::CaseInsensitiveOption;
        }
        expression.setPatternOptions(options);
        expression.setPattern(pattern);
        if (!expression.isValid()) {
            m_filteredIndices.clear();
            m_viewer->clear();
            m_matchLabel->setText(tr("正则表达式无效"));
            m_exportButton->setEnabled(false);
            setStatus(tr("正则表达式错误：%1（位置 %2）")
                          .arg(expression.errorString())
                          .arg(expression.patternErrorOffset()),
                      false);
            m_filtering = false;
            return;
        }
    }

    QVector<qsizetype> matches;
    matches.reserve(pattern.isEmpty()
                        ? m_lines.size()
                        : qMin<qsizetype>(m_lines.size(), 10000));
    for (qsizetype index = 0; index < m_lines.size(); ++index) {
        const bool matchesFilter = pattern.isEmpty()
            || (m_regexCheck->isChecked()
                    ? expression.match(m_lines.at(index).text).hasMatch()
                    : m_lines.at(index).text.contains(pattern, caseSensitivity));
        if (matchesFilter) {
            matches.append(index);
        }
        if (index > 0 && index % 20000 == 0) {
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }
    m_filteredIndices = std::move(matches);
    updateViewer();

    const bool truncated = m_filteredIndices.size() > kMaximumVisibleLines;
    m_matchLabel->setText(tr("匹配 %1 / %2 行%3")
                              .arg(m_filteredIndices.size())
                              .arg(m_lines.size())
                              .arg(truncated ? tr("（仅显示前 %1 行）")
                                                   .arg(kMaximumVisibleLines)
                                             : QString()));
    m_exportButton->setEnabled(!m_currentPath.isEmpty()
                               && !m_filteredIndices.isEmpty());
    setStatus(truncated
                  ? tr("筛选完成。为保持界面流畅，仅显示前 %1 行；导出仍包含全部匹配结果。")
                        .arg(kMaximumVisibleLines)
                  : tr("筛选完成。"),
              true);
    m_filtering = false;
}

void LogViewerTool::clearFilter()
{
    m_filterTimer->stop();
    m_filterEdit->clear();
    applyFilter();
    m_filterEdit->setFocus();
}

void LogViewerTool::exportFilteredLines()
{
    if (m_filteredIndices.isEmpty()) {
        QMessageBox::information(this, tr("导出筛选结果"), tr("当前没有可导出的匹配行。"));
        return;
    }

    const QFileInfo sourceInfo(m_currentPath);
    const QString suggestedPath = sourceInfo.absolutePath()
        + QLatin1Char('/') + sourceInfo.completeBaseName()
        + QStringLiteral("-filtered.log");
    const QString targetPath = QFileDialog::getSaveFileName(
        this, tr("导出筛选结果"), suggestedPath,
        tr("日志文件 (*.log);;文本文件 (*.txt);;所有文件 (*.*)"));
    if (targetPath.isEmpty()) {
        return;
    }

    QSaveFile output(targetPath);
    if (!output.open(QIODevice::WriteOnly | QIODevice::Text)) {
        setStatus(tr("无法创建导出文件：%1").arg(output.errorString()), false);
        return;
    }

    QTextStream stream(&output);
    stream.setEncoding(QStringConverter::Utf8);
    for (const qsizetype index : std::as_const(m_filteredIndices)) {
        stream << m_lines.at(index).text << '\n';
    }
    stream.flush();
    if (stream.status() != QTextStream::Ok) {
        output.cancelWriting();
        setStatus(tr("导出失败：写入日志内容时发生错误。"), false);
        return;
    }
    if (!output.commit()) {
        setStatus(tr("导出失败：%1").arg(output.errorString()), false);
        return;
    }

    setStatus(tr("已导出 %1 行到：%2")
                  .arg(m_filteredIndices.size())
                  .arg(QDir::toNativeSeparators(targetPath)),
              true);
}

void LogViewerTool::setStatus(const QString &message, bool success)
{
    QPalette palette = m_statusLabel->palette();
    palette.setColor(QPalette::WindowText,
                     success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_statusLabel->setPalette(palette);
    m_statusLabel->setText(message);
}

void LogViewerTool::updateViewer()
{
    const qsizetype visibleCount =
        qMin<qsizetype>(m_filteredIndices.size(), kMaximumVisibleLines);
    const int numberWidth = QString::number(qMax<qsizetype>(1, m_lines.size())).size();
    QStringList displayLines;
    displayLines.reserve(visibleCount);
    for (qsizetype position = 0; position < visibleCount; ++position) {
        const LogLine &line = m_lines.at(m_filteredIndices.at(position));
        QString visibleText = line.text;
        if (visibleText.size() > kMaximumVisibleLineCharacters) {
            visibleText = visibleText.first(kMaximumVisibleLineCharacters)
                          + tr(" … [本行过长，界面显示已截断]");
        }
        displayLines.append(QStringLiteral("%1 | %2")
                                .arg(line.number, numberWidth)
                                .arg(visibleText));
    }
    m_viewer->setPlainText(displayLines.join(QLatin1Char('\n')));
    m_viewer->moveCursor(QTextCursor::Start);
}

} // namespace EngineerToolbox
