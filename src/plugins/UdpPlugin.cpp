#include "plugins/UdpPlugin.h"

#include "tools/UdpTool.h"

namespace EngineerToolbox {

QString UdpPlugin::id() const
{
    return QStringLiteral("udp-terminal");
}

QString UdpPlugin::name() const
{
    return tr("UDP 调试");
}

QString UdpPlugin::category() const
{
    return tr("通信调试");
}

QString UdpPlugin::description() const
{
    return tr("绑定本地端口，进行 UDP 文本或二进制数据报收发。");
}

QStringList UdpPlugin::keywords() const
{
    return {QStringLiteral("udp"), QStringLiteral("datagram"), tr("网络"), tr("数据报")};
}

QWidget *UdpPlugin::createWidget(QWidget *parent)
{
    return new UdpTool(parent);
}

} // namespace EngineerToolbox
