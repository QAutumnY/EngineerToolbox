#pragma once

#include <QString>
#include <QStringList>
#include <QtPlugin>

class QWidget;

namespace EngineerToolbox {

// Stable v1 contract between the host and one tool DLL. Plugins must be built
// with a binary-compatible Qt/MSVC toolchain because QWidget crosses the ABI.
class IToolPlugin
{
public:
    virtual ~IToolPlugin() = default;

    [[nodiscard]] virtual QString id() const = 0;
    [[nodiscard]] virtual QString name() const = 0;
    [[nodiscard]] virtual QString category() const = 0;
    [[nodiscard]] virtual QString description() const = 0;
    [[nodiscard]] virtual QStringList keywords() const = 0;
    [[nodiscard]] virtual QWidget *createWidget(QWidget *parent) = 0;
};

} // namespace EngineerToolbox

#define EngineerToolbox_IToolPlugin_iid "local.engineertoolbox.IToolPlugin/1.0"
Q_DECLARE_INTERFACE(EngineerToolbox::IToolPlugin, EngineerToolbox_IToolPlugin_iid)
