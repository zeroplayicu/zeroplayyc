; zerloplayyc Windows 安装包（Inno Setup 6）
; 用法：ISCC.exe /DMyAppVersion=1.0.1 installer\zeroplayyc.iss
; 前置：先跑 build-windows.ps1，dist\zeroplay-control 已就绪

#define MyAppName "zeroplayyc"
#define MyAppPublisher "zeroplay"
#define MyAppExeName "zeroplay-control.exe"
#define MyAppURL "https://github.com/zeroplayicu/zeroplayyc"

#ifndef MyAppVersion
  #define MyAppVersion "1.0.0"
#endif

[Setup]
AppId={{8A2F1C6E-4B3D-4F9A-9C21-7E5D3B8A1F04}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}/issues
DefaultDirName={autopf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes
OutputDir=..\out
OutputBaseFilename=zeroplayyc-setup-{#MyAppVersion}
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
UninstallDisplayIcon={app}\{#MyAppExeName}
UninstallDisplayName={#MyAppName}
LicenseFile=..\LICENSE

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Additional icons:"
Name: "firewall"; Description: "Allow streaming service through Windows Firewall (private networks)"; GroupDescription: "Network:"

[Files]
Source: "..\dist\zeroplay-control\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"
Name: "{group}\{#MyAppName} (Host mode)"; Filename: "{app}\run-host.bat"; IconFilename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"
Name: "{group}\Uninstall {#MyAppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon

[Run]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall add rule name=""zeroplayyc Sunshine"" dir=in action=allow program=""{app}\host\sunshine.exe"" enable=yes profile=private"; Flags: runhidden; Tasks: firewall
Filename: "{app}\{#MyAppExeName}"; Description: "Launch {#MyAppName}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
Filename: "{sys}\netsh.exe"; Parameters: "advfirewall firewall delete rule name=""zeroplayyc Sunshine"""; Flags: runhidden

[UninstallDelete]
Type: filesandordirs; Name: "{app}"
