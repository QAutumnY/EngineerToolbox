#pragma once

#include <QWidget>

class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QProcess;
class QPushButton;
class QSpinBox;

namespace EngineerToolbox {

class PingTool final : public QWidget
{
    Q_OBJECT

public:
    explicit PingTool(QWidget *parent = nullptr);
    ~PingTool() override;

private:
    void startPing();
    void stopPing();
    void appendProcessOutput();
    void setRunning(bool running);
    [[nodiscard]] QStringList pingArguments(const QString &host) const;

    QProcess *m_process = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QSpinBox *m_countSpin = nullptr;
    QSpinBox *m_timeoutSpin = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_stopButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPlainTextEdit *m_output = nullptr;
    bool m_stopRequested = false;
};

} // namespace EngineerToolbox
