#include "tools/TcpTool.h"

#include "tools/TcpClientTool.h"
#include "tools/TcpServerTool.h"

#include <QTabWidget>
#include <QVBoxLayout>

namespace EngineerToolbox {

TcpTool::TcpTool(QWidget *parent)
    : QWidget(parent)
    , m_clientTool(new TcpClientTool(this))
    , m_serverTool(new TcpServerTool(this))
{
    setObjectName(QStringLiteral("tcpTool"));
    auto *tabs = new QTabWidget(this);
    tabs->setObjectName(QStringLiteral("tcpModeTabs"));
    tabs->addTab(m_clientTool, tr("客户端"));
    tabs->addTab(m_serverTool, tr("服务端"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(tabs);
}

TcpClientTool *TcpTool::clientTool() const
{
    return m_clientTool;
}

TcpServerTool *TcpTool::serverTool() const
{
    return m_serverTool;
}

} // namespace EngineerToolbox
