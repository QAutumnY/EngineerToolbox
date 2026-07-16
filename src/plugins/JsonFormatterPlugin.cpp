#include "plugins/JsonFormatterPlugin.h"

#include "tools/JsonFormatterTool.h"

namespace EngineerToolbox {

QString JsonFormatterPlugin::id() const
{
    return QStringLiteral("json-formatter");
}

QString JsonFormatterPlugin::name() const
{
    return tr("JSON 格式化");
}

QString JsonFormatterPlugin::category() const
{
    return tr("数据处理");
}

QString JsonFormatterPlugin::description() const
{
    return tr("校验、格式化或压缩 JSON 数据，并定位语法错误。");
}

QStringList JsonFormatterPlugin::keywords() const
{
    return {QStringLiteral("json"), tr("格式化"), tr("压缩"), tr("校验")};
}

QWidget *JsonFormatterPlugin::createWidget(QWidget *parent)
{
    return new JsonFormatterTool(parent);
}

} // namespace EngineerToolbox
