#include "plugins/DataConverterPlugin.h"

#include "tools/DataConverterTool.h"

namespace EngineerToolbox {

QString DataConverterPlugin::id() const
{
    return QStringLiteral("data-converter");
}

QString DataConverterPlugin::name() const
{
    return tr("数据转换");
}

QString DataConverterPlugin::category() const
{
    return tr("数据处理");
}

QString DataConverterPlugin::description() const
{
    return tr("在 HEX、UTF-8 与十进制字节之间可靠转换。");
}

QStringList DataConverterPlugin::keywords() const
{
    return {QStringLiteral("hex"), QStringLiteral("ascii"), QStringLiteral("utf8"),
            tr("十六进制"), tr("字节"), tr("大小端")};
}

QWidget *DataConverterPlugin::createWidget(QWidget *parent)
{
    return new DataConverterTool(parent);
}

} // namespace EngineerToolbox
