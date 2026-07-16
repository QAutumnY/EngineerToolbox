#include "plugins/TcpClientPlugin.h"

#include "tools/TcpTool.h"

namespace EngineerToolbox {

QString TcpClientPlugin::id() const
{
    return QStringLiteral("tcp-client");
}

QString TcpClientPlugin::name() const
{
    return tr("TCP 调试");
}

QString TcpClientPlugin::category() const
{
    return tr("通信调试");
}

QString TcpClientPlugin::description() const
{
    return tr("作为 TCP 客户端或服务端进行文本与二进制报文调试。");
}

QStringList TcpClientPlugin::keywords() const
{
    return {QStringLiteral("tcp"), QStringLiteral("socket"), tr("网络"), tr("客户端"),
            tr("服务端"), QStringLiteral("server")};
}

QWidget *TcpClientPlugin::createWidget(QWidget *parent)
{
    return new TcpTool(parent);
}

} // namespace EngineerToolbox
