#pragma once

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>

#include <functional>

// ZeroplayAccount: 账号登录 + 设备列表，作为 QML 单例使用。
//
// 服务端协议（HTTP JSON）：
//   POST /api/login      {username,password} -> {ok,token,user,expire}
//   POST /api/me         {token}             -> 账号详情
//   POST /api/dev/list   {token}             -> {ok,devices:[...]}
//   POST /api/dev/hello  {token,did,...}     -> 被控端上线注册
class ZeroplayAccount : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool loggedIn READ isLoggedIn NOTIFY accountChanged)
    Q_PROPERTY(QString userName READ userName NOTIFY accountChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusTextChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorTextChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(int deviceCount READ deviceCount NOTIFY devicesChanged)
    Q_PROPERTY(QString token READ token NOTIFY accountChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged)

public:
    explicit ZeroplayAccount(QObject* parent = nullptr);

    bool isLoggedIn() const { return !m_Token.isEmpty(); }
    QString token() const { return m_Token; }
    QString userName() const { return m_UserName; }
    QString statusText() const { return m_StatusText; }
    QString errorText() const { return m_ErrorText; }
    bool busy() const { return m_Busy; }
    QVariantList devices() const { return m_Devices; }
    int deviceCount() const { return m_Devices.size(); }
    QString serverUrl() const { return m_ServerUrl; }

    void setServerUrl(const QString& url);

    Q_INVOKABLE void login(const QString& user, const QString& pass);
    // 注册即自动登录（服务端 /api/register 直接返回 token）
    Q_INVOKABLE void registerAccount(const QString& user, const QString& pass);
    Q_INVOKABLE void logout();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void clearError();

    // 用于 QML 展示的便捷访问
    Q_INVOKABLE QString deviceAddress(int index) const;
    Q_INVOKABLE QString deviceName(int index) const;
    Q_INVOKABLE QString deviceCodeText(int index) const;
    Q_INVOKABLE QString deviceOsText(int index) const;
    Q_INVOKABLE bool deviceOnline(int index) const;
    Q_INVOKABLE bool deviceDirect(int index) const;

    // 供 main.qml 判断连接成功后要跳哪个主机
    Q_INVOKABLE void beginConnect(int index);
    Q_INVOKABLE QString pendingAddress() const { return m_PendingAddr; }
    Q_INVOKABLE void endConnect() { m_PendingAddr.clear(); m_PendingIndex = -1; }

signals:
    void accountChanged();
    void devicesChanged();
    void statusTextChanged();
    void errorTextChanged();
    void busyChanged();
    void serverUrlChanged();
    void loginSucceeded();
    void loginFailed(const QString& error);

private:
    void setBusy(bool b);
    void setStatus(const QString& s);
    void setError(const QString& e);
    void postJson(const QString& path, const QJsonObject& body,
                  std::function<void(bool, const QJsonObject&)> cb);
    void applyLogin(const QJsonObject& obj);
    void applyDevices(const QJsonObject& obj);

    QNetworkAccessManager* m_Nam;
    QString m_ServerUrl;
    QString m_Token;
    QString m_UserName;
    QString m_StatusText;
    QString m_ErrorText;
    bool m_Busy = false;
    QVariantList m_Devices;
    QString m_PendingAddr;
    int m_PendingIndex = -1;
    QString m_Error;
};
