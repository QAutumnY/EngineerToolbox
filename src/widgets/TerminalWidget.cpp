#include "TerminalWidget.h"

#include "utils/DataCodec.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStringConverter>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextStream>
#include <QTimer>
#include <QVBoxLayout>

#include <utility>

namespace EngineerToolbox {
namespace {

constexpr int kMaximumLogEntries = 5000;
constexpr qsizetype kMaximumEntryPayloadBytes = 256 * 1024;
constexpr qsizetype kMaximumSystemMessageCharacters = 32 * 1024;
constexpr qsizetype kMaximumStoredLogBytes = 16 * 1024 * 1024;
constexpr int kMaximumEntryRenderedBlocks = 512;
constexpr int kMaximumRenderedBlocks = 20000;

QString bytesToHex(const QByteArray &data)
{
    return QString::fromLatin1(data.toHex(' ').toUpper());
}

QString bytesToText(const QByteArray &data)
{
    QString text = QString::fromUtf8(data);
    text.replace(QChar::Null, QStringLiteral("\\0"));
    return text;
}

QString limitRenderedBlocks(QString text)
{
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    text.replace(QChar::LineSeparator, QLatin1Char('\n'));
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));

    int blocks = 1;
    for (qsizetype index = 0; index < text.size(); ++index) {
        if (text.at(index) != QLatin1Char('\n')) {
            continue;
        }
        if (blocks >= kMaximumEntryRenderedBlocks - 1) {
            text.truncate(index);
            text.append(TerminalWidget::tr(
                "\n[该数据块换行过多，后续内容未显示；单条最多显示 %1 个文本块]")
                            .arg(kMaximumEntryRenderedBlocks));
            break;
        }
        ++blocks;
    }
    return text;
}

int renderedBlockCount(const QString &text)
{
    return text.count(QLatin1Char('\n')) + 1;
}

} // namespace

TerminalWidget::TerminalWidget(QWidget *parent)
    : QWidget(parent)
    , m_logView(new QPlainTextEdit(this))
    , m_sendEditor(new QPlainTextEdit(this))
    , m_sendFormatCombo(new QComboBox(this))
    , m_receiveFormatCombo(new QComboBox(this))
    , m_timestampCheck(new QCheckBox(tr("时间戳"), this))
    , m_periodicCheck(new QCheckBox(tr("周期发送"), this))
    , m_periodSpin(new QSpinBox(this))
    , m_sendButton(new QPushButton(tr("发送"), this))
    , m_inputHintLabel(new QLabel(this))
    , m_periodicTimer(new QTimer(this))
{
    setObjectName(QStringLiteral("terminalWidget"));

    m_logView->setObjectName(QStringLiteral("terminalLogView"));
    m_logView->setReadOnly(true);
    m_logView->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_logView->setUndoRedoEnabled(false);
    m_logView->setPlaceholderText(tr("收发数据会显示在这里"));

    m_sendEditor->setObjectName(QStringLiteral("terminalSendEditor"));
    m_sendEditor->setMaximumHeight(92);
    m_sendEditor->setPlaceholderText(tr("输入要发送的文本"));

    m_sendFormatCombo->addItem(tr("文本发送"), static_cast<int>(DataFormat::Text));
    m_sendFormatCombo->addItem(tr("HEX 发送"), static_cast<int>(DataFormat::Hex));
    m_receiveFormatCombo->addItem(tr("文本显示"), static_cast<int>(DataFormat::Text));
    m_receiveFormatCombo->addItem(tr("HEX 显示"), static_cast<int>(DataFormat::Hex));
    m_timestampCheck->setChecked(true);
    m_sendButton->setProperty("primary", true);

    m_periodSpin->setRange(50, 60000);
    m_periodSpin->setValue(1000);
    m_periodSpin->setSuffix(tr(" 毫秒"));
    m_periodSpin->setEnabled(false);

    auto *clearButton = new QPushButton(tr("清空"), this);
    auto *exportButton = new QPushButton(tr("导出"), this);

    auto *displayBar = new QHBoxLayout;
    displayBar->addWidget(new QLabel(tr("接收："), this));
    displayBar->addWidget(m_receiveFormatCombo);
    displayBar->addWidget(m_timestampCheck);
    displayBar->addStretch();
    displayBar->addWidget(clearButton);
    displayBar->addWidget(exportButton);

    auto *sendOptions = new QHBoxLayout;
    sendOptions->addWidget(m_sendFormatCombo);
    sendOptions->addWidget(m_inputHintLabel, 1);
    sendOptions->addWidget(m_periodicCheck);
    sendOptions->addWidget(m_periodSpin);
    sendOptions->addWidget(m_sendButton);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addLayout(displayBar);
    layout->addWidget(m_logView, 1);
    layout->addWidget(new QLabel(tr("发送数据："), this));
    layout->addWidget(m_sendEditor);
    layout->addLayout(sendOptions);

    m_periodicTimer->setTimerType(Qt::CoarseTimer);
    m_periodicTimer->setInterval(m_periodSpin->value());

    connect(m_sendButton, &QPushButton::clicked, this, &TerminalWidget::requestSend);
    connect(m_periodicTimer, &QTimer::timeout, this, &TerminalWidget::requestSend);
    connect(m_periodicCheck, &QCheckBox::toggled, this, &TerminalWidget::updatePeriodicSend);
    connect(m_periodSpin, &QSpinBox::valueChanged, this, [this](int interval) {
        m_periodicTimer->setInterval(interval);
    });
    connect(m_sendFormatCombo, &QComboBox::currentIndexChanged, this,
            &TerminalWidget::updateInputHint);
    connect(m_receiveFormatCombo, &QComboBox::currentIndexChanged, this,
            &TerminalWidget::rebuildLog);
    connect(m_timestampCheck, &QCheckBox::toggled, this, &TerminalWidget::rebuildLog);
    connect(clearButton, &QPushButton::clicked, this, [this] {
        m_entries.clear();
        m_logBytes = 0;
        m_logBlocks = 0;
        m_receiveDecoder.resetState();
        m_logView->clear();
    });
    connect(exportButton, &QPushButton::clicked, this, &TerminalWidget::exportLog);

    updateInputHint();
    setSendEnabled(false);
}

void TerminalWidget::appendReceived(const QByteArray &payload)
{
    if (payload.isEmpty()) {
        return;
    }

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.type = EntryType::Received;
    entry.originalDataSize = payload.size();
    entry.data = payload.first(qMin(payload.size(), kMaximumEntryPayloadBytes));
    entry.message = m_receiveDecoder.decode(entry.data);
    if (entry.data.size() != payload.size()) {
        // Bytes beyond the displayed prefix are intentionally discarded, so
        // decoder state must not leak into the next receive event.
        m_receiveDecoder.resetState();
    }
    addEntry(std::move(entry));
}

void TerminalWidget::appendReceivedDatagram(const QByteArray &payload)
{
    if (payload.isEmpty()) {
        return;
    }

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.type = EntryType::Received;
    entry.originalDataSize = payload.size();
    entry.data = payload.first(qMin(payload.size(), kMaximumEntryPayloadBytes));
    // Each UDP datagram is a complete message boundary. A stateless decode
    // prevents an incomplete sequence from consuming bytes in another packet.
    entry.message = bytesToText(entry.data);
    addEntry(std::move(entry));
}

void TerminalWidget::appendSent(const QByteArray &payload)
{
    if (payload.isEmpty()) {
        return;
    }

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.type = EntryType::Sent;
    entry.originalDataSize = payload.size();
    entry.data = payload.first(qMin(payload.size(), kMaximumEntryPayloadBytes));
    entry.sentFormat = sendFormat();
    addEntry(std::move(entry));
}

void TerminalWidget::appendSystemMessage(const QString &message)
{
    if (message.isEmpty()) {
        return;
    }

    LogEntry entry;
    entry.timestamp = QDateTime::currentDateTime();
    entry.type = EntryType::System;
    if (message.size() > kMaximumSystemMessageCharacters) {
        entry.message = message.first(kMaximumSystemMessageCharacters);
        entry.messageTruncated = true;
    } else {
        entry.message = message;
    }
    addEntry(std::move(entry));
}

void TerminalWidget::setSendEnabled(bool enabled)
{
    m_sendEnabled = enabled;
    m_sendButton->setEnabled(enabled);
    m_periodicCheck->setEnabled(enabled);
    if (!enabled) {
        m_receiveDecoder.resetState();
        stopPeriodicSend();
    }
}

bool TerminalWidget::isSendEnabled() const
{
    return m_sendEnabled;
}

void TerminalWidget::stopPeriodicSend()
{
    m_periodicTimer->stop();
    if (m_periodicCheck->isChecked()) {
        m_periodicCheck->setChecked(false);
    }
    m_periodSpin->setEnabled(false);
}

QByteArray TerminalWidget::currentPayload(QString *errorMessage) const
{
    if (errorMessage) {
        errorMessage->clear();
    }

    const QString input = m_sendEditor->toPlainText();
    if (sendFormat() == DataFormat::Text) {
        return input.toUtf8();
    }

    const DataCodec::ByteResult decoded = DataCodec::fromHex(input);
    if (!decoded.isValid()) {
        if (errorMessage) {
            *errorMessage = decoded.error;
        }
        return {};
    }
    return decoded.value;
}

QString TerminalWidget::plainTextLog() const
{
    return m_logView->toPlainText();
}

void TerminalWidget::requestSend()
{
    if (!m_sendEnabled) {
        return;
    }

    QString error;
    const QByteArray payload = currentPayload(&error);
    if (!error.isEmpty()) {
        stopPeriodicSend();
        QMessageBox::warning(this, tr("无法发送"), error);
        return;
    }
    if (payload.isEmpty()) {
        stopPeriodicSend();
        QMessageBox::information(this, tr("无法发送"), tr("请先输入要发送的数据。"));
        return;
    }

    emit sendRequested(payload);
}

void TerminalWidget::updatePeriodicSend()
{
    const bool enabled = m_periodicCheck->isChecked() && m_sendEnabled;
    m_periodSpin->setEnabled(enabled);
    if (!enabled) {
        m_periodicTimer->stop();
        return;
    }

    QString error;
    const QByteArray payload = currentPayload(&error);
    if (payload.isEmpty()) {
        m_periodicCheck->setChecked(false);
        const QString message = error.isEmpty() ? tr("请先输入要周期发送的数据。") : error;
        QMessageBox::information(this, tr("无法启用周期发送"), message);
        return;
    }
    m_periodicTimer->start(m_periodSpin->value());
}

void TerminalWidget::updateInputHint()
{
    if (sendFormat() == DataFormat::Hex) {
        m_sendEditor->setPlaceholderText(tr("例如：01 03 00 10 00 02"));
        m_inputHintLabel->setText(tr("支持空格、逗号、冒号和 0x 前缀"));
    } else {
        m_sendEditor->setPlaceholderText(tr("输入要发送的文本（UTF-8）"));
        m_inputHintLabel->setText(tr("文本使用 UTF-8 编码"));
    }
}

void TerminalWidget::exportLog()
{
    const QString suggestedName = QStringLiteral("terminal-%1.txt")
                                      .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    const QString fileName = QFileDialog::getSaveFileName(
        this, tr("导出通信记录"), suggestedName, tr("文本文件 (*.txt);;所有文件 (*.*)"));
    if (fileName.isEmpty()) {
        return;
    }

    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("导出失败"), tr("无法写入文件：%1").arg(file.errorString()));
        return;
    }

    QTextStream stream(&file);
    stream.setEncoding(QStringConverter::Utf8);
    stream << plainTextLog();
    file.close();
    appendSystemMessage(tr("通信记录已导出到 %1").arg(QDir::toNativeSeparators(fileName)));
}

void TerminalWidget::addEntry(LogEntry entry)
{
    const QString renderedText = limitRenderedBlocks(formatEntry(entry));
    entry.renderedBlocks = renderedBlockCount(renderedText);
    const qsizetype entryBytes = entry.data.size()
        + entry.message.size() * static_cast<qsizetype>(sizeof(QChar)) + 256;
    int removedDocumentCharacters = 0;
    const int previousEntryCount = m_entries.size();
    while (!m_entries.isEmpty()
           && (m_entries.size() >= kMaximumLogEntries
               || m_logBytes + entryBytes > kMaximumStoredLogBytes
               || m_logBlocks + entry.renderedBlocks > kMaximumRenderedBlocks)) {
        const LogEntry &first = m_entries.constFirst();
        removedDocumentCharacters += first.renderedSpan;
        m_logBytes -= first.data.size()
            + first.message.size() * static_cast<qsizetype>(sizeof(QChar)) + 256;
        m_logBlocks -= first.renderedBlocks;
        m_entries.removeFirst();
    }

    if (removedDocumentCharacters > 0) {
        if (previousEntryCount > 0 && m_entries.isEmpty()) {
            m_logView->clear();
        } else {
            QTextCursor cursor(m_logView->document());
            cursor.setPosition(0);
            const int selectableCharacters = qMin(
                removedDocumentCharacters,
                qMax(0, m_logView->document()->characterCount() - 1));
            cursor.setPosition(selectableCharacters, QTextCursor::KeepAnchor);
            cursor.removeSelectedText();
        }
    }

    const bool hasPreviousEntry = !m_entries.isEmpty();
    const int charactersBefore = m_logView->document()->characterCount();
    m_logView->appendPlainText(renderedText);
    const int appendedCharacters = m_logView->document()->characterCount() - charactersBefore;
    if (hasPreviousEntry) {
        ++m_entries.last().renderedSpan; // separator inserted by appendPlainText()
    }
    entry.renderedSpan = qMax(0, appendedCharacters - (hasPreviousEntry ? 1 : 0));
    m_entries.append(std::move(entry));
    m_logBytes += entryBytes;
    m_logBlocks += m_entries.constLast().renderedBlocks;
    m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());
}

void TerminalWidget::rebuildLog()
{
    m_logBlocks = 0;
    for (LogEntry &entry : m_entries) {
        entry.renderedBlocks = renderedBlockCount(limitRenderedBlocks(formatEntry(entry)));
        m_logBlocks += entry.renderedBlocks;
    }
    while (!m_entries.isEmpty() && m_logBlocks > kMaximumRenderedBlocks) {
        const LogEntry &first = m_entries.constFirst();
        m_logBytes -= first.data.size()
            + first.message.size() * static_cast<qsizetype>(sizeof(QChar)) + 256;
        m_logBlocks -= first.renderedBlocks;
        m_entries.removeFirst();
    }

    m_logView->clear();
    for (int index = 0; index < m_entries.size(); ++index) {
        LogEntry &entry = m_entries[index];
        entry.renderedSpan = 0;
        const bool hasPreviousEntry = index > 0;
        const int charactersBefore = m_logView->document()->characterCount();
        m_logView->appendPlainText(limitRenderedBlocks(formatEntry(entry)));
        const int appendedCharacters = m_logView->document()->characterCount() - charactersBefore;
        if (hasPreviousEntry) {
            ++m_entries[index - 1].renderedSpan;
        }
        entry.renderedSpan = qMax(0, appendedCharacters - (hasPreviousEntry ? 1 : 0));
    }
    m_logView->verticalScrollBar()->setValue(m_logView->verticalScrollBar()->maximum());
}

QString TerminalWidget::formatEntry(const LogEntry &entry) const
{
    QString prefix;
    if (m_timestampCheck->isChecked()) {
        prefix = QStringLiteral("[%1] ").arg(entry.timestamp.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")));
    }

    switch (entry.type) {
    case EntryType::Received:
        prefix += QStringLiteral("[RX] ");
        prefix += receiveFormat() == DataFormat::Hex ? bytesToHex(entry.data) : entry.message;
        if (entry.originalDataSize > entry.data.size()) {
            prefix += tr("\n[该数据块共 %1 字节，仅保留前 %2 字节]")
                          .arg(entry.originalDataSize)
                          .arg(entry.data.size());
        }
        return prefix;
    case EntryType::Sent:
        prefix += QStringLiteral("[TX] ");
        prefix += entry.sentFormat == DataFormat::Hex ? bytesToHex(entry.data)
                                                       : bytesToText(entry.data);
        if (entry.originalDataSize > entry.data.size()) {
            prefix += tr("\n[该数据块共 %1 字节，仅保留前 %2 字节]")
                          .arg(entry.originalDataSize)
                          .arg(entry.data.size());
        }
        return prefix;
    case EntryType::System:
        prefix += QStringLiteral("[系统] ") + entry.message;
        if (entry.messageTruncated) {
            prefix += tr("\n[系统消息过长，显示已截断]");
        }
        return prefix;
    }
    return {};
}

TerminalWidget::DataFormat TerminalWidget::sendFormat() const
{
    return static_cast<DataFormat>(m_sendFormatCombo->currentData().toInt());
}

TerminalWidget::DataFormat TerminalWidget::receiveFormat() const
{
    return static_cast<DataFormat>(m_receiveFormatCombo->currentData().toInt());
}

} // namespace EngineerToolbox
