# zerloplayyc

一个程序，两种身份：**控制别人的电脑**，也**让别人控制这台电脑**。

Windows / Linux 桌面端，Qt 6 + QML 编写，基于 [moonlight-qt](https://github.com/moonlight-stream/moonlight-qt) 6.2.0 改造（GPL-3.0）。

> An open-source remote desktop client built on moonlight-qt. One binary works as both controller and host.

---

## 它解决什么问题

传统串流方案要自己配 Sunshine、记 IP、手输配对 PIN，四步里有三步会卡住。zeroplayyc 把这些压成一步：

1. 控制端登录账号
2. 设备列表里点一下目标机器
3. 连上了

被控端只需要打开一个开关，程序会自己拉起内置串流服务、上报地址、生成 9 位设备码。配对 PIN 由控制端在后台自动提交，不需要人工输入。

## 功能

| 能力 | 说明 |
|---|---|
| 账号体系 | 登录 / 注册 / 记住登录态，掉线自动恢复 |
| 设备列表 | 15 秒轮询在线状态，显示设备码与连通地址 |
| 双身份切换 | 首页一键在「控制别人」和「本机被控」之间切换 |
| 自动配对 | 控制端后台把 PIN 提交给对端 Sunshine，免手输 |
| 内置被控服务 | 自带 Sunshine 子进程管理，被控端无需单独安装 |
| 设备码连接 | 9 位设备码，跨网络也能输入连接 |
| 串流能力 | 硬件解码、H.264 / HEVC / AV1（沿用 Moonlight 全部能力） |

## 界面

- `ZeroHome.qml` —— 登录卡片 + 设备卡片 + 身份切换
- `ZeroHostView.qml` —— 本机被控页：开关、设备码、协助密码、运行日志
- 其余界面沿用 Moonlight 原版（设置、串流、输入映射等）

## 下载

| 包 | 适用场景 |
|---|---|
| `zeroplayyc-setup-x.y.z.exe` | **安装版**：向导装到 `Program Files`，创建开始菜单与桌面快捷方式，可选放行防火墙，带卸载项 |
| `zeroplayyc-win64.zip` | **便携版**：解压即用，不写注册表，适合放 U 盘或临时机器 |

两者内容一致（都含 Qt 运行时与内置 Sunshine），区别只在安装方式。

## 构建

### Windows

需要 **Qt 6.5+ (MSVC 2022 64-bit)** 与 **Visual Studio 2022 Build Tools**。

```powershell
# 在 "x64 Native Tools Command Prompt for VS 2022" 里
$env:QTDIR = "C:\Qt\6.6.3\msvc2019_64"
.\build-windows.ps1
```

脚本会编译、跑 `windeployqt`、复制 SDL2 / ffmpeg / opus 等运行时 DLL、下载 Sunshine 便携包，产出 `dist\zeroplay-control\` 目录。

需要安装包时再跑一次 Inno Setup：

```powershell
& "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DMyAppVersion=1.0.1 installer\zeroplayyc.iss
```

产物在 `out\zeroplayyc-setup-1.0.1.exe`。

也支持 GitHub Actions 云构建，见 `.github/workflows/build-windows.yml`，推 tag 或在 Actions 页面手动触发，会同时产出 zip 与安装包。

### Linux

```bash
sudo apt install qt6-base-dev qt6-declarative-dev qt6-svg-dev \
                 libsdl2-dev libsdl2-ttf-dev libssl-dev libopus-dev \
                 libavcodec-dev libavutil-dev libswscale-dev libplacebo-dev \
                 libdrm-dev libva-dev libx11-dev
mkdir build && cd build
qmake6 ../moonlight-qt.pro CONFIG+=release
make -j"$(nproc)"
```

产物 `build/app/moonlight`，改名为 `zeroplay-control`，旁边放 `host/sunshine` 即可。

## 架构

```
┌──────────────┐   HTTP    ┌──────────────────┐   HTTP   ┌──────────────┐
│   控制端      │ ────────> │    账号服务       │ <─────── │    被控端      │
│ zeroplay-    │  login    │  /api/login      │  hello   │ zeroplay-    │
│ control      │  dev/list │  /api/dev/list   │  dev/    │ control      │
└──────┬───────┘           └──────────────────┘  hello    └──────┬───────┘
       │                                                          │
       │              Moonlight 串流协议 (RTSP + 视频流)            │
       └──────────────────────────────────────────────────────────┘
                              被控端内置 Sunshine
```

### 客户端使用的接口

| 接口 | 方法 | 作用 |
|---|---|---|
| `/api/login` | POST | 账号登录，返回 token 与用户信息 |
| `/api/dev/list` | POST | 拉取该账号下的设备列表与在线状态 |
| `/api/dev/hello` | POST | 被控端上报：设备码、内网/公网地址、端口 |
| `/api/dev/pass` | POST | 被控端上报协助密码（用于陌生设备临时连接） |

账号服务地址默认内置，也可在设置里改（存于 `QSettings` 的 `zeroplay/server`）。

## 目录结构

```
app/
  backend/
    zeroplayaccount.{h,cpp}    账号登录、设备列表、地址解析
    zeroplayautopair.{h,cpp}   自动提交配对 PIN
    zeroplayhost.{h,cpp}       被控端：Sunshine 子进程与状态上报
  gui/
    ZeroHome.qml               首页（登录 + 设备卡片）
    ZeroHostView.qml           本机被控页
build-windows.ps1              Windows 一键构建
setup-deps.ps1 / .py           Windows 依赖准备
moonlight-common-c/            串流协议实现（上游子模块）
qmdnsengine/                   mDNS 发现（上游子模块）
```

## 被控端的约定

1. **Sunshine 管理凭据固定为 `admin` / `zeropl123`**
   控制端自动配对需要登录对端 Sunshine 的 `/api/pin`，两端必须使用同一组凭据。程序首次启动被控服务时会执行 `sunshine --creds admin zerlopl123` 完成设置。

2. **端口 47989 / 47984 / 47990 沿用 Moonlight 协议默认值**
   本机若已有 Sunshine 在运行会端口冲突，需先退出。

## 环境变量

| 变量 | 作用 |
|---|---|
| `ZEROPLAY_HOST_MODE=1` | 启动即进入「本机被控」页并自动开启被控服务 |

`run.sh --host`、`run-host.bat` 都是这套逻辑的封装。

## 安全模型与已知限制

这个项目面向自建服务的小规模使用，**不适合直接暴露在公网做商业服务**。已知限制：

- **账号服务走明文 HTTP**：登录密码与 token 可被中间人截获。生产部署请置于 TLS 之后。
- **Sunshine 管理凭据是全局约定值**：知道约定口令且能访问 47990 端口的人可登录被控端管理界面。建议被控端只在内网使用，或后续改为按设备动态下发凭据。
- **串流链路加密沿用 Moonlight 协议**：视频流本身有加密，但设备发现与信令的信任模型与上游一致。
- **无失败登录锁定**：账号服务未实现速率限制。

如果你要把它用在敏感环境，以上四条都需要先改。

## 第三方与许可

本项目是 [moonlight-qt](https://github.com/moonlight-stream/moonlight-qt) 6.2.0 的衍生作品，遵循 **GPL-3.0**，完整许可证见 `LICENSE`。

- `moonlight-common-c/` —— Moonlight 串流协议（GPL-3.0）
- `qmdnsengine/` —— mDNS 服务发现（MIT）
- `h264bitstream/` —— H.264 码流解析（LGPL-2.1）
- `AntiHooking/` —— 注入防护（上游组件）
- 被控端串流服务为 [Sunshine](https://github.com/LizardByte/Sunshine)（GPL-3.0），独立分发，不包含在本仓库中，由构建脚本按需下载

原始 Moonlight 项目的版权归其作者所有。修改部分同样以 GPL-3.0 发布。
