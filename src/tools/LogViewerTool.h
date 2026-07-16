#pragma once

#include <QString>
#include <QVector>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTimer;

namespace EngineerToolbox {

class LogViewerTool final : public QWidget
{
    Q_OBJECT

public:
    explicit LogViewerTool(QWidget *parent = nullptr);

    bool loadLogFilePath(const QString &filePath);
    void setFilter(const QString &pattern, bool regularExpression = false,
                   bool caseSensitive = false);
    [[nodiscard]] qsizetype matchCount() const;
    [[nodiscard]] QString visibleText() const;

private:
    struct LogLine
    {
        qsizetype number = 0;
        QString text;
    };

    void chooseLogFile();
    void reloadLogFile();
    bool loadLogFile(const QString &filePath);
    void applyFilter();
    void clearFilter();
    void exportFilteredLines();
    void setStatus(const QString &message, bool success);
    void updateViewer();

    QString m_currentPath;
    QVector<LogLine> m_lines;
    QVector<qsizetype> m_filteredIndices;
    bool m_filtering = false;

    QLabel *m_pathLabel = nullptr;
    QPushButton *m_reloadButton = nullptr;
    QPushButton *m_exportButton = nullptr;
    QLineEdit *m_filterEdit = nullptr;
    QCheckBox *m_regexCheck = nullptr;
    QCheckBox *m_caseSensitiveCheck = nullptr;
    QLabel *m_matchLabel = nullptr;
    QPlainTextEdit *m_viewer = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTimer *m_filterTimer = nullptr;
};

} // namespace EngineerToolbox
