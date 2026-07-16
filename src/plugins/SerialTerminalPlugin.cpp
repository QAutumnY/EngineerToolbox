#include "plugins/SerialTerminalPlugin.h"

#include "tools/SerialTerminalTool.h"

namespace EngineerToolbox {

QString SerialTerminalPlugin::id() const
{
    return QStringLiteral("serial-terminal");
}

QString SerialTerminalPlugin::name() const
{
    return tr("串口终端");
}

QString SerialTerminalPlugin::category() const
{
    return tr("通信调试");
}

QString SerialTerminalPlugin::description() const
{
    return tr("串口文本/HEX 收发、周期发送与通信记录导出。");
}

QStringList SerialTerminalPlugin::keywords() const
{
    return {QStringLiteral("serial"), QStringLiteral("rs232"), QStringLiteral("rs485"),
            QStringLiteral("uart"), tr("串口助手")};
}

QWidget *SerialTerminalPlugin::createWidget(QWidget *parent)
{
    return new SerialTerminalTool(parent);
}

} // namespace EngineerToolbox
