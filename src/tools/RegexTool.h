#pragma once

#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QTableWidget;

namespace EngineerToolbox {

class RegexTool final : public QWidget
{
public:
    explicit RegexTool(QWidget *parent = nullptr);

    [[nodiscard]] static QString toolId();
    [[nodiscard]] QString title() const;

    void setPattern(const QString &pattern);
    void setInputText(const QString &text);
    void setMultilineEnabled(bool enabled);
    void setCaseInsensitiveEnabled(bool enabled);
    [[nodiscard]] QString pattern() const;
    [[nodiscard]] QString inputText() const;
    [[nodiscard]] int resultCount() const noexcept;

    [[nodiscard]] bool runMatch(QString *errorMessage = nullptr);

private:
    void clearResults();
    void setStatus(const QString &message, bool success);
    [[nodiscard]] QString resultsAsTsv() const;

    QLineEdit *m_pattern = nullptr;
    QCheckBox *m_multiline = nullptr;
    QCheckBox *m_caseInsensitive = nullptr;
    QPlainTextEdit *m_input = nullptr;
    QTableWidget *m_results = nullptr;
    QLabel *m_status = nullptr;
};

} // namespace EngineerToolbox
