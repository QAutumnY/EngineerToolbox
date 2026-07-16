#include "tools/PingTool.h"

#include <QDateTime>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QTextDocument>
#include <QVBoxLayout>

namespace EngineerToolbox {

PingTool::PingTool(QWidget *parent)
    : QWidget(parent)
    , m_process(new QProcess(this))
    , m_hostEdit(new QLineEdit(QStringLiteral("127.0.0.1"), this))
    , m_countSpin(new QSpinBox(this))
    , m_timeoutSpin(new QSpinBox(this))
    , m_startButton(new QPushButton(tr("开始检测"), this))
    , m_stopButton(new QPushButton(tr("停止"), this))
    , m_statusLabel(new QLabel(tr("就绪"), this))
    , m_output(new QPlainTextEdit(this))
{
    setObjectName(QStringLiteral("pingTool"));
    m_hostEdit->setObjectName(QStringLiteral("pingHostEdit"));
    m_countSpin->setObjectName(QStringLiteral("pingCountSpin"));
    m_timeoutSpin->setObjectName(QStringLiteral("pingTimeoutSpin"));
    m_startButton->setObjectName(QStringLiteral("pingStartButton"));
    m_stopButton->setObjectName(QStringLiteral("pingStopButton"));
    m_statusLabel->setObjectName(QStringLiteral("pingStatusLabel"));
    m_output->setObjectName(QStringLiteral("pingOutput"));

    m_hostEdit->setClearButtonEnabled(true);
    m_hostEdit->setPlaceholderText(tr("主机名或 IP 地址"));
    m_countSpin->setRange(1, 100);
    m_countSpin->setValue(4);
    m_countSpin->setSuffix(tr(" 次"));
    m_timeoutSpin->setRange(100, 60000);
    m_timeoutSpin->setSingleStep(100);
    m_timeoutSpin->setValue(3000);
    m_timeoutSpin->setSuffix(tr(" 毫秒"));
    m_startButton->setProperty("primary", true);
    m_stopButton->setEnabled(false);
    m_output->setReadOnly(true);
    m_output->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_output->document()->setMaximumBlockCount(10000);

    auto *form = new QFormLayout;
    form->addRow(tr("目标主机："), m_hostEdit);
    form->addRow(tr("检测次数："), m_countSpin);
    form->addRow(tr("单次超时："), m_timeoutSpin);

    auto *settingsGroup = new QGroupBox(tr("Ping 参数"), this);
    settingsGroup->setLayout(form);

    auto *actions = new QHBoxLayout;
    actions->addWidget(m_startButton);
    actions->addWidget(m_stopButton);
    actions->addWidget(new QLabel(tr("状态："), this));
    actions->addWidget(m_statusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    layout->addWidget(settingsGroup);
    layout->addLayout(actions);
    layout->addWidget(m_output, 1);

    m_process->setProcessChannelMode(QProcess::MergedChannels);

    connect(m_startButton, &QPushButton::clicked, this, &PingTool::startPing);
    connect(m_stopButton, &QPushButton::clicked, this, &PingTool::stopPing);
    connect(m_hostEdit, &QLineEdit::returnPressed, this, &PingTool::startPing);
    connect(m_process, &QProcess::readyReadStandardOutput,
            this, &PingTool::appendProcessOutput);
    connect(m_process, &QProcess::finished, this,
            [this](int exitCode, QProcess::ExitStatus exitStatus) {
                appendProcessOutput();
                setRunning(false);
                if (m_stopRequested) {
                    m_stopRequested = false;
                    m_statusLabel->setText(tr("检测已停止"));
                } else if (exitStatus == QProcess::CrashExit) {
                    m_statusLabel->setText(tr("检测已中止"));
                } else if (exitCode == 0) {
                    m_statusLabel->setText(tr("检测完成，目标可达"));
                } else {
                    m_statusLabel->setText(tr("检测完成，目标不可达或存在丢包"));
                }
            });
    connect(m_process, &QProcess::errorOccurred, this,
            [this](QProcess::ProcessError error) {
                if (error == QProcess::FailedToStart) {
                    m_output->appendPlainText(tr("无法启动系统 ping 命令：%1")
                                                  .arg(m_process->errorString()));
                    m_statusLabel->setText(tr("启动失败"));
                    setRunning(false);
                }
            });
}

PingTool::~PingTool()
{
    if (m_process->state() != QProcess::NotRunning) {
        m_process->kill();
        m_process->waitForFinished(500);
    }
}

void PingTool::startPing()
{
    if (m_process->state() != QProcess::NotRunning) {
        return;
    }

    const QString host = m_hostEdit->text().trimmed();
    if (host.isEmpty() || host.startsWith(QLatin1Char('-'))) {
        m_statusLabel->setText(tr("请输入有效的目标主机"));
        m_hostEdit->setFocus();
        return;
    }

    m_hostEdit->setText(host);
    m_output->clear();
    m_output->appendPlainText(
        tr("[%1] 开始检测 %2")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")), host));
    m_stopRequested = false;
    setRunning(true);
    m_statusLabel->setText(tr("正在检测…"));
    m_process->start(QStringLiteral("ping"), pingArguments(host));
}

void PingTool::stopPing()
{
    if (m_process->state() == QProcess::NotRunning) {
        return;
    }

    m_statusLabel->setText(tr("正在停止…"));
    m_stopRequested = true;
    // ping 不维护需要优雅关闭的会话；直接终止也避免残留后台进程。
    m_process->kill();
}

void PingTool::appendProcessOutput()
{
    const QByteArray bytes = m_process->readAllStandardOutput();
    if (bytes.isEmpty()) {
        return;
    }

    QString text = QString::fromLocal8Bit(bytes);
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    if (text.endsWith(QLatin1Char('\n'))) {
        text.chop(1);
    }
    if (!text.isEmpty()) {
        m_output->appendPlainText(text);
    }
}

void PingTool::setRunning(bool running)
{
    m_hostEdit->setEnabled(!running);
    m_countSpin->setEnabled(!running);
    m_timeoutSpin->setEnabled(!running);
    m_startButton->setEnabled(!running);
    m_stopButton->setEnabled(running);
}

QStringList PingTool::pingArguments(const QString &host) const
{
#if defined(Q_OS_WIN)
    return {QStringLiteral("-n"), QString::number(m_countSpin->value()),
            QStringLiteral("-w"), QString::number(m_timeoutSpin->value()), host};
#elif defined(Q_OS_MACOS)
    return {QStringLiteral("-c"), QString::number(m_countSpin->value()),
            QStringLiteral("-W"), QString::number(m_timeoutSpin->value()), host};
#else
    const int timeoutSeconds = qMax(1, (m_timeoutSpin->value() + 999) / 1000);
    return {QStringLiteral("-c"), QString::number(m_countSpin->value()),
            QStringLiteral("-W"), QString::number(timeoutSeconds), host};
#endif
}

} // namespace EngineerToolbox
