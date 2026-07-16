#include "core/ToolRegistry.h"

#include <utility>

namespace EngineerToolbox {

void ToolRegistry::registerTool(ToolDescriptor descriptor)
{
    if (descriptor.id.trimmed().isEmpty() || !descriptor.factory || find(descriptor.id)) {
        return;
    }

    m_tools.push_back(std::move(descriptor));
}

void ToolRegistry::clear()
{
    m_tools.clear();
}

const QVector<ToolDescriptor> &ToolRegistry::tools() const
{
    return m_tools;
}

const ToolDescriptor *ToolRegistry::find(const QString &id) const
{
    for (const auto &tool : m_tools) {
        if (tool.id == id) {
            return &tool;
        }
    }
    return nullptr;
}

bool ToolRegistry::matches(const ToolDescriptor &tool, const QString &query) const
{
    const QString needle = query.trimmed();
    if (needle.isEmpty()) {
        return true;
    }

    if (tool.name.contains(needle, Qt::CaseInsensitive)
        || tool.category.contains(needle, Qt::CaseInsensitive)
        || tool.description.contains(needle, Qt::CaseInsensitive)) {
        return true;
    }

    for (const auto &keyword : tool.keywords) {
        if (keyword.contains(needle, Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

} // namespace EngineerToolbox
