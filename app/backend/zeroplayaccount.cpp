#include "zeroplayaccount.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSettings>
#include <QUrl>

namespace {

constexpr const char* kDefaultServer = "http://59.110.115.237:999";
constexpr const char* kSettingsGroup = "zeroplay";

QString guessLocalAddress()
{
    // 仅用于展示兜底，真实地址由被控端上报
    return QString();
}

}  // namespace

ZeroplayAccount::ZeroplayAccount(QObject* parent)
    : QObject(parent),
      m_Nam(new QNetworkAccessManager(this))
{
    QSettings settings;
    m_ServerUrl = settings.value(QString("%1/server").arg(kSettingsGroup), kDefaultServer).toString();
    if (m_ServerUrl.isEmpty()) {
        m_ServerUrl = kDefaultServer;
    }

    m_Token = settings.value(QString("%1/token").arg(kSettingsGroup)).toString();
    m_UserName = settings.value(QString("%1/user").arg(kSettingsGroup)).toString();

    if (!m_Token.isEmpty()) {
        m_StatusText = tr("正在恢复登录状态…");
        refresh();
    }
}

void ZeroplayAccount::setServerUrl(const QString& url)
{
    QString trimmed = url.trimmed();
    while (trimmed.endsWith('/')) {
        trimmed.chop(1);
    }
    if (trimmed.isEmpty() || trimmed == m_ServerUrl) {
        return;
    }
    m_ServerUrl = trimmed;
    QSettings settings;
    settings.setValue(QString("%1/server").arg(kSettingsGroup), m_ServerUrl);
    emit serverUrlChanged();
}

void ZeroplayAccount::setBusy(bool b)
{
    if (m_Busy == b) {
        return;
    }
    m_Busy = b;
    emit busyChanged();
}

void ZeroplayAccount::setStatus(const QString& s)
{
    if (m_StatusText == s) {
        return;
    }
    m_StatusText = s;
    emit statusTextChanged();
}

void ZeroplayAccount::setError(const QString& e)
{
    if (m_ErrorText == e) {
        return;
    }
    m_ErrorText = e;
    emit errorTextChanged();
}

void ZeroplayAccount::clearError()
{
    setError(QString());
}

void ZeroplayAccount::postJson(const QString& path, const QJsonObject& body,
                               std::function<void(bool, const QJsonObject&)> cb)
{
    QUrl url(m_ServerUrl + path);
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(15000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QByteArray payload = QJsonDocument(body).toJson(QJsonDocument::Compact);
    QNetworkReply* reply = m_Nam->post(req, payload);

    connect(reply, &QNetworkReply::finished, this, [this, reply, cb]() {
        reply->deleteLater();
        QByteArray data = reply->readAll();

        if (reply->error() != QNetworkReply::NoError && data.isEmpty()) {
            setError(tr("网络错误：%1").arg(reply->errorString()));
            cb(false, QJsonObject());
            return;
        }

        QJsonParseError parseError{};
        QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            setError(tr("服务器返回了无法解析的数据"));
            cb(false, QJsonObject());
            return;
        }

        QJsonObject obj = doc.object();
        if (!obj.value("ok").toBool(false)) {
            QString err = obj.value("error").toString();
            if (err.isEmpty()) {
                err = tr("请求失败（%1）").arg(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt());
            }
            setError(err);
            cb(false, obj);
            return;
        }

        cb(true, obj);
    });
}

void ZeroplayAccount::applyLogin(const QJsonObject& obj)
{
    m_Token = obj.value("token").toString();
    m_UserName = obj.value("user").toString();
    if (m_Token.isEmpty()) {
        setError(tr("登录响应缺少 token"));
        return;
    }

    QSettings settings;
    settings.setValue(QString("%1/token").arg(kSettingsGroup), m_Token);
    settings.setValue(QString("%1/user").arg(kSettingsGroup), m_UserName);
    settings.sync();

    setError(QString());
    setStatus(tr("已登录：%1").arg(m_UserName));
    emit accountChanged();
}

void ZeroplayAccount::applyDevices(const QJsonObject& obj)
{
    QJsonArray arr = obj.value("devices").toArray();
    QVariantList list;
    list.reserve(arr.size());

    for (const QJsonValue& v : arr) {
        QJsonObject d = v.toObject();
        QVariantMap m;
        m.insert("did", d.value("did").toString());
        m.insert("name", d.value("name").toString());
        m.insert("code", d.value("code").toString());
        m.insert("model", d.value("model").toString());
        m.insert("os", d.value("os").toString().isEmpty() ? QStringLiteral("android") : d.value("os").toString());
        m.insert("vip", d.value("vip").toString());
        m.insert("adb", d.value("adb").toBool());
        m.insert("ctrl", d.value("ctrl").toBool());
        m.insert("hasPass", d.value("hasPass").toBool());
        m.insert("online", d.value("online").toBool());
        m.insert("self", d.value("self").toBool());
        m.insert("lastSeen", d.value("lastSeen").toVariant().toLongLong());
        // 直连信息（被控端上报）
        m.insert("addr", d.value("addr").toString());
        m.insert("sport", d.value("sport").toInt(47984));
        m.insert("sun", d.value("sun").toBool());
        list.append(m);
    }

    m_Devices = list;
    emit devicesChanged();
}

void ZeroplayAccount::login(const QString& user, const QString& pass)
{
    if (m_Busy) {
        return;
    }
    setBusy(true);
    setError(QString());
    setStatus(tr("正在登录…"));

    QJsonObject body;
    body.insert("username", user.trimmed());
    body.insert("password", pass);

    postJson(QStringLiteral("/api/login"), body, [this](bool ok, const QJsonObject& obj) {
        setBusy(false);
        if (!ok) {
            setStatus(tr("登录失败"));
            if (m_ErrorText.contains(QStringLiteral("用户名或密码错误"))) {
                setError(tr("用户名或密码错误。如果没有账号，点下方「立即注册」创建一个。"));
            }
            emit loginFailed(m_ErrorText);
            return;
        }
        applyLogin(obj);
        applyDevices(obj);
        emit loginSucceeded();
        refresh();
    });
}

void ZeroplayAccount::registerAccount(const QString& user, const QString& pass)
{
    if (m_Busy) {
        return;
    }
    setBusy(true);
    setError(QString());
    setStatus(tr("正在创建账号…"));

    QJsonObject body;
    body.insert("username", user.trimmed());
    body.insert("password", pass);

    postJson(QStringLiteral("/api/register"), body, [this](bool ok, const QJsonObject& obj) {
        setBusy(false);
        if (!ok) {
            setStatus(tr("注册失败"));
            emit loginFailed(m_ErrorText);
            return;
        }
        applyLogin(obj);
        applyDevices(obj);
        emit loginSucceeded();
        refresh();
    });
}

void ZeroplayAccount::logout()
{
    m_Token.clear();
    m_UserName.clear();
    m_Devices.clear();
    m_PendingAddr.clear();
    m_PendingIndex = -1;

    QSettings settings;
    settings.remove(QString("%1/token").arg(kSettingsGroup));
    settings.remove(QString("%1/user").arg(kSettingsGroup));
    settings.sync();

    setStatus(QString());
    setError(QString());
    emit accountChanged();
    emit devicesChanged();
}

void ZeroplayAccount::refresh()
{
    if (m_Token.isEmpty() || m_Busy) {
        return;
    }
    setBusy(true);
    setStatus(tr("正在同步设备…"));

    QJsonObject body;
    body.insert("token", m_Token);

    postJson(QStringLiteral("/api/dev/list"), body, [this](bool ok, const QJsonObject& obj) {
        setBusy(false);
        if (!ok) {
            // token 失效：自动登出，让界面回到登录页
            QJsonValue code;
            if (m_ErrorText.contains(tr("登录")) || m_ErrorText.contains(QStringLiteral("token")) ||
                m_ErrorText.contains(QStringLiteral("账号"))) {
                logout();
            }
            setStatus(tr("同步失败"));
            return;
        }
        // 服务器可能带回更新的用户信息
        if (obj.contains("user")) {
            QString u = obj.value("user").toString();
            if (!u.isEmpty() && u != m_UserName) {
                m_UserName = u;
                emit accountChanged();
            }
        }
        applyDevices(obj);
        setError(QString());
        setStatus(tr("%1 台设备").arg(m_Devices.size()));
    });
}

QString ZeroplayAccount::deviceAddress(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return QString();
    }
    QVariantMap m = m_Devices.at(index).toMap();
    QString addr = m.value("addr").toString().trimmed();

    // 没有上报局域网地址时，退回组网虚拟 IP（同一 zeroplay 组网内可直接访问）
    if (addr.isEmpty()) {
        QString vip = m.value("vip").toString().trimmed();
        if (!vip.isEmpty() && vip.contains('.')) {
            addr = vip;
        }
    }

    if (addr.isEmpty()) {
        return QString();
    }
    int sport = m.value("sport").toInt();
    if (sport <= 0) {
        sport = 47984;
    }
    // 过滤掉"未组网"这类占位文本
    bool numeric = true;
    for (const QChar& c : addr) {
        if (!(c.isDigit() || c == '.' || c == ':')) {
            numeric = false;
            break;
        }
    }
    if (!numeric) {
        return QString();
    }

    // 已带端口则原样返回
    if (addr.contains(':')) {
        return addr;
    }
    return QStringLiteral("%1:%2").arg(addr).arg(sport);
}

QString ZeroplayAccount::deviceName(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return QString();
    }
    return m_Devices.at(index).toMap().value("name").toString();
}

QString ZeroplayAccount::deviceCodeText(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return QString();
    }
    QString code = m_Devices.at(index).toMap().value("code").toString();
    if (code.size() != 9) {
        return code;
    }
    return QStringLiteral("%1 %2 %3").arg(code.mid(0, 3), code.mid(3, 3), code.mid(6, 3));
}

QString ZeroplayAccount::deviceOsText(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return QString();
    }
    QVariantMap m = m_Devices.at(index).toMap();
    QString os = m.value("os").toString().toLower();
    if (m.value("sun").toBool() || os == QLatin1String("windows") || os == QLatin1String("linux")) {
        return os == QLatin1String("linux") ? tr("Linux 电脑") : tr("Windows 电脑");
    }
    if (os == QLatin1String("android")) {
        return tr("Android 手机");
    }
    return os;
}

bool ZeroplayAccount::deviceOnline(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return false;
    }
    return m_Devices.at(index).toMap().value("online").toBool();
}

bool ZeroplayAccount::deviceDirect(int index) const
{
    if (index < 0 || index >= m_Devices.size()) {
        return false;
    }
    return !m_Devices.at(index).toMap().value("addr").toString().isEmpty();
}

void ZeroplayAccount::beginConnect(int index)
{
    m_PendingAddr = deviceAddress(index);
    m_PendingIndex = index;
    if (m_PendingAddr.isEmpty()) {
        setError(tr("这台设备还没有上报可直连地址，请确认被控端已启动"));
    }
}
