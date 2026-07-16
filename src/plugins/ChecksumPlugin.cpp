#include "plugins/ChecksumPlugin.h"

#include "tools/ChecksumTool.h"

namespace EngineerToolbox {

QString ChecksumPlugin::id() const
{
    return QStringLiteral("checksum");
}

QString ChecksumPlugin::name() const
{
    return tr("CRC 与校验");
}

QString ChecksumPlugin::category() const
{
    return tr("数据处理");
}

QString ChecksumPlugin::description() const
{
    return tr("计算常见 CRC、异或校验与累加和。");
}

QStringList ChecksumPlugin::keywords() const
{
    return {QStringLiteral("crc16"), QStringLiteral("crc32"), QStringLiteral("modbus"),
            QStringLiteral("ccitt"), tr("校验和")};
}

QWidget *ChecksumPlugin::createWidget(QWidget *parent)
{
    return new ChecksumTool(parent);
}

} // namespace EngineerToolbox
