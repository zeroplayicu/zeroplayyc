# zeroplay 远程 —— 源码说明

这是改造过的 [moonlight-qt](https://github.com/moonlight-stream/moonlight-qt) 6.2.0（GPL-3.0）。
一个程序同时是**控制端**和**被控端**。

## 改造了什么

### 新增文件

| 文件 | 作用 |
|---|---|
| `app/backend/zeroplayaccount.{h,cpp}` | 账号登录、设备列表、15 秒刷新、直连地址解析 |
| `app/backend/zeroplayautopair.{h,cpp}` | 自动把配对 PIN 提交给被控端 Sunshine，免手输 |
| `app/backend/zeroplayhost.{h,cpp}` | 被控端：拉起内置 sunshine 子进程、上报地址、管理凭据 |
| `app/gui/ZeroHome.qml` | 新建的首页：登录卡片 + 设备卡片 + 双身份切换 |
| `app/gui/ZeroHostView.qml` | 「本机被控」页：开关、设备码、协助密码、运行日志 |

### 修改文件

| 文件 | 改动 |
|---|---|
| `app/main.cpp` | 注册 `Zeroplay.Account` / `Zeroplay.Host` 单例，初始页改为 `ZeroHome.qml`，品牌名 zeroplay |
| `app/gui/main.qml` | 标题栏、最大化处理，隐藏与新首页重复的顶栏 |
| `app/gui/computermodel.cpp` | `pairComputer()` 里接自动配对，PIN 后台提交 |
| `app/app.pro` | 加入新增源文件与头文件 |
| `app/qml.qrc` | 加入新增 QML |

## 构建

### Linux

```bash
sudo apt install qt6-base-dev qt6-declarative-dev qt6-svg-dev \
                 libsdl2-dev libsdl2-ttf-dev libssl-dev libopus-dev \
                 libavcodec-dev libavutil-dev libswscale-dev libplacebo-dev \
                 libdrm-dev libva-dev libx11-dev
mkdir build && cd build
/usr/bin/qmake6 ../moonlight-qt.pro CONFIG+=release
make -j$(nproc)
```

产物 `build/app/moonlight`，改名为 `zeroplay-control`，
旁边放一个 `host/sunshine`（Sunshine 的本机可执行文件）即可。

### Windows

见 `build-windows.ps1`，脚本会自动编译并下载 Sunshine 放进 `host/`。

需要：Qt 6.5+ MSVC 2022 64-bit、Visual Studio 2022 Build Tools。

## 被控端的两个约定

1. **Web 凭据固定为 `admin` / `zeropl123`**
   控制端自动配对要用它登录 Sunshine 的 `/api/pin`。
   程序在首次启动被控服务时会用 `sunshine --creds admin zeropl123` 设置好。

2. **默认端口 47989 / 47984 / 47990**
   Moonlight 协议固定端口，不要改。
   如果本机已有 Sunshine 在跑，会端口冲突，先退出它。

## 环境变量

| 变量 | 作用 |
|---|---|
| `ZEROPLAY_HOST_MODE=1` | 启动即进入「本机被控」页并自动开启被控服务 |

Linux 下 `run.sh --host`、Windows 下 `run-host.bat` 都是帮你设这个变量。

## 第三方

- `moonlight-common-c/`、`qmdnsengine/`、`h264bitstream/`、`AntiHooking/` 为上游子模块
- 被控端串流服务是 [Sunshine](https://github.com/LizardByte/Sunshine)，独立分发，不在此仓库内
