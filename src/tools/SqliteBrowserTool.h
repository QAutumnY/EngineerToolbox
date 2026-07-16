#pragma once

#include <QString>
#include <QWidget>

class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSqlDatabase;
class QStandardItemModel;
class QTableView;

namespace EngineerToolbox {

class SqliteBrowserTool final : public QWidget
{
    Q_OBJECT

public:
    explicit SqliteBrowserTool(QWidget *parent = nullptr);
    ~SqliteBrowserTool() override;

    bool openDatabaseFile(const QString &filePath);
    bool executeSqlText(const QString &statement);
    [[nodiscard]] int resultRowCount() const;
    [[nodiscard]] QString resultText(int row, int column) const;
    [[nodiscard]] QString statusText() const;

private:
    void chooseAndOpenDatabase();
    void chooseAndCreateDatabase();
    bool openDatabase(const QString &filePath);
    void closeDatabase();
    void refreshTableList();
    void showSelectedTableStructure();
    void loadSelectedTableRows();
    bool executeSql();
    void clearResult();
    void setDatabaseUiEnabled(bool enabled);
    void setStatus(const QString &message, bool success);

    [[nodiscard]] QSqlDatabase database() const;
    [[nodiscard]] QString selectedTableName() const;
    [[nodiscard]] static QString quotedIdentifier(const QString &identifier);

    QString m_connectionName;
    QString m_databasePath;
    bool m_connectionRegistered = false;

    QLineEdit *m_pathEdit = nullptr;
    QPushButton *m_closeButton = nullptr;
    QPushButton *m_refreshButton = nullptr;
    QListWidget *m_tableList = nullptr;
    QTableView *m_structureView = nullptr;
    QStandardItemModel *m_structureModel = nullptr;
    QPlainTextEdit *m_sqlEdit = nullptr;
    QPushButton *m_executeButton = nullptr;
    QTableView *m_resultView = nullptr;
    QStandardItemModel *m_resultModel = nullptr;
    QLabel *m_resultSummary = nullptr;
    QLabel *m_statusLabel = nullptr;
};

} // namespace EngineerToolbox
