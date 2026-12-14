# Jump Desktop CN

<p align="center">
  <strong>简体中文</strong> | <a href="README.en.md">English</a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6?style=flat-square" alt="Platform" />
  <img src="https://img.shields.io/badge/Target-Jump%20Desktop%20(Qt5)-41CD52?style=flat-square" alt="Target" />
  <img src="https://img.shields.io/badge/Official%20Files-Zero%20Modification-brightgreen?style=flat-square" alt="Zero Modification" />
  <img src="https://img.shields.io/badge/License-MIT-blue?style=flat-square" alt="License" />
</p>

**Jump Desktop CN** 是一款适用于 Windows 端 **Jump Desktop**（Qt 5 x64）的**零修改、非侵入式运行时简体中文汉化插件**。

它采用**“先启动后台汉化守护进程 → 运行时动态注入 Qt5 汉化引擎 → 外置 JSON 词典热重载”**的插件架构：
- **零修改官方程序**：不修改 `JumpClient.exe` 或安装目录下的任何文件，完整保留官方数字签名，软件升级不受影响。
- **首帧即中文，零闪烁**：通过桌面快捷方式「Jump Desktop 中文」一键启动时，先拉起守护进程，再以**挂起启动 → 注入引擎 → 恢复运行**的方式启动官方程序，启动第一帧即为中文界面。
- **守护自动热注入**：后台守护进程常驻运行，即使你直接双击原版图标、从开始菜单或 `jump://` 协议链接启动 Jump Desktop，也会自动检测并热注入，同时在 Qt 主线程安全遍历已打开的 200+ 控件实时切换为中文。
- **实时中/英文切换**：无需重启 Jump Desktop，一条命令即可在简体中文与原版英文之间秒级无感切换。
- **外置词典 + 热重载 + 漏翻采集**：所有译文均保存在 `i18n_zh.json` 中（支持精准词条、上下文区分与动态模板占位符），修改后约 1.5 秒自动热重载生效，无需重新编译 DLL。
- **极简零依赖引擎**：原生 x64 注入引擎 `jumpdesktop_zh.dll` 仅依赖 Windows 系统自带的 `KERNEL32.dll`、`USER32.dll`、`msvcrt.dll`，无任何第三方运行库依赖、无任何联网行为。

---

## 工作原理

```text
  [桌面快捷方式: Jump Desktop 中文]
                 │
                 ▼
       launch-jumpdesktop.vbs
        ├── 1. 确保独立后台守护进程 index.js 启动（先启动汉化插件）
        └── 2. 调用 injector.exe --launch
                  │
                  ▼
     CREATE_SUSPENDED 启动官方 JumpClient.exe
                  │
                  ▼
     LoadLibraryW 注入 jumpdesktop_zh.dll ──► ResumeThread
                  │
                  ├── 第 1 层：Qt5 翻译层 IAT Hook
                  │     JumpClient.exe / Qt5Widgets.dll / Qt5Gui.dll
                  │     (QCoreApplication::translate / QMetaObject::tr / QObject::tr)
                  │     自动覆盖全部 .ui / tr() 界面与 Qt 系统标准按钮(确定/取消/复制/粘贴)
                  │
                  ├── 第 2 层：Qt5 Widgets UI 控件层 IAT Hook（共 41 处 Hook）
                  │     覆盖 QLabel / QAbstractButton / QAction / QMenu / QMessageBox /
                  │     QComboBox / QTabWidget / QGroupBox / QLineEdit 占位符 / QFileDialog 等
                  │     严格跳过用户输入内容、远程主机名、用户名与剪贴板
                  │
                  └── 第 3 层：GUI 主线程安全实时控件树扫描 + 词典热重载
                        支持热注入已运行进程、编辑 i18n_zh.json 热更新与中英文实时切换
```

---

## 环境要求

- **操作系统**：Windows 10 / 11（64 位 x64）
- **目标客户端**：Jump Desktop for Windows（Qt 5 x64 版本，已在 `10.15.53.0` / Qt `5.15.16` 实机验证）
- **运行环境**：[Node.js 18+](https://nodejs.org/)（安装脚本在未检测到时支持通过 `winget` 自动安装）

---

## 快速安装

### 方式一：PowerShell 一键安装（推荐）

打开 PowerShell 执行：

```powershell
irm https://raw.githubusercontent.com/whbasbl/jumpdesktop-cn/main/install.ps1 | iex
```

### 方式二：克隆仓库本地安装

```powershell
git clone https://github.com/whbasbl/jumpdesktop-cn.git
cd jumpdesktop-cn
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

安装程序会将插件部署至 `%USERPROFILE%\.jumpdesktop-cn`，自动识别你的 `JumpClient.exe` 路径，在桌面创建「**Jump Desktop 中文**」快捷方式，并自动启动后台汉化守护进程。**官方安装目录全程零改动。**

---

## 使用指南

### 1. 一键中文启动（推荐）
直接双击桌面上的 **「Jump Desktop 中文」** 图标：
- 自动确认后台守护进程已启动；
- 挂起拉起官方 `JumpClient.exe` 并提前注入 `jumpdesktop_zh.dll`；
- 窗口打开第一帧即为完整简体中文。

### 2. 先启动插件，再打开原版 Jump Desktop
安装完成后后台守护进程 `index.js` 即自动运行（也可手动运行 `wscript.exe "%USERPROFILE%\.jumpdesktop-cn\launch-jumpdesktop.vbs" /daemon-only` 仅启动守护）。
只要守护进程在运行，哪怕你直接点原版图标、开始菜单或点击 `jump://` 连接链接，守护进程都会在约 1 秒内自动完成热注入并刷新整个界面为中文。

### 3. 常用命令

```powershell
# 查看守护进程与 Jump Desktop 注入状态
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --status

# 实时切换 中文 / 原版英文（已打开的 Jump Desktop 窗口约 1.5 秒自动刷新，无需重启）
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --toggle

# 通过命令行一键挂起注入启动 Jump Desktop
node "$env:USERPROFILE\.jumpdesktop-cn\index.js" --launch
```

### 4. 自定义翻译与漏翻采集
- **自定义词典**：直接用文本编辑器打开 `%USERPROFILE%\.jumpdesktop-cn\i18n_zh.json` 修改或新增词条，保存后约 **1.5 秒**自动热重载生效，无需重新编译 DLL。
  - `contexts`：按 Qt 上下文精确区分的词条（如 `MainWindow`、`RDWindowQt`、`ServerSettingsWindow`、`QPlatformTheme`）。
  - `exact`：全局精确匹配词条。
  - `patterns`：支持 `{1}`、`{2}`、`{3}` 占位符的动态文案模板。
- **采集漏翻文案**：将 `%USERPROFILE%\.jumpdesktop-cn\config.json` 中的 `"logUntranslated"` 改为 `true`，使用软件时遇到的未翻译英文界面文案会自动去重记录到 `%USERPROFILE%\.jumpdesktop-cn\untranslated.log`，方便随时补充词典或提交 PR。

---

## 配置说明 (`config.json`)

```json
{
  "enabled": true,
  "logUntranslated": false,
  "pollIntervalMs": 1200,
  "jumpClientPath": ""
}
```

| 字段 | 说明 | 默认值 |
| --- | --- | --- |
| `enabled` | 是否启用中文汉化（可运行时热切换中英文） | `true` |
| `logUntranslated` | 是否将未命中的英文界面文案写入 `untranslated.log` | `false` |
| `pollIntervalMs` | 后台守护进程检测新 `JumpClient.exe` 进程的轮询间隔（毫秒） | `1200` |
| `jumpClientPath` | 自定义 `JumpClient.exe` 路径；留空时自动从注册表与常见目录探测 | `""` |

---

## 从源码自行编译

仓库 `dist/` 中已包含预编译的 `jumpdesktop_zh.dll` 与 `injector.exe`。如果你希望完全从源码自行编译：

1. 准备 64 位 MinGW-w64 `g++`（推荐使用轻量免安装的 [w64devkit](https://github.com/skeeto/w64devkit/releases)）；
2. Windows 系统已自带 `.NET Framework 4` x64 `csc.exe`，无需额外安装 SDK；
3. 运行构建脚本：

```powershell
powershell -ExecutionPolicy Bypass -File .\build.ps1
# 或手动指定 g++.exe 路径：
powershell -ExecutionPolicy Bypass -File .\build.ps1 -GxxPath "C:\path\to\w64devkit\bin\g++.exe"
```

构建完成后会在 `dist/` 目录生成：
- `dist\jumpdesktop_zh.dll`：原生 x64 Qt5 汉化引擎（静态链接，零外部 DLL 依赖）
- `dist\injector.exe`：轻量 x64 挂起启动 / 热注入工具

---

## 卸载方式

运行卸载脚本即可一键清理守护进程、桌面快捷方式与 `~/.jumpdesktop-cn` 目录：

```powershell
powershell -ExecutionPolicy Bypass -File "$env:USERPROFILE\.jumpdesktop-cn\uninstall.ps1"
```

由于从未修改官方 Jump Desktop 文件，卸载后原版软件完全不受任何影响。

---

## 目录结构

```text
jumpdesktop-cn/
├── src/
│   ├── jumpdesktop_zh.cpp     # 原生 x64 Qt5 IAT Hook + 实时控件树扫描 + JSON 热重载引擎
│   └── injector.cs            # 轻量 x64 挂起注入 / 热注入工具源码
├── dist/
│   ├── jumpdesktop_zh.dll     # 编译后的汉化引擎 DLL
│   └── injector.exe           # 编译后的注入器
├── index.js                   # 后台汉化守护进程 & CLI 工具
├── i18n_zh.json               # 简体中文词典（500+ 精确词条 + 上下文词条 + 动态模板）
├── config.json                # 默认配置文件
├── launch-jumpdesktop.vbs     # 无黑窗桌面一键启动脚本
├── build.ps1                  # 源码一键编译脚本
├── install.ps1                # Windows 一键安装脚本
├── uninstall.ps1              # Windows 一键卸载脚本
├── README.md                  # 简体中文说明文档
├── README.en.md               # English Documentation
└── LICENSE                    # MIT 开源协议
```

---

## 安全与免责声明

- 本项目完全开源透明，**不含任何网络请求、账号采集或遥测代码**，所有处理仅在本机内存与 `%USERPROFILE%\.jumpdesktop-cn` 目录内完成。
- 由于使用了标准 Windows `CreateRemoteThread` + `LoadLibraryW` DLL 注入机制，部分杀毒软件可能产生启发式误报；你可随时审查全部源码（`src/jumpdesktop_zh.cpp`、`src/injector.cs`）并自行编译验证。
- 本项目为第三方开源社区汉化插件，与 Jump Desktop 官方（Phase Five Systems）无任何隶属关系，仅供学习交流与个人桌面本地化使用。

## 开源协议

基于 [MIT License](LICENSE) 开源，欢迎提交 Issue 与 Pull Request 一起完善更多词条！
