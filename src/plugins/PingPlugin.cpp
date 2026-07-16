#include "plugins/PingPlugin.h"

#include "tools/PingTool.h"

namespace EngineerToolbox {

QString PingPlugin::id() const
{
    return QStringLiteral("ping");
}

QString PingPlugin::name() const
{
    return tr("Ping 检测");
}

QString PingPlugin::category() const
{
    return tr("网络工具");
}

QString PingPlugin::description() const
{
    return tr("异步检测主机连通性、响应时间和丢包情况。");
}

QStringList PingPlugin::keywords() const
{
    return {QStringLiteral("ping"), QStringLiteral("icmp"), tr("连通性"), tr("延迟")};
}

QWidget *PingPlugin::createWidget(QWidget *parent)
{
    return new PingTool(parent);
}

} // namespace EngineerToolbox
