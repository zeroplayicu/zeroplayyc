#pragma once

#include <QObject>
#include <QString>
#include <QNetworkAccessManager>
#include <QNetworkReply>

// ZeroAutoPair：自动把配对 PIN 提交到被控端 Sunshine 的配置服务，
// 让用户不用再打开浏览器手输 PIN。
//
// 依据：Sunshine 配置服务用 HTTP Basic 认证；带 Origin 头可跳过 CSRF 校验。
// 注意：被控端 Sunshine 的管理凭据需为约定值（默认 admin / zeropl123）。
class ZeroAutoPair : public QObject
{
    Q_OBJECT

public:
    explicit ZeroAutoPair(QObject* parent = nullptr);

    void submitPin(const QString& host, const QString& pin,
                   const QString& clientName,
                   const QString& user = QStringLiteral("admin"),
                   const QString& pass = QStringLiteral("zeropl123"));

signals:
    void pairSucceeded();
    void pairFailed();

private:
    void pollPending();
    void submit(const QString& pairingId);

    QNetworkAccessManager* m_Nam;
    QString m_Host;
    QString m_Pin;
    QString m_ClientName;
    QString m_User;
    QString m_Pass;
    int m_Attempt = 0;
};
