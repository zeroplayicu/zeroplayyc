#include "zeroplayhost.h"

#include <QCryptographicHash>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QNetworkProxy>
#include <QProcessEnvironment>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSslError>
#include <QSysInfo>
#include <QTcpSocket>
#include <QTime>
#include <QUrl>
#include <QDebug>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

// 本机在局域网里的 IPv4：默认路由探测 + 网卡打分（和 Go 端逻辑一致）
//
// 关键点：装了 Docker / 虚拟机的机器上，docker0（172.17.0.1）、virbr0 这类
// 虚拟网卡也会报一个"内网地址"，但它对其它设备根本不可达。所以先问内核：
// 访问公网时实际走哪张网卡，那个地址才是别人能连上的地址。
QString pickLanAddr()
{
    QString routeIp;
    {
        QUdpSocket probe;
        // UDP connect 不会真的发包，只是让内核选路并绑定本地地址
        probe.connectToHost(QHostAddress(QStringLiteral("223.5.5.5")), 53);
        if (probe.state() == QAbstractSocket::ConnectedState) {
            routeIp = probe.localAddress().toString();
        }
    }

    QString best;
    int bestScore = -1;

    const QList<QNetworkInterface> ifaces = QNetworkInterface::allInterfaces();
    for (const QNetworkInterface& ifc : ifaces) {
        const QNetworkInterface::InterfaceFlags f = ifc.flags();
        if (!(f & QNetworkInterface::IsUp) || (f & QNetworkInterface::IsLoopBack)) {
            continue;
        }

        // 虚拟网卡降权：名字命中这些前缀的，基本不是别人能访问到的地址
        const QString name = ifc.name().toLower();
        const bool virtualNic =
            name.startsWith(QStringLiteral("docker")) ||
            name.startsWith(QStringLiteral("br-")) ||
            name.startsWith(QStringLiteral("veth")) ||
            name.startsWith(QStringLiteral("virbr")) ||
            name.startsWith(QStringLiteral("vmnet")) ||
            name.startsWith(QStringLiteral("tun")) ||
            name.startsWith(QStringLiteral("tap")) ||
            name.startsWith(QStringLiteral("wg")) ||
            name.startsWith(QStringLiteral("utun")) ||
            name.startsWith(QStringLiteral("zt")) ||
            name.startsWith(QStringLiteral("tailscale"));

        const QList<QNetworkAddressEntry> entries = ifc.addressEntries();
        for (const QNetworkAddressEntry& e : entries) {
            const QHostAddress ip = e.ip();
            if (ip.protocol() != QAbstractSocket::IPv4Protocol) {
                continue;
            }
            const QString s = ip.toString();
            if (s.startsWith(QStringLiteral("169.254")) || ip.isLoopback()) {
                continue;
            }

            int score = 1;
            if (s.startsWith(QStringLiteral("192.168."))) {
                score = 10;
            } else if (s.startsWith(QStringLiteral("10."))) {
                score = 9;
            } else if (s.startsWith(QStringLiteral("172."))) {
                bool ok = false;
                const int second = s.section('.', 1, 1).toInt(&ok);
                if (ok && second >= 16 && second <= 31) {
                    score = 6;
                }
            }

            // 默认路由出口地址最高优先，虚拟网卡直接压到最低
            if (!routeIp.isEmpty() && s == routeIp) {
                score += 30;
            }
            if (virtualNic) {
                score -= 20;
            }

            if (score > bestScore) {
                bestScore = score;
                best = s;
            }
        }
    }
    return best;
}

QString machineDid()
{
    QCryptographicHash h(QCryptographicHash::Sha1);
    h.addData(QSysInfo::prettyProductName().toUtf8());
    h.addData("|");
    h.addData(QHostInfo::localHostName().toUtf8());
    QFile mid(QStringLiteral("/etc/machine-id"));
    if (mid.open(QIODevice::ReadOnly)) {
        h.addData(mid.readAll());
        mid.close();
    }
#ifdef Q_OS_WIN
    h.addData(qgetenv("COMPUTERNAME"));
    h.addData(qgetenv("PROCESSOR_IDENTIFIER"));
#endif
    return QStringLiteral("pc") + QString::fromLatin1(h.result().toHex().left(20));
}

QString randomDigits(int n)
{
    QString s;
    s.reserve(n);
    for (int i = 0; i < n; ++i) {
        s.append(QChar('0' + QRandomGenerator::global()->bounded(10)));
    }
    // 首位避开 0，方便念
    if (!s.isEmpty() && s.at(0) == '0') {
        s[0] = QChar('1' + QRandomGenerator::global()->bounded(9));
    }
    return s;
}

} // namespace

ZeroHost::ZeroHost(QObject* parent)
    : QObject(parent),
      m_Nam(new QNetworkAccessManager(this))
{
    m_Did = machineDid();
    m_LocalAddr = pickLanAddr();
    m_HostName = QHostInfo::localHostName();
    if (m_HostName.isEmpty()) {
        m_HostName = QStringLiteral("我的电脑");
    }
    // 无人值守/专用被控机：环境变量置 1 时启动即进入被控页并自动开启
    m_StartOnHostPage = qEnvironmentVariableIntValue("ZEROPLAY_HOST_MODE") == 1;

    loadLocalState();

    m_ReportTimer.setInterval(25000);
    connect(&m_ReportTimer, &QTimer::timeout, this, &ZeroHost::reportNow);

    m_ReadyTimer.setInterval(700);
    connect(&m_ReadyTimer, &QTimer::timeout, this, &ZeroHost::pollSunshineReady);

    setState(QStringLiteral("未开启"),
             QStringLiteral("开启后别人就能用设备码远程这台电脑"));
}

ZeroHost::~ZeroHost()
{
    killSunshine();
}

void ZeroHost::setServerUrl(const QString& url)
{
    if (m_ServerUrl == url) {
        return;
    }
    m_ServerUrl = url;
    emit serverUrlChanged();
}

void ZeroHost::setToken(const QString& t)
{
    if (m_Token == t) {
        return;
    }
    m_Token = t;
    emit tokenChanged();
    if (m_Token.isEmpty()) {
        m_ReportTimer.stop();
        if (m_Running) {
            stopHost();
        }
    } else if (m_Running) {
        m_PassReported = false;
        scheduleReport();
    }
}

void ZeroHost::setBusy(bool b)
{
    if (m_Busy == b) {
        return;
    }
    m_Busy = b;
    emit busyChanged();
}

void ZeroHost::setState(const QString& title, const QString& sub)
{
    if (m_StateText == title && m_SubText == sub) {
        return;
    }
    m_StateText = title;
    m_SubText = sub;
    emit stateChanged();
}

void ZeroHost::appendLog(const QString& line)
{
    if (line.trimmed().isEmpty()) {
        return;
    }
    QString stamp = QStringLiteral("[%1] ").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")));
    m_LogText = stamp + line.trimmed() + QStringLiteral("\n") + m_LogText;
    if (m_LogText.size() > 4000) {
        m_LogText = m_LogText.left(4000);
    }
    emit logChanged();
}

// ---------------------------------------------------------------- 路径与状态

QString ZeroHost::dataDir() const
{
    QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (base.isEmpty()) {
        base = QDir::homePath() + QStringLiteral("/.zeroplay");
    }
    const QString d = base + QStringLiteral("/host");
    QDir().mkpath(d);
    return d;
}

bool ZeroHost::locateSunshine()
{
#ifdef Q_OS_WIN
    const QString exe = QStringLiteral("sunshine.exe");
#else
    const QString exe = QStringLiteral("sunshine");
#endif

    QString appDir = QCoreApplication::applicationDirPath();
    const QStringList tries = {
        appDir + QStringLiteral("/host/") + exe,
        appDir + QStringLiteral("/") + exe,
        appDir + QStringLiteral("/../host/") + exe,
    };
    for (const QString& p : tries) {
        QFileInfo fi(p);
        if (fi.exists() && fi.isFile()) {
            m_SunshinePath = fi.absoluteFilePath();
            return true;
        }
    }
    // 最后在 PATH 里找
    const QString inPath = QStandardPaths::findExecutable(exe);
    if (!inPath.isEmpty()) {
        m_SunshinePath = inPath;
        return true;
    }
    m_SunshinePath.clear();
    return false;
}

bool ZeroHost::loadLocalState()
{
    QFile f(dataDir() + QStringLiteral("/host.json"));
    if (!f.open(QIODevice::ReadOnly)) {
        m_AccessCode = randomDigits(6);
        saveLocalState();
        return true;
    }
    const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
    f.close();

    if (o.contains(QStringLiteral("did"))) {
        m_Did = o.value(QStringLiteral("did")).toString(m_Did);
    }
    m_AccessCode = o.value(QStringLiteral("accessCode")).toString();
    m_SunUser = o.value(QStringLiteral("sunUser")).toString(m_SunUser);
    m_SunPass = o.value(QStringLiteral("sunPass")).toString();
    if (m_AccessCode.isEmpty()) {
        m_AccessCode = randomDigits(6);
        saveLocalState();
    }
    emit infoChanged();
    return true;
}

void ZeroHost::saveLocalState()
{
    QJsonObject o;
    o.insert(QStringLiteral("did"), m_Did);
    o.insert(QStringLiteral("accessCode"), m_AccessCode);
    o.insert(QStringLiteral("sunUser"), m_SunUser);
    o.insert(QStringLiteral("sunPass"), m_SunPass);
    o.insert(QStringLiteral("name"), m_HostName);

    QFile f(dataDir() + QStringLiteral("/host.json"));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(o).toJson(QJsonDocument::Indented));
        f.close();
    }
}

void ZeroHost::regenerateAccessCode()
{
    m_AccessCode = randomDigits(6);
    saveLocalState();
    m_PassReported = false;
    emit infoChanged();
    emit notify(tr("新的协助密码：%1").arg(m_AccessCode));
    if (m_Running) {
        reportAccessPass();
    }
}

void ZeroHost::copyInfo()
{
    emit notify(tr("设备码 %1 · 协助密码 %2").arg(m_DeviceCode, m_AccessCode));
}

// ---------------------------------------------------------------- 启停

void ZeroHost::syncWithAccount()
{
    if (m_Token.isEmpty()) {
        if (m_Running) {
            stopHost();
        }
        setState(QStringLiteral("未登录"),
                 QStringLiteral("登录账号后自动开启被控服务"));
        return;
    }
    if (!m_Running) {
        startHost();
    }
}

void ZeroHost::setEnabled(bool on)
{
    if (on) {
        startHost();
    } else {
        stopHost();
    }
}

void ZeroHost::startHost()
{
    if (m_Running || m_Busy) {
        return;
    }
    setBusy(true);

    if (!locateSunshine()) {
        setBusy(false);
        setState(QStringLiteral("缺少被控组件"),
                 QStringLiteral("程序目录缺少 host/sunshine，请重新安装完整包"));
        appendLog(tr("找不到内置 sunshine 可执行文件"));
        emit notify(tr("缺少 host/sunshine，无法开启被控"));
        return;
    }

    appendLog(tr("启动被控服务：%1").arg(m_SunshinePath));
    launchSunshine();

    setRunning(true);
    setBusy(false);
    m_PassReported = false;
    scheduleReport();
}

void ZeroHost::stopHost()
{
    if (!m_Running) {
        return;
    }
    m_ReportTimer.stop();
    m_ReadyTimer.stop();
    killSunshine();
    setRunning(false);
    m_SunshineReady = false;
    emit sunshineChanged();
    setState(QStringLiteral("已关闭"),
             QStringLiteral("开启后别人就能用设备码远程这台电脑"));
    appendLog(tr("被控服务已关闭"));
}

void ZeroHost::setRunning(bool r)
{
    if (m_Running == r) {
        return;
    }
    m_Running = r;
    emit runningChanged();
    if (r) {
        setState(QStringLiteral("正在启动…"),
                 QStringLiteral("正在准备远程画面服务"));
    }
}

void ZeroHost::launchSunshine()
{
    if (m_Proc) {
        killSunshine();
    }

    const QString dir = dataDir();
    const QString conf = dir + QStringLiteral("/sunshine.conf");

    // 首次运行写一份默认配置：Linux 走 x11 抓屏，Windows 走默认 dxgi
    if (!QFileInfo::exists(conf)) {
        QFile f(conf);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QString body;
#ifndef Q_OS_WIN
            body += QStringLiteral("capture = x11\n");
            body += QStringLiteral("encoder = software\n");
#endif
            body += QStringLiteral("port = 47989\n");
            body += QStringLiteral("origin_web_ui_allowed = lan\n");
            body += QStringLiteral("upnp = off\n");
            body += QStringLiteral("min_log_level = info\n");
            if (!m_HostName.isEmpty()) {
                body += QStringLiteral("sunshine_name = %1\n").arg(m_HostName);
            }
            f.write(body.toUtf8());
            f.close();
        }
    }

    // 配置目录隔离：
    //   Linux   —— 用 XDG_CONFIG_HOME 把整个配置目录指到程序自己目录下
    //   Windows —— Sunshine 固定在 %PROGRAMDATA%\Sunshine，只能沿用系统位置
    const QString xdgDir = dir + QStringLiteral("/xdg");
    QDir().mkpath(xdgDir);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
#ifndef Q_OS_WIN
    env.insert(QStringLiteral("XDG_CONFIG_HOME"), xdgDir);
#endif

    // 控制端自动配对用的是约定凭据 admin / zeropl123。
    // Sunshine 首次运行会随机生成 Web 凭据，这里在启动前统一改成约定值，
    // 否则自动提交 PIN 会因 401 失败。
#ifdef Q_OS_WIN
    // Windows 的 state 固定在 %PROGRAMDATA%\Sunshine\config 下
    const QString stateFile = QString::fromLocal8Bit(qgetenv("PROGRAMDATA"))
                              + QStringLiteral("/Sunshine/config/sunshine_state.json");
#else
    const QString stateFile = xdgDir + QStringLiteral("/sunshine/sunshine_state.json");
#endif
    if (!QFileInfo::exists(stateFile)) {
        QProcess creds;
        creds.setWorkingDirectory(dir);
        creds.setProcessEnvironment(env);
        creds.setProcessChannelMode(QProcess::MergedChannels);
        creds.start(m_SunshinePath,
                    QStringList{ conf,
                                 QStringLiteral("--creds"),
                                 QStringLiteral("admin"), QStringLiteral("zeropl123") });
        if (creds.waitForFinished(20000)) {
            appendLog(tr("已初始化本机远程服务凭据"));
        }
        else {
            creds.kill();
            appendLog(tr("远程服务凭据初始化超时，稍后重试"));
        }
        m_SunUser = QStringLiteral("admin");
        m_SunPass = QStringLiteral("zeropl123");
        saveLocalState();
    }

    m_Proc = new QProcess(this);
    m_Proc->setProcessEnvironment(env);
    m_Proc->setWorkingDirectory(dir);
    m_Proc->setProcessChannelMode(QProcess::MergedChannels);

    QStringList args;
    // Sunshine 的配置文件是位置参数（不是 --config）
    args << conf;

    connect(m_Proc, &QProcess::readyReadStandardOutput, this, [this]() {
        const QString out = QString::fromLocal8Bit(m_Proc->readAllStandardOutput());
        for (const QString& line : out.split('\n')) {
            if (line.trimmed().isEmpty()) {
                continue;
            }
            appendLog(line);
            // 首次运行 Sunshine 会打印随机用户名/密码，抓下来做自动配对
            static const QRegularExpression reUser(QStringLiteral("(?i)^\\s*(?:\\[[^\\]]*\\]\\s*)?\\w*:?\\s*Username:\\s*(\\S+)"));
            static const QRegularExpression rePass(QStringLiteral("(?i)^\\s*(?:\\[[^\\]]*\\]\\s*)?\\w*:?\\s*Password:\\s*(\\S+)"));
            const QRegularExpressionMatch mu = reUser.match(line);
            if (mu.hasMatch()) {
                m_SunUser = mu.captured(1);
                saveLocalState();
            }
            const QRegularExpressionMatch mp = rePass.match(line);
            if (mp.hasMatch()) {
                m_SunPass = mp.captured(1);
                saveLocalState();
            }
        }
    });

    connect(m_Proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this](int code, QProcess::ExitStatus status) {
                Q_UNUSED(status)
                appendLog(tr("sunshine 退出，code=%1").arg(code));
                if (m_Running) {
                    m_SunshineReady = false;
                    emit sunshineChanged();
                    setState(QStringLiteral("服务异常退出"),
                             QStringLiteral("正在尝试重启…"));
                    QTimer::singleShot(2500, this, [this]() {
                        if (m_Running) {
                            launchSunshine();
                            m_ReadyProbe = 0;
                            m_ReadyTimer.start();
                        }
                    });
                }
            });

    connect(m_Proc, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
        appendLog(tr("sunshine 启动失败：%1").arg(static_cast<int>(e)));
    });

#ifdef Q_OS_WIN
    m_Proc->setCreateProcessArgumentsModifier(
        [](QProcess::CreateProcessArguments* args) {
            args->flags |= CREATE_NO_WINDOW;
            args->startupInfo->dwFlags |= STARTF_USESHOWWINDOW;
            args->startupInfo->wShowWindow = SW_HIDE;
        });
#endif

    m_Proc->start(m_SunshinePath, args);

    m_ReadyProbe = 0;
    m_ReadyTimer.start();
}

void ZeroHost::killSunshine()
{
    if (!m_Proc) {
        return;
    }
    m_Proc->disconnect(this);
    if (m_Proc->state() != QProcess::NotRunning) {
        m_Proc->terminate();
        if (!m_Proc->waitForFinished(2500)) {
            m_Proc->kill();
            m_Proc->waitForFinished(1500);
        }
    }
    m_Proc->deleteLater();
    m_Proc = nullptr;
}

void ZeroHost::pollSunshineReady()
{
    if (++m_ReadyProbe > 40) { // ~28 秒
        m_ReadyTimer.stop();
        if (m_Running && !m_SunshineReady) {
            setState(QStringLiteral("服务启动超时"),
                     QStringLiteral("请查看下方日志，或重装完整包"));
        }
        return;
    }

    // 用 TCP 探一下 47984（HTTPS 串流端口）
    QTcpSocket probe;
    probe.connectToHost(QStringLiteral("127.0.0.1"), 47984);
    const bool up = probe.waitForConnected(300);
    probe.abort();

    if (up && !m_SunshineReady) {
        m_SunshineReady = true;
        emit sunshineChanged();
        m_ReadyTimer.stop();
        parseCredsFromLog();
        m_PassReported = false;
        scheduleReport();
        reportAccessPass();
        appendLog(tr("被控服务已就绪"));
    }

    if (m_SunshineReady) {
        m_ReadyTimer.stop();
    }
}

// sunshine 的默认密码有时只写进日志文件，兜底再解析一次
void ZeroHost::parseCredsFromLog()
{
    if (!m_SunPass.isEmpty()) {
        return;
    }
    QFile f(dataDir() + QStringLiteral("/sunshine.log"));
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QString all = QString::fromUtf8(f.readAll());
    f.close();

    static const QRegularExpression reUser(QStringLiteral("Username:\\s*(\\S+)"));
    static const QRegularExpression rePass(QStringLiteral("Password:\\s*(\\S+)"));
    const QRegularExpressionMatch mu = reUser.match(all);
    const QRegularExpressionMatch mp = rePass.match(all);
    if (mu.hasMatch()) {
        m_SunUser = mu.captured(1);
    }
    if (mp.hasMatch()) {
        m_SunPass = mp.captured(1);
    }
    if (!m_SunPass.isEmpty()) {
        saveLocalState();
        appendLog(tr("已取得本机串流凭据"));
    }
}

void ZeroHost::probeLanAddr()
{
    const QString a = pickLanAddr();
    if (!a.isEmpty() && a != m_LocalAddr) {
        m_LocalAddr = a;
        emit infoChanged();
    }
}

// ---------------------------------------------------------------- 上报

void ZeroHost::scheduleReport()
{
    if (!m_Running || m_Token.isEmpty()) {
        return;
    }
    m_ReportTimer.start();
    QTimer::singleShot(400, this, &ZeroHost::reportNow);
}

void ZeroHost::reportNow()
{
    if (m_Token.isEmpty() || m_ServerUrl.isEmpty()) {
        return;
    }
    probeLanAddr();

    QJsonObject body;
    body.insert(QStringLiteral("token"), m_Token);
    body.insert(QStringLiteral("did"), m_Did);
    body.insert(QStringLiteral("name"), m_HostName);
    body.insert(QStringLiteral("model"), QStringLiteral("%1/%2")
                .arg(QSysInfo::kernelType(), QSysInfo::currentCpuArchitecture()));
#ifdef Q_OS_WIN
    body.insert(QStringLiteral("os"), QStringLiteral("windows"));
#elif defined(Q_OS_MACOS)
    body.insert(QStringLiteral("os"), QStringLiteral("macos"));
#else
    body.insert(QStringLiteral("os"), QStringLiteral("linux"));
#endif
    body.insert(QStringLiteral("addr"), m_LocalAddr);
    body.insert(QStringLiteral("sport"), 47984);
    body.insert(QStringLiteral("sun"), m_SunshineReady);
    body.insert(QStringLiteral("adb"), m_Running);
    body.insert(QStringLiteral("ctrl"), true);

    QUrl url(m_ServerUrl + QStringLiteral("/api/dev/hello"));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(12000);

    QNetworkReply* reply = m_Nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (++m_ReportFails == 1) {
                appendLog(tr("上报设备失败：%1").arg(reply->errorString()));
            }
            return;
        }
        m_ReportFails = 0;
        onReportReply(reply);
    });
}

void ZeroHost::onReportReply(QNetworkReply* reply)
{
    const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
    if (!obj.value(QStringLiteral("ok")).toBool(false)) {
        const QString err = obj.value(QStringLiteral("error")).toString();
        if (!err.isEmpty()) {
            appendLog(tr("服务端拒绝上报：%1").arg(err));
        }
        return;
    }

    const QJsonArray devs = obj.value(QStringLiteral("devices")).toArray();
    for (const QJsonValue& v : devs) {
        const QJsonObject d = v.toObject();
        if (!d.value(QStringLiteral("self")).toBool(false)) {
            continue;
        }
        const QString code = d.value(QStringLiteral("code")).toString();
        if (!code.isEmpty() && code != m_DeviceCode) {
            m_DeviceCode = code;
            emit infoChanged();
        }
        const QString nm = d.value(QStringLiteral("name")).toString();
        if (!nm.isEmpty() && nm != m_HostName) {
            m_HostName = nm;
            emit infoChanged();
        }
        break;
    }

    if (m_SunshineReady) {
        setState(QStringLiteral("可被远程控制"),
                 m_LocalAddr.isEmpty()
                     ? QStringLiteral("已在线，等待控制端连接")
                     : QStringLiteral("局域网地址 %1 · 端口 47984").arg(m_LocalAddr));
    }
}

// 把协助密码登记到服务端，跨账号连接时校验
void ZeroHost::reportAccessPass()
{
    if (m_Token.isEmpty() || m_ServerUrl.isEmpty() || m_AccessCode.isEmpty()) {
        return;
    }
    if (m_PassReported) {
        return;
    }

    QJsonObject body;
    body.insert(QStringLiteral("token"), m_Token);
    body.insert(QStringLiteral("did"), m_Did);
    body.insert(QStringLiteral("pass"), m_AccessCode);

    QUrl url(m_ServerUrl + QStringLiteral("/api/dev/pass"));
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(10000);

    QNetworkReply* reply = m_Nam->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            // 设备可能还没登记完，下一轮心跳再试
            QTimer::singleShot(6000, this, &ZeroHost::reportAccessPass);
            return;
        }
        m_PassReported = true;
        appendLog(tr("协助密码已同步到服务端"));
    });
}
