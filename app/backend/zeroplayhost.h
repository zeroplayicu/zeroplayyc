#pragma once

#include <QObject>
#include <QProcess>
#include <QString>
#include <QTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QJsonObject>

// ZeroHost：把「被控端」合进控制端程序里。
//
// 一个程序两种身份：
//   · 控制别人 —— moonlight 串流引擎（原有能力）
//   · 被别人控 —— 拉起内置 sunshine 子进程 + 定时向服务端上报可直连地址
//
// 内置 sunshine 以子进程方式运行，配置/证书放在程序数据目录的 host/ 下，
// 用户完全看不到命令行窗口，开关只有 UI 上一个按钮。
class ZeroHost : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool running READ isRunning NOTIFY runningChanged)
    Q_PROPERTY(bool busy READ busy NOTIFY busyChanged)
    Q_PROPERTY(bool sunshineReady READ sunshineReady NOTIFY sunshineChanged)
    Q_PROPERTY(QString deviceCode READ deviceCode NOTIFY infoChanged)
    Q_PROPERTY(QString accessCode READ accessCode NOTIFY infoChanged)
    Q_PROPERTY(QString localAddr READ localAddr NOTIFY infoChanged)
    Q_PROPERTY(QString hostName READ hostName NOTIFY infoChanged)
    Q_PROPERTY(QString stateText READ stateText NOTIFY stateChanged)
    Q_PROPERTY(QString subText READ subText NOTIFY stateChanged)
    Q_PROPERTY(QString logText READ logText NOTIFY logChanged)
    Q_PROPERTY(QString serverUrl READ serverUrl WRITE setServerUrl NOTIFY serverUrlChanged)
    Q_PROPERTY(QString token READ token WRITE setToken NOTIFY tokenChanged)
    // 仅供 UI 判断初始页：以被控模式启动时直接打开「本机被控」
    Q_PROPERTY(bool startOnHostPage READ startOnHostPage CONSTANT)

public:
    explicit ZeroHost(QObject* parent = nullptr);
    ~ZeroHost() override;

    bool isRunning() const { return m_Running; }
    bool busy() const { return m_Busy; }
    bool sunshineReady() const { return m_SunshineReady; }
    QString deviceCode() const { return m_DeviceCode; }
    QString accessCode() const { return m_AccessCode; }
    QString localAddr() const { return m_LocalAddr; }
    QString hostName() const { return m_HostName; }
    QString stateText() const { return m_StateText; }
    QString subText() const { return m_SubText; }
    QString logText() const { return m_LogText; }
    QString serverUrl() const { return m_ServerUrl; }
    QString token() const { return m_Token; }
    bool startOnHostPage() const { return m_StartOnHostPage; }

    void setServerUrl(const QString& url);
    void setToken(const QString& t);

    // 账号登录状态变化时由 QML 调用：登录了就自动开启被控、登出就关掉
    Q_INVOKABLE void syncWithAccount();

    Q_INVOKABLE void startHost();
    Q_INVOKABLE void stopHost();
    Q_INVOKABLE void setEnabled(bool on);
    Q_INVOKABLE void regenerateAccessCode();
    Q_INVOKABLE void copyInfo();

signals:
    void runningChanged();
    void busyChanged();
    void sunshineChanged();
    void infoChanged();
    void stateChanged();
    void logChanged();
    void serverUrlChanged();
    void tokenChanged();
    void notify(const QString& text);

private:
    void setRunning(bool r);
    void setBusy(bool b);
    void setState(const QString& title, const QString& sub);
    void appendLog(const QString& line);

    bool locateSunshine();
    QString dataDir() const;
    bool loadLocalState();
    void saveLocalState();

    void launchSunshine();
    void killSunshine();
    void pollSunshineReady();
    void parseCredsFromLog();
    void probeLanAddr();

    void scheduleReport();
    void reportNow();
    void onReportReply(QNetworkReply* reply);
    void reportAccessPass();

    QProcess* m_Proc = nullptr;
    QTimer m_ReportTimer;
    QTimer m_ReadyTimer;
    QNetworkAccessManager* m_Nam = nullptr;

    QString m_SunshinePath;
    QString m_ServerUrl;
    QString m_Token;

    QString m_DeviceCode;
    QString m_AccessCode;
    QString m_LocalAddr;
    QString m_HostName;
    QString m_StateText;
    QString m_SubText;
    QString m_LogText;

    QString m_SunUser = QStringLiteral("zeroplay");
    QString m_SunPass;
    QString m_Did;

    bool m_Running = false;
    bool m_Busy = false;
    bool m_SunshineReady = false;
    bool m_PassReported = false;
    bool m_StartOnHostPage = false;
    int m_ReadyProbe = 0;
    int m_ReportFails = 0;
};
