#include "plugins/Base64Plugin.h"

#include "tools/Base64Tool.h"

namespace EngineerToolbox {

QString Base64Plugin::id() const
{
    return QStringLiteral("base64");
}

QString Base64Plugin::name() const
{
    return tr("Base64 编解码");
}

QString Base64Plugin::category() const
{
    return tr("数据处理");
}

QString Base64Plugin::description() const
{
    return tr("在 UTF-8、HEX 字节与标准 Base64 之间严格转换。");
}

QStringList Base64Plugin::keywords() const
{
    return {QStringLiteral("base64"), QStringLiteral("utf8"), QStringLiteral("hex"),
            tr("编码"), tr("解码")};
}

QWidget *Base64Plugin::createWidget(QWidget *parent)
{
    return new Base64Tool(parent);
}

} // namespace EngineerToolbox
