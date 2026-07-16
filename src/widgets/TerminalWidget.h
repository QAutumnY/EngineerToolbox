#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QList>
#include <QStringConverter>
#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTimer;

namespace EngineerToolbox {

class TerminalWidget final : public QWidget
{
    Q_OBJECT

public:
    enum class DataFormat {
        Text,
        Hex
    };

    explicit TerminalWidget(QWidget *parent = nullptr);

    void appendReceived(const QByteArray &payload);
    void appendReceivedDatagram(const QByteArray &payload);
    void appendSent(const QByteArray &payload);
    void appendSystemMessage(const QString &message);

    void setSendEnabled(bool enabled);
    bool isSendEnabled() const;
    void stopPeriodicSend();

    QByteArray currentPayload(QString *errorMessage = nullptr) const;
    QString plainTextLog() const;

signals:
    void sendRequested(const QByteArray &payload);

private:
    enum class EntryType {
        Received,
        Sent,
        System
    };

    struct LogEntry {
        QDateTime timestamp;
        EntryType type = EntryType::System;
        QByteArray data;
        QString message;
        DataFormat sentFormat = DataFormat::Text;
        qsizetype originalDataSize = 0;
        bool messageTruncated = false;
        int renderedSpan = 0;
        int renderedBlocks = 0;
    };

    void requestSend();
    void updatePeriodicSend();
    void updateInputHint();
    void exportLog();
    void addEntry(LogEntry entry);
    void rebuildLog();
    QString formatEntry(const LogEntry &entry) const;
    DataFormat sendFormat() const;
    DataFormat receiveFormat() const;

    QPlainTextEdit *m_logView = nullptr;
    QPlainTextEdit *m_sendEditor = nullptr;
    QComboBox *m_sendFormatCombo = nullptr;
    QComboBox *m_receiveFormatCombo = nullptr;
    QCheckBox *m_timestampCheck = nullptr;
    QCheckBox *m_periodicCheck = nullptr;
    QSpinBox *m_periodSpin = nullptr;
    QPushButton *m_sendButton = nullptr;
    QLabel *m_inputHintLabel = nullptr;
    QTimer *m_periodicTimer = nullptr;
    QList<LogEntry> m_entries;
    qsizetype m_logBytes = 0;
    int m_logBlocks = 0;
    QStringDecoder m_receiveDecoder{QStringDecoder::Utf8};
    bool m_sendEnabled = false;
};

} // namespace EngineerToolbox
