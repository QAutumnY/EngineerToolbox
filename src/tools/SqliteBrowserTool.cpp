#include "tools/SqliteBrowserTool.h"

#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QDir>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QStandardItemModel>
#include <QTableView>
#include <QTabWidget>
#include <QUuid>
#include <QVBoxLayout>
#include <QVariant>

#include <utility>

namespace EngineerToolbox {
namespace {

constexpr int kMaximumDisplayedRows = 5000;
constexpr int kMaximumDisplayedColumns = 256;
constexpr qsizetype kMaximumDisplayedCells = 100000;
constexpr qsizetype kMaximumCellCharacters = 16 * 1024;
constexpr qsizetype kMaximumBlobPreviewBytes = 256;
constexpr qsizetype kMaximumResultCharacters = 8 * 1024 * 1024;

QStandardItem *readOnlyItem(const QString &text)
{
    auto *item = new QStandardItem(text);
    item->setEditable(false);
    return item;
}

QString displayValue(const QVariant &value)
{
    if (value.isNull()) {
        return QStringLiteral("<NULL>");
    }
    if (value.metaType().id() == QMetaType::QByteArray) {
        const QByteArray bytes = value.toByteArray();
        const QByteArray visible = bytes.first(qMin(bytes.size(), kMaximumBlobPreviewBytes));
        QString result = QString::fromLatin1(visible.toHex(' ').toUpper());
        if (visible.size() != bytes.size()) {
            result += QStringLiteral(" … [BLOB 共 %1 字节，仅预览前 %2 字节]")
                          .arg(bytes.size())
                          .arg(visible.size());
        }
        return result;
    }
    const QString text = value.toString();
    if (text.size() <= kMaximumCellCharacters) {
        return text;
    }
    return text.first(kMaximumCellCharacters)
           + QStringLiteral(" … [字段共 %1 字符，显示已截断]").arg(text.size());
}

} // namespace

SqliteBrowserTool::SqliteBrowserTool(QWidget *parent)
    : QWidget(parent)
    , m_connectionName(QStringLiteral("EngineerToolbox.SQLite.%1")
                           .arg(QUuid::createUuid().toString(QUuid::WithoutBraces)))
    , m_pathEdit(new QLineEdit(this))
    , m_closeButton(new QPushButton(tr("关闭"), this))
    , m_refreshButton(new QPushButton(tr("刷新"), this))
    , m_tableList(new QListWidget(this))
    , m_structureView(new QTableView(this))
    , m_structureModel(new QStandardItemModel(this))
    , m_sqlEdit(new QPlainTextEdit(this))
    , m_executeButton(new QPushButton(tr("执行 SQL"), this))
    , m_resultView(new QTableView(this))
    , m_resultModel(new QStandardItemModel(this))
    , m_resultSummary(new QLabel(this))
    , m_statusLabel(new QLabel(tr("尚未打开数据库"), this))
{
    setObjectName(QStringLiteral("sqliteBrowserTool"));

    auto *openButton = new QPushButton(tr("打开数据库"), this);
    auto *createButton = new QPushButton(tr("新建数据库"), this);
    openButton->setProperty("primary", true);
    m_executeButton->setProperty("primary", true);

    m_pathEdit->setObjectName(QStringLiteral("sqlitePathEdit"));
    m_pathEdit->setReadOnly(true);
    m_pathEdit->setPlaceholderText(tr("请选择 SQLite 数据库文件"));
    m_pathEdit->setClearButtonEnabled(false);

    auto *databaseBar = new QHBoxLayout;
    databaseBar->addWidget(openButton);
    databaseBar->addWidget(createButton);
    databaseBar->addWidget(m_closeButton);
    databaseBar->addWidget(m_refreshButton);
    databaseBar->addWidget(m_pathEdit, 1);

    auto *tablesGroup = new QGroupBox(tr("表与视图"), this);
    auto *tablesLayout = new QVBoxLayout(tablesGroup);
    m_tableList->setObjectName(QStringLiteral("sqliteTableList"));
    m_tableList->setSelectionMode(QAbstractItemView::SingleSelection);
    m_tableList->setAlternatingRowColors(true);
    tablesLayout->addWidget(m_tableList);
    auto *tableHint = new QLabel(tr("选择后查看结构，双击可预览前 1000 行。"), tablesGroup);
    tableHint->setWordWrap(true);
    tablesLayout->addWidget(tableHint);

    auto *structurePage = new QWidget(this);
    auto *structureLayout = new QVBoxLayout(structurePage);
    structureLayout->setContentsMargins(0, 0, 0, 0);
    m_structureView->setObjectName(QStringLiteral("sqliteStructureView"));
    m_structureView->setModel(m_structureModel);
    m_structureView->setAlternatingRowColors(true);
    m_structureView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_structureView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_structureView->horizontalHeader()->setStretchLastSection(true);
    structureLayout->addWidget(m_structureView);

    auto *sqlPage = new QWidget(this);
    auto *sqlLayout = new QVBoxLayout(sqlPage);
    sqlLayout->setContentsMargins(0, 0, 0, 0);
    m_sqlEdit->setObjectName(QStringLiteral("sqliteSqlEdit"));
    m_sqlEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_sqlEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_sqlEdit->setPlaceholderText(tr("输入一条 SQL 语句，例如：SELECT * FROM devices LIMIT 100;"));
    m_sqlEdit->setPlainText(QStringLiteral("SELECT sqlite_version() AS sqlite_version;"));
    m_sqlEdit->setMaximumHeight(150);

    auto *sqlActions = new QHBoxLayout;
    auto *clearButton = new QPushButton(tr("清空结果"), sqlPage);
    sqlActions->addWidget(m_executeButton);
    sqlActions->addWidget(clearButton);
    sqlActions->addWidget(new QLabel(tr("快捷键：Ctrl+Enter"), sqlPage));
    sqlActions->addStretch();
    sqlActions->addWidget(m_resultSummary);

    m_resultView->setObjectName(QStringLiteral("sqliteResultView"));
    m_resultView->setModel(m_resultModel);
    m_resultView->setAlternatingRowColors(true);
    m_resultView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_resultView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_resultView->horizontalHeader()->setStretchLastSection(true);

    sqlLayout->addWidget(m_sqlEdit);
    sqlLayout->addLayout(sqlActions);
    sqlLayout->addWidget(m_resultView, 1);

    auto *tabs = new QTabWidget(this);
    tabs->addTab(structurePage, tr("表结构"));
    tabs->addTab(sqlPage, tr("SQL 查询"));

    auto *workspace = new QSplitter(Qt::Horizontal, this);
    workspace->setChildrenCollapsible(false);
    workspace->addWidget(tablesGroup);
    workspace->addWidget(tabs);
    workspace->setStretchFactor(0, 0);
    workspace->setStretchFactor(1, 1);
    workspace->setSizes({240, 850});

    m_statusLabel->setObjectName(QStringLiteral("sqliteStatusLabel"));
    m_statusLabel->setWordWrap(true);

    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 20, 24, 20);
    rootLayout->setSpacing(12);
    rootLayout->addLayout(databaseBar);
    rootLayout->addWidget(workspace, 1);
    rootLayout->addWidget(m_statusLabel);

    connect(openButton, &QPushButton::clicked,
            this, &SqliteBrowserTool::chooseAndOpenDatabase);
    connect(createButton, &QPushButton::clicked,
            this, &SqliteBrowserTool::chooseAndCreateDatabase);
    connect(m_closeButton, &QPushButton::clicked,
            this, &SqliteBrowserTool::closeDatabase);
    connect(m_refreshButton, &QPushButton::clicked,
            this, &SqliteBrowserTool::refreshTableList);
    connect(m_tableList, &QListWidget::currentItemChanged,
            this, [this] { showSelectedTableStructure(); });
    connect(m_tableList, &QListWidget::itemDoubleClicked,
            this, [this] { loadSelectedTableRows(); });
    connect(m_executeButton, &QPushButton::clicked, this, [this] {
        (void)executeSql();
    });
    connect(clearButton, &QPushButton::clicked,
            this, &SqliteBrowserTool::clearResult);

    auto *executeShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
    connect(executeShortcut, &QShortcut::activated, this, [this] {
        (void)executeSql();
    });

    setDatabaseUiEnabled(false);
}

SqliteBrowserTool::~SqliteBrowserTool()
{
    closeDatabase();
}

bool SqliteBrowserTool::openDatabaseFile(const QString &filePath)
{
    return openDatabase(filePath);
}

bool SqliteBrowserTool::executeSqlText(const QString &statement)
{
    m_sqlEdit->setPlainText(statement);
    return executeSql();
}

int SqliteBrowserTool::resultRowCount() const
{
    return m_resultModel->rowCount();
}

QString SqliteBrowserTool::resultText(int row, int column) const
{
    const QStandardItem *item = m_resultModel->item(row, column);
    return item ? item->text() : QString();
}

QString SqliteBrowserTool::statusText() const
{
    return m_statusLabel->text();
}

void SqliteBrowserTool::chooseAndOpenDatabase()
{
    const QString initialDirectory = m_databasePath.isEmpty()
        ? QString() : QFileInfo(m_databasePath).absolutePath();
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开 SQLite 数据库"), initialDirectory,
        tr("SQLite 数据库 (*.db *.sqlite *.sqlite3);;所有文件 (*.*)"));
    if (!path.isEmpty()) {
        (void)openDatabase(path);
    }
}

void SqliteBrowserTool::chooseAndCreateDatabase()
{
    const QString initialDirectory = m_databasePath.isEmpty()
        ? QString() : QFileInfo(m_databasePath).absolutePath();
    const QString path = QFileDialog::getSaveFileName(
        this, tr("新建 SQLite 数据库"), initialDirectory,
        tr("SQLite 数据库 (*.db *.sqlite *.sqlite3);;所有文件 (*.*)"));
    if (!path.isEmpty()) {
        (void)openDatabase(path);
    }
}

bool SqliteBrowserTool::openDatabase(const QString &filePath)
{
    closeDatabase();

    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        setStatus(tr("无法打开数据库：当前发布包缺少 QSQLITE 驱动。"), false);
        return false;
    }

    const QString absolutePath = QFileInfo(filePath).absoluteFilePath();
    QString errorMessage;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                                     m_connectionName);
        m_connectionRegistered = true;
        db.setDatabaseName(absolutePath);
        db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=5000"));
        if (!db.open()) {
            errorMessage = db.lastError().text();
        }
    }

    if (!errorMessage.isEmpty()) {
        closeDatabase();
        setStatus(tr("打开数据库失败：%1").arg(errorMessage), false);
        return false;
    }

    {
        QSqlDatabase db = database();
        QSqlQuery validationQuery(db);
        if (!validationQuery.exec(QStringLiteral("PRAGMA schema_version"))) {
            errorMessage = validationQuery.lastError().text();
        }
    }
    if (!errorMessage.isEmpty()) {
        closeDatabase();
        setStatus(tr("该文件不是可读取的 SQLite 数据库：%1").arg(errorMessage), false);
        return false;
    }

    m_databasePath = absolutePath;
    m_pathEdit->setText(QDir::toNativeSeparators(absolutePath));
    setDatabaseUiEnabled(true);
    refreshTableList();
    setStatus(tr("已打开数据库：%1").arg(QFileInfo(absolutePath).fileName()), true);
    return true;
}

void SqliteBrowserTool::closeDatabase()
{
    if (m_connectionRegistered) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isValid()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
        m_connectionRegistered = false;
    }

    const QSignalBlocker blocker(m_tableList);
    m_tableList->clear();
    m_structureModel->clear();
    clearResult();
    m_pathEdit->clear();
    m_databasePath.clear();
    setDatabaseUiEnabled(false);
    setStatus(tr("尚未打开数据库"), true);
}

void SqliteBrowserTool::refreshTableList()
{
    QSqlDatabase db = database();
    if (!db.isOpen()) {
        return;
    }

    const QString previousSelection = selectedTableName();
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral(
            "SELECT name, type FROM sqlite_master "
            "WHERE type IN ('table', 'view') AND name NOT LIKE 'sqlite_%' "
            "ORDER BY type, name COLLATE NOCASE"))) {
        setStatus(tr("读取表列表失败：%1").arg(query.lastError().text()), false);
        return;
    }

    const QSignalBlocker blocker(m_tableList);
    m_tableList->clear();
    int selectedRow = -1;
    while (query.next()) {
        const QString name = query.value(0).toString();
        const QString type = query.value(1).toString();
        auto *item = new QListWidgetItem(
            type == QStringLiteral("view") ? tr("%1  [视图]").arg(name) : name,
            m_tableList);
        item->setData(Qt::UserRole, name);
        item->setData(Qt::UserRole + 1, type);
        if (name == previousSelection) {
            selectedRow = m_tableList->count() - 1;
        }
    }

    if (m_tableList->count() > 0) {
        m_tableList->setCurrentRow(selectedRow >= 0 ? selectedRow : 0);
    } else {
        m_structureModel->clear();
        m_structureModel->setHorizontalHeaderLabels({tr("提示")});
        m_structureModel->appendRow(readOnlyItem(tr("数据库中暂无用户表或视图")));
    }

    showSelectedTableStructure();
}

void SqliteBrowserTool::showSelectedTableStructure()
{
    m_structureModel->clear();
    m_structureModel->setHorizontalHeaderLabels(
        {tr("序号"), tr("字段名"), tr("类型"), tr("非空"), tr("默认值"), tr("主键")});

    const QString tableName = selectedTableName();
    QSqlDatabase db = database();
    if (tableName.isEmpty() || !db.isOpen()) {
        return;
    }

    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("PRAGMA table_info(%1)")
                        .arg(quotedIdentifier(tableName)))) {
        setStatus(tr("读取表结构失败：%1").arg(query.lastError().text()), false);
        return;
    }

    while (query.next()) {
        QList<QStandardItem *> row;
        row << readOnlyItem(query.value(0).toString())
            << readOnlyItem(query.value(1).toString())
            << readOnlyItem(query.value(2).toString())
            << readOnlyItem(query.value(3).toBool() ? tr("是") : tr("否"))
            << readOnlyItem(displayValue(query.value(4)))
            << readOnlyItem(query.value(5).toBool() ? tr("是") : tr("否"));
        m_structureModel->appendRow(row);
    }
    m_structureView->resizeColumnsToContents();
}

void SqliteBrowserTool::loadSelectedTableRows()
{
    const QString tableName = selectedTableName();
    if (tableName.isEmpty()) {
        return;
    }
    m_sqlEdit->setPlainText(QStringLiteral("SELECT * FROM %1 LIMIT 1000;")
                                .arg(quotedIdentifier(tableName)));
    (void)executeSql();
}

bool SqliteBrowserTool::executeSql()
{
    const QString statement = m_sqlEdit->toPlainText().trimmed();
    if (statement.isEmpty()) {
        setStatus(tr("请输入要执行的 SQL 语句。"), false);
        m_sqlEdit->setFocus();
        return false;
    }

    QSqlDatabase db = database();
    if (!db.isOpen()) {
        setStatus(tr("请先打开数据库。"), false);
        return false;
    }

    m_executeButton->setEnabled(false);
    QApplication::setOverrideCursor(Qt::WaitCursor);
    QSqlQuery query(db);
    const bool succeeded = query.exec(statement);
    QApplication::restoreOverrideCursor();
    m_executeButton->setEnabled(true);

    if (!succeeded) {
        setStatus(tr("SQL 执行失败：%1").arg(query.lastError().text()), false);
        return false;
    }

    clearResult();
    if (!query.isSelect()) {
        const qint64 affected = query.numRowsAffected();
        const QString summary = affected >= 0
            ? tr("执行成功，影响 %1 行。 ").arg(affected)
            : tr("执行成功。 ");
        m_resultSummary->setText(summary.trimmed());
        setStatus(summary.trimmed(), true);
        query.finish();
        refreshTableList();
        return true;
    }

    const QSqlRecord record = query.record();
    const int displayedColumns = qMin(record.count(), kMaximumDisplayedColumns);
    QStringList headers;
    headers.reserve(displayedColumns);
    for (int column = 0; column < displayedColumns; ++column) {
        headers.append(record.fieldName(column));
    }
    m_resultModel->setHorizontalHeaderLabels(headers);

    int rowCount = 0;
    bool truncated = false;
    qsizetype displayedCells = 0;
    qsizetype displayedCharacters = 0;
    while (query.next()) {
        if (rowCount >= kMaximumDisplayedRows
            || displayedCells + displayedColumns > kMaximumDisplayedCells) {
            truncated = true;
            break;
        }
        QList<QStandardItem *> row;
        row.reserve(displayedColumns);
        qsizetype rowCharacters = 0;
        for (int column = 0; column < displayedColumns; ++column) {
            const QString text = displayValue(query.value(column));
            rowCharacters += text.size();
            row.append(readOnlyItem(text));
        }
        if (displayedCharacters + rowCharacters > kMaximumResultCharacters) {
            for (QStandardItem *item : std::as_const(row)) {
                delete item;
            }
            truncated = true;
            break;
        }
        m_resultModel->appendRow(row);
        displayedCells += displayedColumns;
        displayedCharacters += rowCharacters;
        ++rowCount;
        if (rowCount % 500 == 0) {
            QApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        }
    }

    m_resultView->resizeColumnsToContents();
    const QString columnNotice = record.count() > displayedColumns
        ? tr("；仅显示前 %1/%2 列").arg(displayedColumns).arg(record.count())
        : QString();
    const QString summary = truncated
        ? tr("已显示 %1 行%2（达到界面安全上限，已停止继续读取）。")
              .arg(rowCount)
              .arg(columnNotice)
        : tr("查询完成，共 %1 行%2。").arg(rowCount).arg(columnNotice);
    m_resultSummary->setText(summary);
    setStatus(summary, true);
    return true;
}

void SqliteBrowserTool::clearResult()
{
    m_resultModel->clear();
    m_resultSummary->clear();
}

void SqliteBrowserTool::setDatabaseUiEnabled(bool enabled)
{
    m_closeButton->setEnabled(enabled);
    m_refreshButton->setEnabled(enabled);
    m_tableList->setEnabled(enabled);
    m_structureView->setEnabled(enabled);
    m_sqlEdit->setEnabled(enabled);
    m_executeButton->setEnabled(enabled);
    m_resultView->setEnabled(enabled);
}

void SqliteBrowserTool::setStatus(const QString &message, bool success)
{
    QPalette palette = m_statusLabel->palette();
    palette.setColor(QPalette::WindowText,
                     success ? QColor(46, 125, 50) : QColor(198, 40, 40));
    m_statusLabel->setPalette(palette);
    m_statusLabel->setText(message);
}

QSqlDatabase SqliteBrowserTool::database() const
{
    if (!m_connectionRegistered) {
        return {};
    }
    return QSqlDatabase::database(m_connectionName, false);
}

QString SqliteBrowserTool::selectedTableName() const
{
    const QListWidgetItem *item = m_tableList->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

QString SqliteBrowserTool::quotedIdentifier(const QString &identifier)
{
    QString escaped = identifier;
    escaped.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

} // namespace EngineerToolbox
