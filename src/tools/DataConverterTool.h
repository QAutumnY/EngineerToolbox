#pragma once

#include "utils/DataCodec.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QPlainTextEdit;

namespace EngineerToolbox {

class DataConverterTool final : public QWidget
{
public:
    explicit DataConverterTool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setInputText(const QString &text);
    [[nodiscard]] QString inputText() const;
    [[nodiscard]] QString outputText() const;

    void setSourceFormat(DataCodec::Format format);
    void setTargetFormat(DataCodec::Format format);
    [[nodiscard]] DataCodec::Format sourceFormat() const noexcept;
    [[nodiscard]] DataCodec::Format targetFormat() const noexcept;

    // 可由主窗口、快捷键或测试直接调用。失败时返回 false 并给出中文错误。
    [[nodiscard]] bool convert(QString *errorMessage = nullptr);

private:
    void setStatus(const QString &message, bool success);
    static void populateFormats(QComboBox *comboBox);
    static void selectFormat(QComboBox *comboBox, DataCodec::Format format);

    QComboBox *m_sourceFormat = nullptr;
    QComboBox *m_targetFormat = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace EngineerToolbox
