#include "plugins/SqliteBrowserPlugin.h"

#include "tools/SqliteBrowserTool.h"

namespace EngineerToolbox {

QString SqliteBrowserPlugin::id() const
{
    return QStringLiteral("sqlite-browser");
}

QString SqliteBrowserPlugin::name() const
{
    return tr("SQLite 浏览器");
}

QString SqliteBrowserPlugin::category() const
{
    return tr("数据处理");
}

QString SqliteBrowserPlugin::description() const
{
    return tr("浏览 SQLite 表结构与数据，并执行查询或维护语句。");
}

QStringList SqliteBrowserPlugin::keywords() const
{
    return {QStringLiteral("sqlite"), QStringLiteral("sql"),
            QStringLiteral("database"), tr("数据库"), tr("表结构")};
}

QWidget *SqliteBrowserPlugin::createWidget(QWidget *parent)
{
    return new SqliteBrowserTool(parent);
}

} // namespace EngineerToolbox
