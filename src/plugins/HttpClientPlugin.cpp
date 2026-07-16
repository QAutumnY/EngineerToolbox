#include "plugins/HttpClientPlugin.h"

#include "tools/HttpClientTool.h"

namespace EngineerToolbox {

QString HttpClientPlugin::id() const
{
    return QStringLiteral("http-client");
}

QString HttpClientPlugin::name() const
{
    return tr("HTTP 客户端");
}

QString HttpClientPlugin::category() const
{
    return tr("网络工具");
}

QString HttpClientPlugin::description() const
{
    return tr("发送 HTTP 请求并检查响应状态、响应头和正文。");
}

QStringList HttpClientPlugin::keywords() const
{
    return {QStringLiteral("http"), QStringLiteral("https"), QStringLiteral("rest"),
            QStringLiteral("api"), tr("接口调试")};
}

QWidget *HttpClientPlugin::createWidget(QWidget *parent)
{
    return new HttpClientTool(parent);
}

} // namespace EngineerToolbox
