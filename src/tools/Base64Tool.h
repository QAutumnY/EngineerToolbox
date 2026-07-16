#pragma once

#include <QByteArray>
#include <QWidget>

class QComboBox;
class QGroupBox;
class QLabel;
class QPlainTextEdit;

namespace EngineerToolbox {

class Base64Tool final : public QWidget
{
public:
    enum class Operation {
        Encode,
        Decode,
    };

    enum class DataFormat {
        Utf8,
        Hex,
    };

    explicit Base64Tool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setInputText(const QString &text);
    [[nodiscard]] QString inputText() const;
    [[nodiscard]] QString outputText() const;

    void setOperation(Operation operation);
    void setDataFormat(DataFormat format);
    [[nodiscard]] Operation operation() const noexcept;
    [[nodiscard]] DataFormat dataFormat() const noexcept;

    [[nodiscard]] bool transform(QString *errorMessage = nullptr);

private:
    void updateInterfaceText();
    void clearResult();
    void setStatus(const QString &message, bool success);
    static bool decodeHex(const QString &source, QByteArray *result, QString *errorMessage);
    static bool decodeBase64(const QString &source, QByteArray *result, QString *errorMessage);
    static bool decodeUtf8(const QByteArray &source, QString *result, QString *errorMessage);
    static QString formatHex(const QByteArray &source);

    QComboBox *m_operation = nullptr;
    QComboBox *m_dataFormat = nullptr;
    QLabel *m_formatLabel = nullptr;
    QGroupBox *m_inputGroup = nullptr;
    QGroupBox *m_outputGroup = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QPlainTextEdit *m_output = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace EngineerToolbox
