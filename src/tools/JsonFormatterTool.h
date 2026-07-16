#pragma once

#include "utils/JsonFormatter.h"

#include <QWidget>

class QLabel;
class QPlainTextEdit;

namespace EngineerToolbox {

class JsonFormatterTool final : public QWidget
{
public:
    explicit JsonFormatterTool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setInputText(const QString &text);
    [[nodiscard]] QString inputText() const;
    [[nodiscard]] QString outputText() const;

    [[nodiscard]] bool format(QString *errorMessage = nullptr);
    [[nodiscard]] bool minify(QString *errorMessage = nullptr);
    [[nodiscard]] bool validate(QString *errorMessage = nullptr);

private:
    [[nodiscard]] bool applyOutput(const JsonFormatter::Result &result,
                                   const QString &successMessage,
                                   QString *errorMessage);
    [[nodiscard]] bool applyValidation(const JsonFormatter::Result &result,
                                       QString *errorMessage);
    void setStatus(const QString &message, bool success);

    QPlainTextEdit *m_input = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace EngineerToolbox
