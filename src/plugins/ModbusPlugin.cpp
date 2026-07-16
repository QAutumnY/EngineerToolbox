#include "plugins/ModbusPlugin.h"

#include "tools/ModbusTool.h"

namespace EngineerToolbox {

QString ModbusPlugin::id() const
{
    return QStringLiteral("modbus");
}

QString ModbusPlugin::name() const
{
    return tr("Modbus 调试");
}

QString ModbusPlugin::category() const
{
    return tr("通信调试");
}

QString ModbusPlugin::description() const
{
    return tr("通过 Modbus TCP 或 RTU 读取、写入线圈与寄存器。");
}

QStringList ModbusPlugin::keywords() const
{
    return {QStringLiteral("modbus"), QStringLiteral("rtu"), QStringLiteral("tcp"),
            QStringLiteral("plc"), tr("寄存器"), tr("线圈")};
}

QWidget *ModbusPlugin::createWidget(QWidget *parent)
{
    return new ModbusTool(parent);
}

} // namespace EngineerToolbox
