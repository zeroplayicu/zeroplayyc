# zeroplay 远程 —— Windows 构建脚本
#
# 一个程序两种身份：控制别人（Moonlight 串流）+ 被别人控（内置 Sunshine）。
#
# 用法（在 Windows 上以 PowerShell 运行）：
#   1. 安装 Qt 6.5+ (MSVC 2022 64-bit) 与 Visual Studio 2022 Build Tools
#   2. 打开 "x64 Native Tools Command Prompt for VS 2022" 的 PowerShell
#   3. .\build-windows.ps1
#
# 产物：dist\zeroplay-control\  （双击 run.bat 启动）

$ErrorActionPreference = "Stop"

$QtDir = $env:QTDIR
if (-not $QtDir) {
    $QtDir = "C:\Qt\6.6.0\msvc2019_64"
}
if (-not (Test-Path $QtDir)) {
    Write-Error "找不到 Qt 目录，请设置 QTDIR 环境变量（例如 C:\Qt\6.6.0\msvc2019_64）"
}

Write-Host "== 使用 Qt: $QtDir" -ForegroundColor Cyan

$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
Set-Location $Root

# 拉取子模块（moonlight-common-c / qmdnsengine / h264bitstream）
if (-not (Test-Path "$Root\moonlight-common-c\moonlight-common-c\src")) {
    Write-Host "== 拉取子模块" -ForegroundColor Cyan
    git submodule update --init --recursive --depth 1
}

# 生成构建目录
if (-not (Test-Path "$Root\build-win")) {
    New-Item -ItemType Directory -Path "$Root\build-win" | Out-Null
}
Set-Location "$Root\build-win"

Write-Host "== 生成工程" -ForegroundColor Cyan
& "$QtDir\bin\qmake.exe" ..\moonlight-qt.pro
if ($LASTEXITCODE -ne 0) { Write-Error "qmake 失败" }

Write-Host "== 编译" -ForegroundColor Cyan
& nmake
if ($LASTEXITCODE -ne 0) { Write-Error "编译失败" }

# ---------------------------------------------------------------- 组装发行目录

$Dist = "$Root\dist\zeroplay-control"
Write-Host "== 组装发行目录：$Dist" -ForegroundColor Cyan
New-Item -ItemType Directory -Force -Path "$Dist\host" | Out-Null

Copy-Item "$Root\build-win\app\release\moonlight.exe" "$Dist\zeroplay-control.exe" -Force

# AntiHooking 是本项目自己的 Qt 子项目（app.pro 里 LIBS += -lAntiHooking），
# 编译产物 AntiHooking.dll 既不在 libs\windows 下，windeployqt 也不认，
# 必须从构建输出里取，否则启动直接报「找不到 AntiHooking.dll」。
Write-Host "== 复制 AntiHooking.dll" -ForegroundColor Cyan
$hookDll = Get-ChildItem "$Root\build-win" -Recurse -Filter "AntiHooking.dll" -ErrorAction SilentlyContinue |
           Sort-Object LastWriteTime -Descending | Select-Object -First 1
if ($hookDll) {
    Copy-Item $hookDll.FullName $Dist -Force
    Write-Host "   已复制 $($hookDll.FullName)" -ForegroundColor DarkGray
} else {
    Write-Error "未找到 AntiHooking.dll，发行包会启动失败（检查 AntiHooking 子项目是否编译成功）"
}

Write-Host "== 部署 Qt 运行时" -ForegroundColor Cyan
# --qmldir 必须给：QML 源文件虽然打进了 qrc，但 QtQuick / QtQuick.Controls 这些
# QML 模块的 C++ 插件在 Qt 安装目录的 qml\ 下，windeployqt 只有扫过 --qmldir
# 才知道要部署哪些模块。不给的话 qml\ 目录整个不会出现，启动后 QML 引擎
# 报 module "QtQuick" is not installed，界面出不来。
& "$QtDir\bin\windeployqt.exe" --release --no-translations --qmldir "$Root\app" "$Dist\zeroplay-control.exe"
if ($LASTEXITCODE -ne 0) { Write-Error "windeployqt 失败" }

# MSVC 运行时：windeployqt 的 --compiler-runtime 在构建机上检测到 VC++ 已安装
# 就跳过复制，而 Qt 官方安装包的 bin 里也不带 vcruntime140.dll（它属于 VS 的
# redist 目录），所以目标机没装 VC++ 2015-2022 时加载器直接失败。
# 按 优先级 Qt\bin → VS 的 VCToolsRedistDir → System32 兜底 逐个找。
Write-Host "== 复制 MSVC 运行时" -ForegroundColor Cyan
$crtNames = @("vcruntime140.dll", "vcruntime140_1.dll", "msvcp140.dll")
$crtDirs = @()
$crtDirs += "$QtDir\bin"
if ($env:VCToolsRedistDir) {
    $crtDirs += (Get-ChildItem (Join-Path $env:VCToolsRedistDir "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue |
                 ForEach-Object { $_.FullName })
}
$crtDirs += (Get-ChildItem "C:\Program Files*\Microsoft Visual Studio\*\VC\Redist\MSVC\*\x64" -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue |
             ForEach-Object { $_.FullName })
$crtDirs += "C:\Windows\System32"

foreach ($n in $crtNames) {
    $hit = $null
    foreach ($d in $crtDirs) {
        $p = Join-Path $d $n
        if (Test-Path $p) { $hit = $p; break }
    }
    if ($hit) {
        Copy-Item $hit $Dist -Force
        Write-Host "   $n  <- $hit" -ForegroundColor DarkGray
    } else {
        Write-Error "找不到 $n，目标机缺 VC++ 运行库会启动失败"
    }
}

# ---------------------------------------------------------------- 第三方运行时
# windeployqt 只管 Qt 自己。SDL2 / SDL2_ttf / ffmpeg / opus / OpenSSL / libplacebo
# 这些是链接进来的导入库，运行时必须有对应 DLL，否则启动会报"找不到 SDL2.dll"。

$DepsLib = "$Root\libs\windows\lib\x64"
if (Test-Path $DepsLib) {
    Write-Host "== 复制第三方运行时 DLL" -ForegroundColor Cyan
    $dlls = Get-ChildItem "$DepsLib\*.dll"
    foreach ($d in $dlls) {
        Copy-Item $d.FullName $Dist -Force
    }
    Write-Host "   已复制 $($dlls.Count) 个 DLL" -ForegroundColor DarkGray
} else {
    Write-Warning "未找到 $DepsLib，SDL2/ffmpeg 运行时可能缺失（先跑 setup-deps.ps1）"
}

# ---------------------------------------------------------------- 内置 Sunshine

$SunExe = "$Dist\host\sunshine.exe"
if (-not (Test-Path $SunExe)) {
    Write-Host "== 下载 Sunshine（被控端串流服务）" -ForegroundColor Cyan
    try {
        $rel = Invoke-RestMethod -Uri "https://api.github.com/repos/LizardByte/Sunshine/releases/latest" `
                                 -Headers @{ "User-Agent" = "zeroplay-build" }
        $asset = $rel.assets | Where-Object {
            $_.name -match "portable" -and $_.name -match "zip"
        } | Select-Object -First 1

        if (-not $asset) {
            # 兜底：直接在 releases 页面找 Windows 压缩包
            $asset = $rel.assets | Where-Object {
                $_.name -match "windows" -and $_.name -match "zip"
            } | Select-Object -First 1
        }

        if ($asset) {
            $zip = "$env:TEMP\sunshine-portable.zip"
            Write-Host "   下载 $($asset.name)" -ForegroundColor DarkGray
            Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zip
            Expand-Archive -Path $zip -DestinationPath "$env:TEMP\sunshine-portable" -Force
            $found = Get-ChildItem "$env:TEMP\sunshine-portable" -Recurse -Filter "sunshine.exe" |
                     Select-Object -First 1
            if ($found) {
                Copy-Item $found.FullName $SunExe -Force
                Write-Host "   已放入 host\sunshine.exe" -ForegroundColor Green
            } else {
                Write-Warning "压缩包里没找到 sunshine.exe，请手动放到 $SunExe"
            }
        } else {
            Write-Warning "没在最新 release 里找到 Windows 压缩包，请手动下载 Sunshine 并把 sunshine.exe 放到：$SunExe"
        }
    } catch {
        Write-Warning "自动下载 Sunshine 失败（$($_.Exception.Message)）。请手动下载并放到：$SunExe"
    }
}

# ---------------------------------------------------------------- 启动脚本

@'
@echo off
rem zeroplay 远程（Windows）
rem   直接运行       = 控制端
rem   加 --host 参数 = 被控端（自动开启，供别人连接）
cd /d "%~dp0"
set "PATH=%~dp0host;%PATH%"
if /i "%~1"=="--host" (
    set ZEROPLAY_HOST_MODE=1
    shift
)
if "%ZEROPLAY_HOST_MODE%"=="1" (
    start "" zeroplay-control.exe
) else (
    start "" zeroplay-control.exe %*
)
'@ | Set-Content -Path "$Dist\run.bat" -Encoding ASCII

@'
zeroplay 远程（Windows x64）
================================

一个程序，两种身份：
  控制别人 —— 双击 run.bat，登录账号，点设备即连。
              配对由程序自动完成，不需要打开浏览器输 PIN。
  被别人控 —— 双击 run-host.bat，或在命令行运行 run.bat --host。
              程序会自动拉起自带的 Sunshine 串流服务。

目录
----
  run.bat              控制端启动
  run-host.bat         被控端启动
  zeroplay-control.exe 主程序
  host\sunshine.exe    内置串流服务（被控模式用）

首次使用
--------
控制端：直接运行，登录你的 zeroplay 账号。
被控端：
  1. 运行 run-host.bat
  2. 如果弹出 Windows 防火墙提示，请允许"专用网络"
  3. 程序会自动配置好串流服务，无需手工设置

注意
----
如果这台电脑已经装过 Sunshine 并在运行，请先退出它，
否则 47989 端口冲突，内置服务起不来。
'@ | Set-Content -Path "$Dist\README.txt" -Encoding UTF8

@'
@echo off
cd /d "%~dp0"
set "PATH=%~dp0host;%PATH%"
set ZEROPLAY_HOST_MODE=1
start "" zeroplay-control.exe
'@ | Set-Content -Path "$Dist\run-host.bat" -Encoding ASCII

Write-Host ""
Write-Host "构建完成：$Dist" -ForegroundColor Green
Write-Host "  run.bat       = 控制端" -ForegroundColor Green
Write-Host "  run-host.bat  = 被控端" -ForegroundColor Green
