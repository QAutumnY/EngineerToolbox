#include "plugins/UuidPlugin.h"

#include "tools/UuidTool.h"

namespace EngineerToolbox {

QString UuidPlugin::id() const
{
    return QStringLiteral("uuid");
}

QString UuidPlugin::name() const
{
    return tr("UUID 生成器");
}

QString UuidPlugin::category() const
{
    return tr("开发工具");
}

QString UuidPlugin::description() const
{
    return tr("批量生成随机 UUID v4，并控制大小写、花括号与连字符格式。");
}

QStringList UuidPlugin::keywords() const
{
    return {QStringLiteral("uuid"), QStringLiteral("guid"), QStringLiteral("v4"),
            tr("随机"), tr("唯一标识")};
}

QWidget *UuidPlugin::createWidget(QWidget *parent)
{
    return new UuidTool(parent);
}

} // namespace EngineerToolbox
