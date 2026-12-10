#include "zeroplayautopair.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSslError>
#include <QTimer>
#include <QUrl>
#include <QDebug>

ZeroAutoPair::ZeroAutoPair(QObject* parent)
    : QObject(parent),
      m_Nam(new QNetworkAccessManager(this))
{
}

void ZeroAutoPair::submitPin(const QString& host, const QString& pin,
                             const QString& clientName,
                             const QString& user, const QString& pass)
{
    if (host.isEmpty() || pin.isEmpty()) {
        return;
    }

    m_Host = host;
    m_Pin = pin;
    m_ClientName = clientName;
    m_User = user;
    m_Pass = pass;
    m_Attempt = 0;

    // 等客户端把 getservercert 发出去，服务端才会产生待配对条目
    QTimer::singleShot(900, this, &ZeroAutoPair::pollPending);
}

void ZeroAutoPair::pollPending()
{
    if (m_Attempt++ > 8) {
        qInfo() << "ZeroAutoPair: 未找到待配对请求，放弃自动 PIN";
        return;
    }

    QUrl url(QStringLiteral("https://%1:47990/api/pin").arg(m_Host));
    QNetworkRequest req(url);
    req.setRawHeader("Origin", "https://127.0.0.1");
    req.setRawHeader("Referer", "https://127.0.0.1/");
    req.setRawHeader("Authorization",
                     "Basic " + QStringLiteral("%1:%2").arg(m_User, m_Pass).toUtf8().toBase64());
    req.setTransferTimeout(8000);

    QNetworkReply* reply = m_Nam->get(req);
    connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError>&) {
        reply->ignoreSslErrors();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            qInfo() << "ZeroAutoPair: 查询待配对失败：" << reply->errorString();
            QTimer::singleShot(800, this, &ZeroAutoPair::pollPending);
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonArray pairings = doc.object().value("pairings").toArray();

        if (pairings.isEmpty()) {
            QTimer::singleShot(800, this, &ZeroAutoPair::pollPending);
            return;
        }

        const QString pairingId = pairings.last().toObject().value("id").toString();
        if (pairingId.isEmpty()) {
            QTimer::singleShot(800, this, &ZeroAutoPair::pollPending);
            return;
        }

        submit(pairingId);
    });
}

void ZeroAutoPair::submit(const QString& pairingId)
{
    QUrl url(QStringLiteral("https://%1:47990/api/pin").arg(m_Host));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setRawHeader("Origin", "https://127.0.0.1");
    req.setRawHeader("Referer", "https://127.0.0.1/");
    req.setRawHeader("Authorization",
                     "Basic " + QStringLiteral("%1:%2").arg(m_User, m_Pass).toUtf8().toBase64());
    req.setTransferTimeout(20000);

    QJsonObject body;
    body.insert("pairing_id", pairingId);
    body.insert("pin", m_Pin);
    body.insert("name", m_ClientName);

    QNetworkReply* reply = m_Nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError>&) {
        reply->ignoreSslErrors();
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, pairingId]() {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            qInfo() << "ZeroAutoPair: 提交 PIN 失败：" << reply->errorString();
            emit pairFailed();
            return;
        }

        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        if (obj.value("status").toBool(false)) {
            qInfo() << "ZeroAutoPair: 自动配对成功" << pairingId;
            emit pairSucceeded();
        } else {
            qInfo() << "ZeroAutoPair: PIN 未被接受，退回手动输入";
            emit pairFailed();
        }
    });
}
