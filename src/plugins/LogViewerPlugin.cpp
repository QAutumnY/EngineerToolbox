#include "plugins/LogViewerPlugin.h"

#include "tools/LogViewerTool.h"

namespace EngineerToolbox {

QString LogViewerPlugin::id() const
{
    return QStringLiteral("log-viewer");
}

QString LogViewerPlugin::name() const
{
    return tr("日志查看器");
}

QString LogViewerPlugin::category() const
{
    return tr("诊断分析");
}

QString LogViewerPlugin::description() const
{
    return tr("打开文本日志，按文本或正则表达式筛选并导出匹配结果。");
}

QStringList LogViewerPlugin::keywords() const
{
    return {QStringLiteral("log"), QStringLiteral("regex"),
            QStringLiteral("trace"), tr("日志"), tr("过滤")};
}

QWidget *LogViewerPlugin::createWidget(QWidget *parent)
{
    return new LogViewerTool(parent);
}

} // namespace EngineerToolbox
