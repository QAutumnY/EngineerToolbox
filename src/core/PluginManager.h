#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

class QPluginLoader;

namespace EngineerToolbox {

class ToolRegistry;

class PluginManager final
{
public:
    PluginManager() = default;
    ~PluginManager();

    PluginManager(const PluginManager &) = delete;
    PluginManager &operator=(const PluginManager &) = delete;

    int loadFromDirectory(const QString &directoryPath, ToolRegistry *registry);
    void unloadAll();

    [[nodiscard]] const QStringList &errors() const noexcept;
    [[nodiscard]] const QStringList &loadedFiles() const noexcept;

private:
    QVector<QPluginLoader *> m_loaders;
    QStringList m_errors;
    QStringList m_loadedFiles;
};

} // namespace EngineerToolbox
