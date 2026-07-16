#include "tools/HttpClientTool.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QSplitter>
#include <QStringDecoder>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>
#include <functional>
#include <utility>

namespace EngineerToolbox {
namespace {

constexpr qsizetype kMaximumDisplayedBodyBytes = 4 * 1024 * 1024;
constexpr qsizetype kMaximumResponseBytes = 64 * 1024 * 1024;
constexpr qint64 kReplyReadBufferBytes = 1024 * 1024;
constexpr int kTransferTimeoutMilliseconds = 60000;

bool isValidHeaderName(const QByteArray &name)
{
    if (name.isEmpty()) {
        return false;
    }

    for (const char byte : name) {
        const unsigned char ch = static_cast<unsigned char>(byte);
        const bool alphaNumeric = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z')
                                  || (ch >= '0' && ch <= '9');
        const bool tokenPunctuation = QByteArrayLiteral("!#$%&'*+-.^_`|~").contains(byte);
        if (!alphaNumeric && !tokenPunctuation) {
            return false;
        }
    }
    return true;
}

} // namespace

HttpClientTool::HttpClientTool(QWidget *parent)
    : QWidget(parent)
    , m_manager(new QNetworkAccessManager(this))
    , m_methodCombo(new QComboBox(this))
    , m_urlEdit(new QLineEdit(QStringLiteral("https://httpbin.org/get"), this))
    , m_headersTable(new QTableWidget(this))
    , m_requestBody(new QPlainTextEdit(this))
    , m_sendButton(new QPushButton(tr("发送请求"), this))
    , m_cancelButton(new QPushButton(tr("取消"), this))
    , m_statusLabel(new QLabel(tr("就绪"), this))
    , m_responseHeaders(new QPlainTextEdit(this))
    , m_responseBody(new QPlainTextEdit(this))
{
    setObjectName(QStringLiteral("httpClientTool"));
    m_methodCombo->setObjectName(QStringLiteral("httpMethodCombo"));
    m_urlEdit->setObjectName(QStringLiteral("httpUrlEdit"));
    m_headersTable->setObjectName(QStringLiteral("httpHeadersTable"));
    m_requestBody->setObjectName(QStringLiteral("httpRequestBody"));
    m_sendButton->setObjectName(QStringLiteral("httpSendButton"));
    m_cancelButton->setObjectName(QStringLiteral("httpCancelButton"));
    m_statusLabel->setObjectName(QStringLiteral("httpStatusLabel"));
    m_responseHeaders->setObjectName(QStringLiteral("httpResponseHeaders"));
    m_responseBody->setObjectName(QStringLiteral("httpResponseBody"));

    m_methodCombo->addItems({QStringLiteral("GET"), QStringLiteral("POST"),
                             QStringLiteral("PUT"), QStringLiteral("PATCH"),
                             QStringLiteral("DELETE")});
    m_urlEdit->setClearButtonEnabled(true);
    m_urlEdit->setPlaceholderText(tr("例如：https://api.example.com/v1/items"));

    m_headersTable->setColumnCount(2);
    m_headersTable->setHorizontalHeaderLabels({tr("请求头名称"), tr("值")});
    m_headersTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_headersTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_headersTable->verticalHeader()->setVisible(false);
    m_headersTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_headersTable->setSelectionMode(QAbstractItemView::ExtendedSelection);
    addHeaderRow(QStringLiteral("Accept"), QStringLiteral("*/*"));
    addHeaderRow(QStringLiteral("Content-Type"), QStringLiteral("application/json"));

    m_requestBody->setPlaceholderText(tr("POST、PUT、PATCH 或 DELETE 请求正文"));
    m_responseHeaders->setReadOnly(true);
    m_responseHeaders->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_responseBody->setReadOnly(true);
    m_responseBody->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_sendButton->setProperty("primary", true);
    m_cancelButton->setEnabled(false);

    auto *requestLine = new QHBoxLayout;
    requestLine->addWidget(m_methodCombo);
    requestLine->addWidget(m_urlEdit, 1);
    requestLine->addWidget(m_sendButton);
    requestLine->addWidget(m_cancelButton);

    auto *addHeaderButton = new QPushButton(tr("添加请求头"), this);
    auto *removeHeaderButton = new QPushButton(tr("删除选中行"), this);
    auto *headerActions = new QHBoxLayout;
    headerActions->addWidget(addHeaderButton);
    headerActions->addWidget(removeHeaderButton);
    headerActions->addStretch();

    auto *headersGroup = new QGroupBox(tr("请求头"), this);
    auto *headersLayout = new QVBoxLayout(headersGroup);
    headersLayout->addWidget(m_headersTable);
    headersLayout->addLayout(headerActions);

    auto *bodyGroup = new QGroupBox(tr("请求正文"), this);
    auto *bodyLayout = new QVBoxLayout(bodyGroup);
    bodyLayout->addWidget(m_requestBody);

    auto *requestDetails = new QSplitter(Qt::Horizontal, this);
    requestDetails->setChildrenCollapsible(false);
    requestDetails->addWidget(headersGroup);
    requestDetails->addWidget(bodyGroup);
    requestDetails->setStretchFactor(0, 1);
    requestDetails->setStretchFactor(1, 1);

    auto *responseHeadersGroup = new QGroupBox(tr("响应头"), this);
    auto *responseHeadersLayout = new QVBoxLayout(responseHeadersGroup);
    responseHeadersLayout->addWidget(m_responseHeaders);

    auto *responseBodyGroup = new QGroupBox(tr("响应正文"), this);
    auto *responseBodyLayout = new QVBoxLayout(responseBodyGroup);
    responseBodyLayout->addWidget(m_responseBody);

    auto *responseDetails = new QSplitter(Qt::Horizontal, this);
    responseDetails->setChildrenCollapsible(false);
    responseDetails->addWidget(responseHeadersGroup);
    responseDetails->addWidget(responseBodyGroup);
    responseDetails->setStretchFactor(0, 1);
    responseDetails->setStretchFactor(1, 2);

    auto *mainSplitter = new QSplitter(Qt::Vertical, this);
    mainSplitter->setChildrenCollapsible(false);
    mainSplitter->addWidget(requestDetails);
    mainSplitter->addWidget(responseDetails);
    mainSplitter->setStretchFactor(0, 1);
    mainSplitter->setStretchFactor(1, 2);

    auto *statusRow = new QHBoxLayout;
    statusRow->addWidget(new QLabel(tr("状态："), this));
    statusRow->addWidget(m_statusLabel, 1);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 20);
    layout->setSpacing(12);
    layout->addLayout(requestLine);
    layout->addLayout(statusRow);
    layout->addWidget(mainSplitter, 1);

    connect(addHeaderButton, &QPushButton::clicked, this, [this] { addHeaderRow(); });
    connect(removeHeaderButton, &QPushButton::clicked,
            this, &HttpClientTool::removeSelectedHeaderRows);
    connect(m_sendButton, &QPushButton::clicked, this, &HttpClientTool::sendRequest);
    connect(m_cancelButton, &QPushButton::clicked, this, &HttpClientTool::cancelRequest);
    connect(m_urlEdit, &QLineEdit::returnPressed, this, &HttpClientTool::sendRequest);
    connect(m_methodCombo, &QComboBox::currentTextChanged, this, [this](const QString &method) {
        m_requestBody->setEnabled(method != QStringLiteral("GET"));
    });

    m_requestBody->setEnabled(false);
}

HttpClientTool::~HttpClientTool()
{
    if (m_reply) {
        m_reply->abort();
    }
}

void HttpClientTool::addHeaderRow(const QString &name, const QString &value)
{
    const int row = m_headersTable->rowCount();
    m_headersTable->insertRow(row);
    m_headersTable->setItem(row, 0, new QTableWidgetItem(name));
    m_headersTable->setItem(row, 1, new QTableWidgetItem(value));
    if (name.isEmpty()) {
        m_headersTable->setCurrentCell(row, 0);
        m_headersTable->editItem(m_headersTable->item(row, 0));
    }
}

void HttpClientTool::removeSelectedHeaderRows()
{
    QSet<int> rowSet;
    for (const QModelIndex &index : m_headersTable->selectionModel()->selectedRows()) {
        rowSet.insert(index.row());
    }

    QList<int> rows = rowSet.values();
    std::sort(rows.begin(), rows.end(), std::greater<>());
    for (const int row : rows) {
        m_headersTable->removeRow(row);
    }
}

void HttpClientTool::sendRequest()
{
    if (m_reply) {
        return;
    }

    const QUrl url(m_urlEdit->text().trimmed());
    if (!url.isValid() || url.host().isEmpty()
        || (url.scheme() != QStringLiteral("http") && url.scheme() != QStringLiteral("https"))) {
        m_statusLabel->setText(tr("请输入有效的 HTTP 或 HTTPS URL"));
        m_urlEdit->setFocus();
        return;
    }

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                         QNetworkRequest::NoLessSafeRedirectPolicy);
    request.setTransferTimeout(kTransferTimeoutMilliseconds);
    request.setRawHeader(QByteArrayLiteral("User-Agent"),
                         QByteArrayLiteral("EngineerToolbox/0.4"));
    if (!populateRequestHeaders(request)) {
        return;
    }

    m_urlEdit->setText(url.toString());
    m_responseHeaders->clear();
    m_responseBody->clear();
    m_responseBuffer.clear();
    m_cancelled = false;
    m_responseTooLarge = false;

    const QString method = m_methodCombo->currentText();
    const QByteArray body = m_requestBody->toPlainText().toUtf8();
    QNetworkReply *reply = nullptr;
    if (method == QStringLiteral("GET")) {
        reply = m_manager->get(request);
    } else if (method == QStringLiteral("POST")) {
        reply = m_manager->post(request, body);
    } else if (method == QStringLiteral("PUT")) {
        reply = m_manager->put(request, body);
    } else if (method == QStringLiteral("PATCH")) {
        reply = m_manager->sendCustomRequest(request, QByteArrayLiteral("PATCH"), body);
    } else if (body.isEmpty()) {
        reply = m_manager->deleteResource(request);
    } else {
        reply = m_manager->sendCustomRequest(request, QByteArrayLiteral("DELETE"), body);
    }

    m_reply = reply;
    reply->setReadBufferSize(kReplyReadBufferBytes);
    updateBusyState(true);
    m_statusLabel->setText(tr("正在发送 %1 请求…").arg(method));

    connect(reply, &QNetworkReply::downloadProgress, this,
            [this, reply](qint64 received, qint64 total) {
                if (m_reply != reply) {
                    return;
                }
                if (total > 0) {
                    m_statusLabel->setText(tr("正在接收：%1 / %2 字节").arg(received).arg(total));
                } else {
                    m_statusLabel->setText(tr("正在接收：%1 字节").arg(received));
                }
            });
    connect(reply, &QIODevice::readyRead, this, [this, reply] {
        consumeResponseData(reply);
    });
    connect(reply, &QNetworkReply::metaDataChanged, this, [this, reply] {
        if (m_reply != reply || m_responseTooLarge) {
            return;
        }
        bool ok = false;
        const qint64 contentLength = reply->header(QNetworkRequest::ContentLengthHeader)
                                         .toLongLong(&ok);
        if (ok && contentLength > kMaximumResponseBytes) {
            m_responseTooLarge = true;
            m_statusLabel->setText(
                tr("响应声明大小 %1 字节，超过 64 MiB 安全上限，已中止。")
                    .arg(contentLength));
            reply->abort();
        }
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        handleFinished(reply);
    });
}

void HttpClientTool::cancelRequest()
{
    if (!m_reply) {
        return;
    }
    m_cancelled = true;
    m_statusLabel->setText(tr("正在取消请求…"));
    m_reply->abort();
}

void HttpClientTool::handleFinished(QNetworkReply *reply)
{
    if (m_reply != reply) {
        reply->deleteLater();
        return;
    }

    consumeResponseData(reply);
    const QByteArray body = std::move(m_responseBuffer);
    QStringList headerLines;
    const int statusCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QString reason = reply->attribute(QNetworkRequest::HttpReasonPhraseAttribute).toString();
    if (statusCode > 0) {
        headerLines.append(QStringLiteral("HTTP %1 %2").arg(statusCode).arg(reason));
    }
    for (const auto &header : reply->rawHeaderPairs()) {
        headerLines.append(QStringLiteral("%1: %2")
                               .arg(QString::fromLatin1(header.first),
                                    QString::fromLatin1(header.second)));
    }
    m_responseHeaders->setPlainText(headerLines.join(QLatin1Char('\n')));
    m_responseBody->setPlainText(responseBodyText(body, reply->rawHeader("Content-Type")));

    if (m_cancelled) {
        m_statusLabel->setText(tr("请求已取消"));
    } else if (m_responseTooLarge) {
        m_statusLabel->setText(tr("响应超过 64 MiB 安全上限，已中止接收"));
    } else if (reply->error() != QNetworkReply::NoError) {
        m_statusLabel->setText(tr("请求失败：%1").arg(reply->errorString()));
    } else {
        m_statusLabel->setText(tr("完成：HTTP %1，响应 %2 字节")
                                   .arg(statusCode)
                                   .arg(body.size()));
    }

    m_reply.clear();
    updateBusyState(false);
    reply->deleteLater();
}

void HttpClientTool::consumeResponseData(QNetworkReply *reply)
{
    if (!reply || m_reply != reply || m_responseTooLarge) {
        return;
    }

    const QByteArray chunk = reply->readAll();
    const qsizetype remainingCapacity = kMaximumResponseBytes - m_responseBuffer.size();
    if (chunk.size() <= remainingCapacity) {
        m_responseBuffer.append(chunk);
        return;
    }

    if (remainingCapacity > 0) {
        m_responseBuffer.append(chunk.constData(), remainingCapacity);
    }
    m_responseTooLarge = true;
    m_statusLabel->setText(tr("响应超过 64 MiB 安全上限，已中止接收"));
    reply->abort();
}

void HttpClientTool::updateBusyState(bool busy)
{
    m_methodCombo->setEnabled(!busy);
    m_urlEdit->setEnabled(!busy);
    m_headersTable->setEnabled(!busy);
    m_requestBody->setEnabled(!busy && m_methodCombo->currentText() != QStringLiteral("GET"));
    m_sendButton->setEnabled(!busy);
    m_cancelButton->setEnabled(busy);
}

bool HttpClientTool::populateRequestHeaders(QNetworkRequest &request)
{
    for (int row = 0; row < m_headersTable->rowCount(); ++row) {
        const QTableWidgetItem *nameItem = m_headersTable->item(row, 0);
        const QTableWidgetItem *valueItem = m_headersTable->item(row, 1);
        const QString nameText = nameItem ? nameItem->text().trimmed() : QString();
        const QString valueText = valueItem ? valueItem->text().trimmed() : QString();
        if (nameText.isEmpty() && valueText.isEmpty()) {
            continue;
        }

        const QByteArray name = nameText.toLatin1();
        if (!isValidHeaderName(name) || nameText.toLatin1() != nameText.toUtf8()) {
            m_statusLabel->setText(tr("第 %1 行请求头名称无效").arg(row + 1));
            m_headersTable->setCurrentCell(row, 0);
            return false;
        }
        if (valueText.contains(QLatin1Char('\r')) || valueText.contains(QLatin1Char('\n'))) {
            m_statusLabel->setText(tr("第 %1 行请求头值不能包含换行").arg(row + 1));
            m_headersTable->setCurrentCell(row, 1);
            return false;
        }
        request.setRawHeader(name, valueText.toUtf8());
    }
    return true;
}

QString HttpClientTool::responseBodyText(const QByteArray &body,
                                         const QByteArray &contentType) const
{
    const bool truncated = body.size() > kMaximumDisplayedBodyBytes;
    const QByteArray visibleBody = truncated ? body.first(kMaximumDisplayedBodyBytes) : body;
    const QByteArray lowerType = contentType.toLower();
    const bool clearlyBinary = visibleBody.contains('\0')
                               || lowerType.startsWith("image/")
                               || lowerType.startsWith("audio/")
                               || lowerType.startsWith("video/")
                               || lowerType.startsWith("application/octet-stream");

    QString text;
    if (clearlyBinary) {
        text = tr("[二进制响应，以十六进制显示]\n%1")
                   .arg(QString::fromLatin1(visibleBody.toHex(' ')));
    } else {
        QStringDecoder decoder(QStringDecoder::Utf8);
        text = decoder.decode(visibleBody);
        if (decoder.hasError()) {
            text = QString::fromLocal8Bit(visibleBody);
        }
    }

    if (truncated) {
        text.append(tr("\n\n[显示已截断：正文共 %1 字节，仅显示前 %2 字节]")
                        .arg(body.size())
                        .arg(kMaximumDisplayedBodyBytes));
    }
    return text;
}

} // namespace EngineerToolbox
