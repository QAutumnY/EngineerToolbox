#pragma once

#include <QWidget>

class QCheckBox;
class QComboBox;
class QLabel;
class QPlainTextEdit;
class QSpinBox;

namespace EngineerToolbox {

class UuidTool final : public QWidget
{
public:
    enum class Version {
        RandomV4,
    };

    explicit UuidTool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setGenerationCount(int count);
    void setUppercaseEnabled(bool enabled);
    void setBracesEnabled(bool enabled);
    void setHyphensEnabled(bool enabled);
    [[nodiscard]] int generationCount() const noexcept;
    [[nodiscard]] QString outputText() const;

    [[nodiscard]] bool generate(QString *errorMessage = nullptr);

private:
    void clearResult();
    void setStatus(const QString &message, bool success);
    [[nodiscard]] QString formatUuid(const QString &uuid) const;

    QComboBox *m_version = nullptr;
    QSpinBox *m_count = nullptr;
    QCheckBox *m_uppercase = nullptr;
    QCheckBox *m_braces = nullptr;
    QCheckBox *m_hyphens = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace EngineerToolbox
