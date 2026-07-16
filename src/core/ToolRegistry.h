#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

#include <functional>

class QWidget;

namespace EngineerToolbox {

struct ToolDescriptor
{
    QString id;
    QString name;
    QString category;
    QString description;
    QStringList keywords;
    std::function<QWidget *(QWidget *)> factory;
};

class ToolRegistry
{
public:
    void registerTool(ToolDescriptor descriptor);
    void clear();

    const QVector<ToolDescriptor> &tools() const;
    const ToolDescriptor *find(const QString &id) const;
    bool matches(const ToolDescriptor &tool, const QString &query) const;

private:
    QVector<ToolDescriptor> m_tools;
};

} // namespace EngineerToolbox
