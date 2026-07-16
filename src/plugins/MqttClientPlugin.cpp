#include "plugins/MqttClientPlugin.h"

#include "tools/MqttClientTool.h"

namespace EngineerToolbox {

QString MqttClientPlugin::id() const
{
    return QStringLiteral("mqtt-client");
}

QString MqttClientPlugin::name() const
{
    return tr("MQTT 客户端");
}

QString MqttClientPlugin::category() const
{
    return tr("通信调试");
}

QString MqttClientPlugin::description() const
{
    return tr("连接 MQTT 3.1.1 Broker，订阅主题并发布 QoS 0 消息。");
}

QStringList MqttClientPlugin::keywords() const
{
    return {QStringLiteral("mqtt"), QStringLiteral("broker"),
            QStringLiteral("publish"), QStringLiteral("subscribe"), tr("物联网")};
}

QWidget *MqttClientPlugin::createWidget(QWidget *parent)
{
    return new MqttClientTool(parent);
}

} // namespace EngineerToolbox
