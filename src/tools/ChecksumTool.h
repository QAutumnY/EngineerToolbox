#pragma once

#include "utils/Checksum.h"
#include "utils/DataCodec.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;

namespace EngineerToolbox {

class ChecksumTool final : public QWidget
{
public:
    explicit ChecksumTool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setInputText(const QString &text);
    [[nodiscard]] QString inputText() const;
    void setInputFormat(DataCodec::Format format);
    [[nodiscard]] DataCodec::Format inputFormat() const noexcept;

    void setAlgorithm(Checksum::Algorithm algorithm);
    [[nodiscard]] Checksum::Algorithm algorithm() const noexcept;

    [[nodiscard]] bool calculate(QString *errorMessage = nullptr);
    [[nodiscard]] bool hasResult() const noexcept;
    [[nodiscard]] quint32 resultValue() const noexcept;
    [[nodiscard]] QString resultText() const;

private:
    void setStatus(const QString &message, bool success);
    void updateAlgorithmDescription();
    static void selectData(QComboBox *comboBox, int value);

    QComboBox *m_inputFormat = nullptr;
    QComboBox *m_algorithm = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QLineEdit *m_result = nullptr;
    QLabel *m_algorithmDescription = nullptr;
    QLabel *m_status = nullptr;
    quint32 m_resultValue = 0;
    bool m_hasResult = false;
};

} // namespace EngineerToolbox
