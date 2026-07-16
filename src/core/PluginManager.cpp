#include "core/PluginManager.h"

#include "core/ToolRegistry.h"
#include "sdk/IToolPlugin.h"

#include <QDir>
#include <QFileInfo>
#include <QLibrary>
#include <QPluginLoader>

namespace EngineerToolbox {

PluginManager::~PluginManager()
{
    unloadAll();
}

int PluginManager::loadFromDirectory(const QString &directoryPath, ToolRegistry *registry)
{
    m_errors.clear();

    if (!m_loaders.isEmpty()) {
        m_errors.append(QStringLiteral("工具插件已加载；当前版本不支持运行时重新加载。"));
        return m_loaders.size();
    }
    m_loadedFiles.clear();

    if (!registry) {
        m_errors.append(QStringLiteral("插件加载失败：工具注册表不可用。"));
        return 0;
    }

    QDir directory(directoryPath);
    if (!directory.exists()) {
        m_errors.append(QStringLiteral("插件目录不存在：%1")
                            .arg(QDir::toNativeSeparators(directoryPath)));
        return 0;
    }

    const QFileInfoList files = directory.entryInfoList(
        QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
    int loadedCount = 0;
    for (const QFileInfo &file : files) {
        if (!QLibrary::isLibrary(file.absoluteFilePath())) {
            continue;
        }

        auto *loader = new QPluginLoader(file.absoluteFilePath());
        QObject *instance = loader->instance();
        if (!instance) {
            m_errors.append(QStringLiteral("%1：%2").arg(file.fileName(), loader->errorString()));
            delete loader;
            continue;
        }

        auto *plugin = qobject_cast<IToolPlugin *>(instance);
        if (!plugin) {
            m_errors.append(QStringLiteral("%1：不是兼容的工程师工具箱插件。")
                                .arg(file.fileName()));
            loader->unload();
            delete loader;
            continue;
        }

        const QString id = plugin->id().trimmed();
        const QString name = plugin->name().trimmed();
        const QString category = plugin->category().trimmed();
        if (id.isEmpty() || name.isEmpty() || category.isEmpty()) {
            m_errors.append(QStringLiteral("%1：插件 id、名称或分类为空。")
                                .arg(file.fileName()));
            loader->unload();
            delete loader;
            continue;
        }
        if (registry->find(id)) {
            m_errors.append(QStringLiteral("%1：工具 id“%2”重复，已跳过。")
                                .arg(file.fileName(), id));
            loader->unload();
            delete loader;
            continue;
        }

        registry->registerTool({
            id,
            name,
            category,
            plugin->description(),
            plugin->keywords(),
            [plugin](QWidget *parent) { return plugin->createWidget(parent); }});
        m_loaders.append(loader);
        m_loadedFiles.append(file.absoluteFilePath());
        ++loadedCount;
    }
    return loadedCount;
}

void PluginManager::unloadAll()
{
    for (QPluginLoader *loader : m_loaders) {
        if (loader->isLoaded() && !loader->unload()) {
            m_errors.append(QStringLiteral("%1：卸载失败：%2")
                                .arg(QFileInfo(loader->fileName()).fileName(),
                                     loader->errorString()));
        }
        delete loader;
    }
    m_loaders.clear();
    m_loadedFiles.clear();
}

const QStringList &PluginManager::errors() const noexcept
{
    return m_errors;
}

const QStringList &PluginManager::loadedFiles() const noexcept
{
    return m_loadedFiles;
}

} // namespace EngineerToolbox
