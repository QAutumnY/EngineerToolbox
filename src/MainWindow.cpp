#include "MainWindow.h"

#include <QAction>
#include <QActionGroup>
#include <QCoreApplication>
#include <QDir>
#include <QFrame>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QVBoxLayout>

namespace EngineerToolbox {

namespace {

QLabel *makeLabel(const QString &text, const char *objectName)
{
    auto *label = new QLabel(text);
    label->setObjectName(QString::fromLatin1(objectName));
    label->setWordWrap(true);
    return label;
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    loadToolPlugins();
    buildInterface();
    buildMenuBar();
    restoreSettings();

    if (!m_pluginManager.errors().isEmpty()) {
        statusBar()->showMessage(
            tr("已加载 %1 个工具插件，另有 %2 个插件未能加载。")
                .arg(m_registry.tools().size())
                .arg(m_pluginManager.errors().size()),
            10000);
    }
}

MainWindow::~MainWindow()
{
    saveSettings();

    m_pages.clear();
    QWidget *central = takeCentralWidget();
    delete central;
    m_toolStack = nullptr;
    m_welcomePage = nullptr;
    m_registry.clear();
    m_pluginManager.unloadAll();
}

void MainWindow::loadToolPlugins()
{
    const QString pluginDirectory = QDir(QCoreApplication::applicationDirPath())
                                        .filePath(QStringLiteral("tool-plugins"));
    m_pluginManager.loadFromDirectory(pluginDirectory, &m_registry);
}

void MainWindow::buildInterface()
{
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(tr("工程师工具箱"));
    setMinimumSize(820, 600);
    resize(1080, 720);

    auto *central = new QWidget(this);
    central->setObjectName(QStringLiteral("contentArea"));
    auto *contentLayout = new QVBoxLayout(central);
    contentLayout->setContentsMargins(34, 26, 34, 28);
    contentLayout->setSpacing(16);

    m_pageTitle = makeLabel(tr("欢迎使用"), "pageTitle");
    m_pageDescription = makeLabel(tr("从顶部菜单选择工具开始调试。"), "pageDescription");
    contentLayout->addWidget(m_pageTitle);
    contentLayout->addWidget(m_pageDescription);

    m_toolStack = new QStackedWidget(central);
    m_toolStack->setObjectName(QStringLiteral("toolStack"));
    m_welcomePage = createWelcomePage();
    m_toolStack->addWidget(m_welcomePage);
    contentLayout->addWidget(m_toolStack, 1);

    setCentralWidget(central);

    statusBar()->setSizeGripEnabled(false);
    statusBar()->showMessage(tr("就绪"));
    auto *versionLabel = new QLabel(
        tr("本地运行 · v%1").arg(QStringLiteral(ENGINEER_TOOLBOX_VERSION)), this);
    statusBar()->addPermanentWidget(versionLabel);
}

void MainWindow::buildMenuBar()
{
    auto *topMenu = menuBar();
    topMenu->setObjectName(QStringLiteral("mainMenuBar"));

    m_navigationGroup = new QActionGroup(this);
    m_navigationGroup->setExclusive(true);

    m_homeAction = topMenu->addAction(tr("首页"));
    m_homeAction->setCheckable(true);
    m_navigationGroup->addAction(m_homeAction);
    connect(m_homeAction, &QAction::triggered, this, &MainWindow::showWelcome);

    QHash<QString, QMenu *> categoryMenus;

    for (const auto &tool : m_registry.tools()) {
        auto *categoryMenu = categoryMenus.value(tool.category, nullptr);
        if (!categoryMenu) {
            categoryMenu = topMenu->addMenu(tool.category);
            categoryMenus.insert(tool.category, categoryMenu);
        }

        auto *action = categoryMenu->addAction(tool.name);
        action->setCheckable(true);
        action->setStatusTip(tool.description);
        action->setToolTip(tool.description);
        m_navigationGroup->addAction(action);
        m_toolActions.insert(tool.id, action);
        connect(action, &QAction::triggered, this, [this, id = tool.id] {
            showTool(id);
        });
    }

    m_homeAction->setChecked(true);
}

void MainWindow::showWelcome()
{
    m_pageTitle->setText(tr("欢迎使用"));
    m_pageDescription->setText(tr("从顶部菜单选择工具开始调试。"));
    m_toolStack->setCurrentWidget(m_welcomePage);
    m_homeAction->setChecked(true);
    statusBar()->showMessage(tr("首页"), 2000);

    QSettings settings;
    settings.remove(QStringLiteral("ui/lastTool"));
}

void MainWindow::showTool(const QString &id)
{
    const auto *tool = m_registry.find(id);
    if (!tool) {
        return;
    }

    QWidget *page = m_pages.value(id, nullptr);
    if (!page) {
        page = tool->factory(m_toolStack);
        if (!page) {
            statusBar()->showMessage(tr("插件未能创建工具页面：%1").arg(tool->name), 6000);
            return;
        }
        m_pages.insert(id, page);
        m_toolStack->addWidget(page);
    }

    m_pageTitle->setText(tool->name);
    m_pageDescription->setText(tool->description);
    m_toolStack->setCurrentWidget(page);
    if (auto *action = m_toolActions.value(id, nullptr)) {
        action->setChecked(true);
    }
    statusBar()->showMessage(tr("已打开：%1").arg(tool->name), 2500);

    QSettings settings;
    settings.setValue(QStringLiteral("ui/lastTool"), id);
}

QWidget *MainWindow::createWelcomePage()
{
    auto *page = new QFrame(m_toolStack);
    page->setObjectName(QStringLiteral("welcomeCard"));
    auto *layout = new QVBoxLayout(page);
    layout->setContentsMargins(34, 34, 34, 34);
    layout->setSpacing(14);

    auto *tag = makeLabel(
        tr("V%1 · 完全本地运行").arg(QStringLiteral(ENGINEER_TOOLBOX_VERSION)),
        "welcomeTag");
    auto *title = makeLabel(tr("把常用调试能力，放进一个原生工具箱"), "welcomeTitle");
    auto *body = makeLabel(
        tr("当前已加载 %1 个独立工具插件。所有报文均留在本机，不依赖云服务；"
           "新增兼容 DLL 后会自动加入顶部菜单。")
            .arg(m_registry.tools().size()),
        "welcomeBody");

    auto *hint = new QFrame(page);
    hint->setObjectName(QStringLiteral("welcomeHint"));
    auto *hintLayout = new QVBoxLayout(hint);
    hintLayout->setContentsMargins(18, 16, 18, 16);
    hintLayout->addWidget(makeLabel(tr("快速开始"), "hintTitle"));
    hintLayout->addWidget(makeLabel(
        tr("从顶部的“数据处理”或“通信调试”菜单选择所需工具。"),
        "hintBody"));

    layout->addWidget(tag, 0, Qt::AlignLeft);
    layout->addWidget(title);
    layout->addWidget(body);
    layout->addSpacing(8);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

void MainWindow::restoreSettings()
{
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("ui/geometry")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }

    const QString lastTool = settings.value(QStringLiteral("ui/lastTool")).toString();
    if (m_registry.find(lastTool)) {
        showTool(lastTool);
    } else {
        showWelcome();
    }
}

void MainWindow::saveSettings() const
{
    QSettings settings;
    settings.setValue(QStringLiteral("ui/geometry"), saveGeometry());
}

} // namespace EngineerToolbox
