#include "HelloToolPlugin.h"

#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

namespace EngineerToolbox {

QString HelloToolPlugin::id() const
{
    return QStringLiteral("hello-tool-plugin");
}

QString HelloToolPlugin::name() const
{
    return tr("Hello 插件");
}

QString HelloToolPlugin::category() const
{
    return tr("示例");
}

QString HelloToolPlugin::description() const
{
    return tr("用于验证外部工具 DLL 的最小示例。");
}

QStringList HelloToolPlugin::keywords() const
{
    return {QStringLiteral("hello"), QStringLiteral("plugin"), tr("示例")};
}

QWidget *HelloToolPlugin::createWidget(QWidget *parent)
{
    auto *page = new QWidget(parent);
    auto *layout = new QVBoxLayout(page);
    auto *message = new QLabel(tr("Hello，动态工具插件已成功加载。"), page);
    message->setWordWrap(true);
    layout->addWidget(message);
    layout->addStretch();
    return page;
}

} // namespace EngineerToolbox
