#pragma once

#include "sdk/IToolPlugin.h"

#include <QObject>

namespace EngineerToolbox {

class SerialTerminalPlugin final : public QObject, public IToolPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID EngineerToolbox_IToolPlugin_iid)
    Q_INTERFACES(EngineerToolbox::IToolPlugin)

public:
    [[nodiscard]] QString id() const override;
    [[nodiscard]] QString name() const override;
    [[nodiscard]] QString category() const override;
    [[nodiscard]] QString description() const override;
    [[nodiscard]] QStringList keywords() const override;
    [[nodiscard]] QWidget *createWidget(QWidget *parent) override;
};

} // namespace EngineerToolbox
