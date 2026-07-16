#pragma once

#include "core/PluginManager.h"
#include "core/ToolRegistry.h"

#include <QHash>
#include <QMainWindow>

class QAction;
class QActionGroup;
class QLabel;
class QStackedWidget;
class QWidget;

namespace EngineerToolbox {

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private:
    void loadToolPlugins();
    void buildInterface();
    void buildMenuBar();
    void showWelcome();
    void showTool(const QString &id);
    QWidget *createWelcomePage();
    void restoreSettings();
    void saveSettings() const;

    PluginManager m_pluginManager;
    ToolRegistry m_registry;
    QStackedWidget *m_toolStack = nullptr;
    QLabel *m_pageTitle = nullptr;
    QLabel *m_pageDescription = nullptr;
    QWidget *m_welcomePage = nullptr;
    QAction *m_homeAction = nullptr;
    QActionGroup *m_navigationGroup = nullptr;
    QHash<QString, QAction *> m_toolActions;
    QHash<QString, QWidget *> m_pages;
};

} // namespace EngineerToolbox
