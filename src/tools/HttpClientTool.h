#pragma once

#include <QByteArray>
#include <QPointer>
#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QNetworkAccessManager;
class QNetworkReply;
class QNetworkRequest;
class QPlainTextEdit;
class QPushButton;
class QTableWidget;

namespace EngineerToolbox {

class HttpClientTool final : public QWidget
{
    Q_OBJECT

public:
    explicit HttpClientTool(QWidget *parent = nullptr);
    ~HttpClientTool() override;

private:
    void addHeaderRow(const QString &name = {}, const QString &value = {});
    void removeSelectedHeaderRows();
    void sendRequest();
    void cancelRequest();
    void handleFinished(QNetworkReply *reply);
    void consumeResponseData(QNetworkReply *reply);
    void updateBusyState(bool busy);
    [[nodiscard]] bool populateRequestHeaders(QNetworkRequest &request);
    [[nodiscard]] QString responseBodyText(const QByteArray &body,
                                           const QByteArray &contentType) const;

    QNetworkAccessManager *m_manager = nullptr;
    QPointer<QNetworkReply> m_reply;
    QComboBox *m_methodCombo = nullptr;
    QLineEdit *m_urlEdit = nullptr;
    QTableWidget *m_headersTable = nullptr;
    QPlainTextEdit *m_requestBody = nullptr;
    QPushButton *m_sendButton = nullptr;
    QPushButton *m_cancelButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QPlainTextEdit *m_responseHeaders = nullptr;
    QPlainTextEdit *m_responseBody = nullptr;
    QByteArray m_responseBuffer;
    bool m_cancelled = false;
    bool m_responseTooLarge = false;
};

} // namespace EngineerToolbox
