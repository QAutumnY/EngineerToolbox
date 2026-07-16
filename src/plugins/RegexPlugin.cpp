#include "plugins/RegexPlugin.h"

#include "tools/RegexTool.h"

namespace EngineerToolbox {

QString RegexPlugin::id() const
{
    return QStringLiteral("regex");
}

QString RegexPlugin::name() const
{
    return tr("正则表达式");
}

QString RegexPlugin::category() const
{
    return tr("开发工具");
}

QString RegexPlugin::description() const
{
    return tr("测试正则表达式，查看匹配位置、完整内容与捕获组。");
}

QStringList RegexPlugin::keywords() const
{
    return {QStringLiteral("regex"), QStringLiteral("regexp"),
            tr("正则"), tr("匹配"), tr("捕获组")};
}

QWidget *RegexPlugin::createWidget(QWidget *parent)
{
    return new RegexTool(parent);
}

} // namespace EngineerToolbox
