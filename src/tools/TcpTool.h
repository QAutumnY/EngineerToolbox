#pragma once

#include <QWidget>

namespace EngineerToolbox {

class TcpClientTool;
class TcpServerTool;

class TcpTool final : public QWidget
{
    Q_OBJECT

public:
    explicit TcpTool(QWidget *parent = nullptr);

    [[nodiscard]] TcpClientTool *clientTool() const;
    [[nodiscard]] TcpServerTool *serverTool() const;

private:
    TcpClientTool *m_clientTool = nullptr;
    TcpServerTool *m_serverTool = nullptr;
};

} // namespace EngineerToolbox
